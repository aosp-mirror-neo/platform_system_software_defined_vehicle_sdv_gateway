/*
 * Copyright (C) 2026 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#define LOG_TAG "libsdvgatewayclient_sdk_credentials"

#include "RpcCredentialsManager.h"

#include "Conversion.h"
#include "SdvGatewayClientSdkImpl.h"
#include "TlsCert.h"

#include <android-base/logging.h>
#include <android-base/scopeguard.h>
#include <android/binder_auto_utils.h>
#include <android/binder_manager.h>
#include <log/log.h>

namespace android::sdv::gateway::client {

using aidl::google::sdv::identity::ServiceFqin;
using ndk::ScopedAStatus;
using ndk::SpAIBinder;

namespace {

struct RpcCredentialsConfig {
    bool useInsecureRpc = false;
    std::string subjectAlternativeName;
    std::string vmName;
    std::string rootCertsPem;
    std::string certChainPem;
    std::string privateKeyPem;
};

std::string fqinAsDns(const sdv_comms::id::ServiceFqin& fqin) {
    std::string serviceFqinStr = std::string(fqin.sdv_vm_name()) + ":" +
            std::string(fqin.sdv_package_name()) + "." + std::string(fqin.service_bundle_name()) +
            "/" + std::string(fqin.service_instance_name());
    auto digest =
            sha256(reinterpret_cast<const uint8_t*>(serviceFqinStr.data()), serviceFqinStr.size());
    return base32DnsSec(digest);
}

::sdv::SdvStatus buildAndCertifyPKeyAndCertChain(
        const std::string& subjectAlternativeName,
        aidl::google::sdv::ca::ICertificateAuthority& certAuthority, std::string* outPrivateKeyPem,
        std::string* outCertChainPem) {
    PrivKeyAndTlsCertRequest privKeyAndTlsCertRequest;
    ASDVGateway_Status_t cryptoStatusStruct;
    fillStatusWithOk(&cryptoStatusStruct);
    ASDVGateway_StatusCode_t cryptoStatus =
            generatePrivKeyAndTlsCertRequest(subjectAlternativeName, &privKeyAndTlsCertRequest,
                                             &cryptoStatusStruct);
    if (cryptoStatus != ASDVGateway_StatusCode_OK) {
        return ::sdv::SdvStatus(static_cast<::sdv::SdvStatusCode>(cryptoStatus),
                                std::string(cryptoStatusStruct.errorMessage));
    }

    std::string certificateChainPem;
    ScopedAStatus certStatus =
            certAuthority.requestCertification(privKeyAndTlsCertRequest.certRequestPem,
                                               &certificateChainPem);
    if (!certStatus.isOk()) {
        return ::sdv::SdvStatus(::sdv::SdvStatusCode::kInternal,
                                "Certification request failed: " + certStatus.getDescription());
    }

    *outPrivateKeyPem = privKeyAndTlsCertRequest.privateKeyPem;
    *outCertChainPem = certificateChainPem;

    return ::sdv::SdvStatus(::sdv::SdvStatusCode::kOk);
}

::sdv::SdvStatus registerAuthoritiesListenerAndWaitForFirstEvent(
        aidl::google::sdv::ca::ICertificateAuthority& certAuthority,
        std::shared_ptr<AuthoritiesListenerImpl> listener) {
    ScopedAStatus addStatus = certAuthority.addAuthoritiesListener(listener);
    if (!addStatus.isOk()) {
        return ::sdv::SdvStatus(::sdv::SdvStatusCode::kInternal,
                                "Failed to add CA authorities listener: " +
                                        addStatus.getDescription());
    }

    bool notified = listener->waitForFirstNotificationOrTimeout();
    if (!notified) {
        return ::sdv::SdvStatus(::sdv::SdvStatusCode::kInternal,
                                "AuthoritiesListener callback timeout");
    }

    return ::sdv::SdvStatus(::sdv::SdvStatusCode::kOk);
}

}  // namespace

struct RpcCredentialsManager::RpcCredentialsEntry {
    ASDVGateway_RpcCredentials_t pointers;
    RpcCredentialsConfig clientConfig;
};

// This struct stores state that is read or written by the onAuthoritiesChanged callback.
// Since we can't guarantee that all executions of that callback are done when destroying
// RpcCredentialsManager, we store the state it needs in a separate shared_ptr-managed object.
struct RpcCredentialsManager::OnAuthoritiesChangedState {
    // This needs to be a weak ptr so that there's never a chance that we destroy the
    // NotificationExecutor from within an executor task, which would lead to a self-join
    // on the executor's worker thread.  This weak reference can only ever be promoted to
    // a strong one *outside* any executor task.
    std::weak_ptr<NotificationExecutor> executor;
    std::recursive_mutex mutex;
    ASDVGateway_ClientNotificationCallback callback = nullptr;
    void* userData = nullptr;
    RpcCredentialsConfig rpcCredentialsConfig;
};

::sdv::SdvResult<std::unique_ptr<RpcCredentialsManager>> RpcCredentialsManager::Create(
        std::shared_ptr<NotificationExecutor> notificationExecutor,
        const sdv_comms::SdvComms& sdvComms) {
    if (notificationExecutor == nullptr) {
        return android::base::unexpected(::sdv::SdvStatus(::sdv::SdvStatusCode::kInvalidArgument,
                                                          "notificationExecutor cannot be null"));
    }

    auto manager = std::unique_ptr<RpcCredentialsManager>(new RpcCredentialsManager());
    ::sdv::SdvStatus status = manager->init(std::move(notificationExecutor), sdvComms);
    if (!status.isOk()) {
        return android::base::unexpected(status);
    }
    return manager;
}

RpcCredentialsManager::RpcCredentialsManager() {}

::sdv::SdvStatus RpcCredentialsManager::init(
        std::shared_ptr<NotificationExecutor> notificationExecutor,
        const sdv_comms::SdvComms& sdvComms) {
    mOnAuthoritiesChangedState = std::make_shared<OnAuthoritiesChangedState>();

    auto caServiceResult = waitForService<aidl::google::sdv::ca::ICertificateAuthority>();
    if (!caServiceResult.ok()) {
        return caServiceResult.error();
    }
    mCertificateAuthority = std::move(*caServiceResult);

    bool isCaEnabled = false;
    ScopedAStatus caStatus = mCertificateAuthority->isEnabled(&isCaEnabled);
    if (!caStatus.isOk()) {
        return ::sdv::SdvStatus(::sdv::SdvStatusCode::kInternal,
                                "Failed to check if CA is enabled: " + caStatus.getDescription());
    }

    auto self_identity_result = sdvComms.GetSelfIdentity();
    if (!self_identity_result.has_value()) {
        return ::sdv::SdvStatus(::sdv::SdvStatusCode::kInternal, "Unable to get self identity");
    }
    std::string subjectAlternativeName = fqinAsDns(self_identity_result.value().fqin());

    RpcCredentialsConfig& credentialsConfig = mOnAuthoritiesChangedState->rpcCredentialsConfig;
    credentialsConfig.useInsecureRpc = !isCaEnabled;
    credentialsConfig.subjectAlternativeName = subjectAlternativeName;

    if (!isCaEnabled) {
        return ::sdv::SdvStatus(::sdv::SdvStatusCode::kOk);
    }

    // Initialize config needed for secure RPC.
    auto cryptoStatus = buildAndCertifyPKeyAndCertChain(credentialsConfig.subjectAlternativeName,
                                                        *mCertificateAuthority,
                                                        &credentialsConfig.privateKeyPem,
                                                        &credentialsConfig.certChainPem);
    if (!cryptoStatus.isOk()) {
        return cryptoStatus;
    }

    // Once the authorities listener has been created, it's possible for us to get events running
    // on a binder thread that access the shared cbState, so after this point we need to hold the
    // mOnAuthoritiesChangedState->mutex when accessing executor or rootCertsPem since listener
    // callbacks read or write those fields.
    std::weak_ptr<OnAuthoritiesChangedState> cbStateWeak(mOnAuthoritiesChangedState);
    mAuthoritiesListener = ndk::SharedRefBase::make<AuthoritiesListenerImpl>(
            [cbStateWeak](const std::string& authoritiesListPem) {
                onAuthoritiesChanged(cbStateWeak, authoritiesListPem);
            });
    auto listenerRegStatus = registerAuthoritiesListenerAndWaitForFirstEvent(*mCertificateAuthority,
                                                                             mAuthoritiesListener);
    if (!listenerRegStatus.isOk()) {
        return listenerRegStatus;
    }

    // Populate executor on the shared state to enable application callbacks once init complete.
    // Need to hold the mutex while setting executor since an authorities listener event could
    // be trying to read it.
    {
        std::lock_guard guard(mOnAuthoritiesChangedState->mutex);
        mOnAuthoritiesChangedState->executor = notificationExecutor;
    }

    return ::sdv::SdvStatus(::sdv::SdvStatusCode::kOk);
}

RpcCredentialsManager::~RpcCredentialsManager() {
    if (mAuthoritiesListener) {
        ScopedAStatus removeStatus =
                mCertificateAuthority->removeAuthoritiesListener(mAuthoritiesListener);
        if (!removeStatus.isOk()) {
            LOG(ERROR) << "Failed to remove CA authorities listener: "
                       << removeStatus.getDescription();
        }
    }
    // Ensure no callbacks fired after destruction.
    std::unique_lock<std::recursive_mutex> guard(mOnAuthoritiesChangedState->mutex);
    mOnAuthoritiesChangedState->callback = nullptr;
    mOnAuthoritiesChangedState->userData = nullptr;
}

bool RpcCredentialsManager::isUseInsecureRpc() const {
    std::lock_guard guard(mOnAuthoritiesChangedState->mutex);
    return mOnAuthoritiesChangedState->rpcCredentialsConfig.useInsecureRpc;
}

void RpcCredentialsManager::setClientNotificationCallback(
        ASDVGateway_ClientNotificationCallback callback, void* userData) {
    std::unique_lock<std::recursive_mutex> guard(mOnAuthoritiesChangedState->mutex);
    mOnAuthoritiesChangedState->callback = callback;
    mOnAuthoritiesChangedState->userData = userData;
}

::sdv::SdvStatus RpcCredentialsManager::createRpcCredentials(
        std::optional<std::string> subjectAlternativeName, std::optional<std::string> vmName,
        ASDVGateway_RpcCredentials_t** outRpcCredentialsConfig) {
    if (outRpcCredentialsConfig == nullptr) {
        return ::sdv::SdvStatus(::sdv::SdvStatusCode::kInvalidArgument,
                                "outRpcCredentialsConfig is null");
    }

    auto credentials = std::make_unique<RpcCredentialsEntry>();
    {
        std::unique_lock<std::recursive_mutex> stateGuard(mOnAuthoritiesChangedState->mutex);
        credentials->clientConfig = mOnAuthoritiesChangedState->rpcCredentialsConfig;
    }

    if (credentials->clientConfig.useInsecureRpc) {
        *outRpcCredentialsConfig = nullptr;
        return ::sdv::SdvStatus(::sdv::SdvStatusCode::kOk);
    }

    if (subjectAlternativeName.has_value()) {
        credentials->clientConfig.subjectAlternativeName = *subjectAlternativeName;
    }
    if (vmName.has_value()) {
        credentials->clientConfig.vmName = *vmName;
    }

    credentials->pointers.subjectAlternativeName =
            credentials->clientConfig.subjectAlternativeName.c_str();
    credentials->pointers.vmName = credentials->clientConfig.vmName.c_str();
    credentials->pointers.rootCertsPem = credentials->clientConfig.rootCertsPem.c_str();
    credentials->pointers.certChainPem = credentials->clientConfig.certChainPem.c_str();
    credentials->pointers.privateKeyPem = credentials->clientConfig.privateKeyPem.c_str();

    *outRpcCredentialsConfig = &credentials->pointers;

    std::lock_guard guard(mMutex);
    mRpcCredentials.insert({&credentials->pointers, std::move(credentials)});

    return ::sdv::SdvStatus(::sdv::SdvStatusCode::kOk);
}

void RpcCredentialsManager::deleteRpcCredentials(ASDVGateway_RpcCredentials_t* rpcCredentials) {
    std::lock_guard guard(mMutex);
    mRpcCredentials.erase(rpcCredentials);
}

void RpcCredentialsManager::onAuthoritiesChanged(
        std::weak_ptr<OnAuthoritiesChangedState> cbStateWeak,
        const std::string& authoritiesListPem) {
    auto cbState = cbStateWeak.lock();
    if (!cbState) {
        return;
    }

    {
        std::unique_lock<std::recursive_mutex> guard(cbState->mutex);
        cbState->rpcCredentialsConfig.rootCertsPem = authoritiesListPem;
    }

    auto executor = cbState->executor.lock();
    if (!executor) {
        return;
    }

    executor->enqueue([cbStateWeak]() {
        auto cbState = cbStateWeak.lock();
        if (!cbState) {
            return;
        }

        // Hold the lock while running the callback to ensure that a call to
        // setClientNotificationCallback does not return while there's still a callback
        // in progress that references a userData that it's replacing.
        std::unique_lock<std::recursive_mutex> guard(cbState->mutex);
        if (cbState->callback) {
            cbState->callback(ASDVGateway_ClientNotificationType_RootCertsChanged,
                              cbState->userData);
        }
    });
}

extern "C" {

ASDVGateway_StatusCode_t ASDVGateway_Client_setClientNotificationCallback(
        const ASDVGateway_Client* client, ASDVGateway_ClientNotificationCallback callback,
        void* userData, ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }
    if (!client->isInitialized()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      "Comms is not initialized", outStatus);
    }
    client->getRpcCredentialsManager()->setClientNotificationCallback(callback, userData);
    return ASDVGateway_StatusCode_OK;
}

void ASDVGateway_Client_deleteRpcCredentials(ASDVGateway_Client* client,
                                             ASDVGateway_RpcCredentials_t* rpcCredentials) {
    if (client != nullptr && client->isInitialized() && rpcCredentials != nullptr) {
        client->getRpcCredentialsManager()->deleteRpcCredentials(rpcCredentials);
    }
}

}  // extern "C"

}  // namespace android::sdv::gateway::client
