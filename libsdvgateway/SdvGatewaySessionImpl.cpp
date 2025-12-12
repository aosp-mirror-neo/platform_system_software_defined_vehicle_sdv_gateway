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

#include "SdvGatewaySessionImpl.h"

#include "SdvGatewayResult.h"

#include <aidl/google/sdv/ca/BnAuthoritiesListener.h>
#include <aidl/google/sdv/identity/LocalServiceFqin.h>
#include <aidl/google/sdv/service_discovery/discovery/BnServiceUnitFetchListener.h>
#include <android-base/logging.h>
#include <android/binder_manager.h>
#include <cutils/multiuser.h>
#include <log/log.h>
#include <openssl/sha.h>

#include <charconv>
#include <cinttypes>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>

// TODO(b/323755524): All SDV and IVI components, including comms stack components like
// DT Agent should get the NASCAR components from a universal versioned helper library.
namespace android::sdv::gateway {

namespace {
using aidl::google::sdv::authz::IAuthzService;
using IDataTunnelAgent = ::aidl::google::sdv::data_tunnel::IAgentService;
using aidl::google::sdv::gateway::FindRpcServerByNameParams;
using aidl::google::sdv::gateway::FindRpcServerResult;
using aidl::google::sdv::gateway::InitCommsParams;
using aidl::google::sdv::gateway::ISdvGatewaySessionListener;
using aidl::google::sdv::gateway::RegisterRpcServerParams;
using aidl::google::sdv::gateway::RequestCertificateChainParams;
using aidl::google::sdv::gateway::RequestCertificateChainResult;
using aidl::google::sdv::gateway::RpcCredentialsConfigResult;
using aidl::google::sdv::gateway::SdvGatewayStatusCode;
using aidl::google::sdv::gateway::SocketAddress;
using aidl::google::sdv::gateway::data_tunnel::ClientDescriptor;
using aidl::google::sdv::gateway::data_tunnel::PublicationDescriptor;
using aidl::google::sdv::gateway::service_discovery::PublisherUnitMetadata;
using aidl::google::sdv::gateway::service_discovery::UnitType;
using aidl::google::sdv::identity::IIdentityAgent;
using aidl::google::sdv::identity::LocalServiceFqin;
using aidl::google::sdv::identity::ProcessIdentifier;
using aidl::google::sdv::identity::ServiceFqin;
using aidl::google::sdv::identity::ServiceIdentity;
using aidl::google::sdv::identity::UnitIdentifier;
using aidl::google::sdv::packagemanagerproxy::IPackageManagerProxy;
using aidl::google::sdv::rpc::IRpcAgent;
using aidl::google::sdv::service_discovery::common::AccessControl;
using aidl::google::sdv::service_discovery::common::RegistrationToken;
using aidl::google::sdv::service_discovery::common::metadata::ApplicationMetadata;
using aidl::google::sdv::service_discovery::common::metadata::ServerUnitMetadata;
using aidl::google::sdv::service_discovery::discovery::IServiceDiscoveryAgent;
using aidl::google::sdv::service_discovery::discovery::IServiceRegistrationAgent;
using aidl::google::sdv::service_discovery::discovery::ServiceUnitDefinition;
using aidl::google::sdv::service_discovery::discovery::UnitNameParameters;
using ndk::ScopedAStatus;
using ndk::SpAIBinder;

using CommsPublisherUnitMetadata =
        aidl::google::sdv::service_discovery::common::metadata::PublisherUnitMetadata;
using CommsUnitType = aidl::google::sdv::service_discovery::common::UnitType;
using CommsClientDescriptor = aidl::google::sdv::data_tunnel::ClientDescriptor;
using CommsPublicationDescriptor = aidl::google::sdv::data_tunnel::PublicationDescriptor;
using SdApplicationMetadata =
        ::aidl::google::sdv::service_discovery::common::metadata::ApplicationMetadata;

ProcessIdentifier currentCallerProcessId() {
    return ProcessIdentifier{.pid = AIBinder_getCallingPid(), .uid = AIBinder_getCallingUid()};
}

PublicationDescriptor fromCommsPublicationDescriptor(CommsPublicationDescriptor&& source) {
    return PublicationDescriptor{
            .publicationId = source.publication_id,
            .messageSizeBytes = source.message_size,
            .messageCount = source.message_count,
            .mqDesc = std::move(source.mq_desc),
    };
}

std::array<uint8_t, 32> sha256(const uint8_t* inputBytes, size_t inputBytesCount) {
    std::array<uint8_t, SHA256_DIGEST_LENGTH> result;
    SHA256_CTX sha256;
    SHA256_Init(&sha256);
    SHA256_Update(&sha256, inputBytes, inputBytesCount);
    SHA256_Final(result.data(), &sha256);
    return result;
}

std::string base32DnsSec(const std::array<uint8_t, 32>& input) {
    // The alphabet is the same as one used in Rust.
    // https://doc.servo.org/data_encoding/constant.BASE32_DNSSEC.html
    const std::string alphabet = "0123456789abcdefghijklmnopqrstuv";

    std::string result;
    int bitsLeft = 0;
    uint32_t buffer = 0;

    for (uint8_t c : input) {
        buffer = (buffer << 8) | static_cast<uint8_t>(c);
        bitsLeft += 8;

        while (bitsLeft >= 5) {
            int i = (buffer >> (bitsLeft - 5)) & 31;
            result += alphabet[i];
            bitsLeft -= 5;
        }
    }

    if (bitsLeft > 0) {
        int i = (buffer << (5 - bitsLeft)) & 31;
        result += alphabet[i];
    }

    return result;
}

// Transform the FQIN for usage as a Subject Alternative Name.
std::string fqinAsDns(const ServiceFqin& fqin) {
    std::string serviceFqinStr = fqin.sdvVmName + ":" + fqin.sdvPackageName + "." +
            fqin.serviceBundleName + "/" + fqin.serviceInstanceName;
    auto digest =
            sha256(reinterpret_cast<const uint8_t*>(serviceFqinStr.data()), serviceFqinStr.size());
    return base32DnsSec(digest);
}

class AuthoritiesListenerWrapper : public aidl::google::sdv::ca::BnAuthoritiesListener {
public:
    AuthoritiesListenerWrapper(
            const std::shared_ptr<aidl::google::sdv::gateway::ca::IAuthoritiesListener>& listener) :
          mListener(listener) {}
    ~AuthoritiesListenerWrapper() = default;

    ndk::ScopedAStatus onAuthoritiesChanged(const std::string& authoritiesListPem) override {
        return mListener->onAuthoritiesChanged(authoritiesListPem);
    }

private:
    std::shared_ptr<aidl::google::sdv::gateway::ca::IAuthoritiesListener> mListener;
};

}  // namespace

ServiceUnitFetchListenerImpl::ServiceUnitFetchListenerImpl() {}

ScopedAStatus ServiceUnitFetchListenerImpl::onServiceUnitFound(
        const std::vector<ServiceUnitDefinition>& definitions) {
    std::lock_guard<std::mutex> lock(mDefinitionsMutex);
    mDefinitions.insert(mDefinitions.end(), definitions.begin(), definitions.end());
    return ScopedAStatus::ok();
}

std::vector<ServiceUnitDefinition>& ServiceUnitFetchListenerImpl::getServiceUnitDefinitions() {
    std::lock_guard<std::mutex> lock(mDefinitionsMutex);
    return mDefinitions;
}

SdvGatewaySessionImpl::SdvGatewaySessionImpl(
        std::shared_ptr<SdvGatewayContextImpl> gatewayContext) {
    if (gatewayContext != nullptr) {
        mCommStack = gatewayContext->commStack();
        mGatewayContext = gatewayContext;
        mConfig = gatewayContext->getSdvGatewayConfig();
        mIdentityVerifier = gatewayContext->getIdentityVerifier();
    }

    mCommStack.waitForServices();
}

SdvGatewaySessionImpl::~SdvGatewaySessionImpl() {
    close();
}

SdvGatewayResult SdvGatewaySessionImpl::close() {
    // Unregister the Session listener
    {
        std::lock_guard guard(mListenerMutex);
        auto gatewayContext = mGatewayContext.lock();
        if (gatewayContext != nullptr && mListener != nullptr) {
            gatewayContext->removeRpcNetworkHandleListener(mListener);
        }
        mListener.reset();
    }
    // Unregister CA listener
    {
        std::lock_guard guard(mAuthoritiesListenerMutex);
        if (mAuthoritiesListener != nullptr) {
            mCommStack.certificateAuthority->removeAuthoritiesListener(mAuthoritiesListener);
        }
        mAuthoritiesListener.reset();
    }
    // Close subscriptions and publications
    {
        std::lock_guard guard(mPublicationsMutex);
        for (auto publicationWeakPtr : mPublications) {
            auto publication = publicationWeakPtr.lock();
            if (publication == nullptr) {
                continue;
            }

            publication->closeOrDestroy();
        }
        mPublications.clear();
    }
    return SdvGatewayResult::ok();
}

std::string SdvGatewaySessionImpl::getVersion() {
    return "1_0";
}

SdvGatewayResult SdvGatewaySessionImpl::initComms(InitCommsParams initCommsParams) {
    const auto callerProcessId = currentCallerProcessId();
    // Check the package name of the calling process.
    std::vector<int32_t> uids = {static_cast<int32_t>(callerProcessId.uid)};
    std::vector<std::string> fetchedNames;

    bool identityAllowed = false;
    auto localServiceFqin =
            LocalServiceFqin{.sdvPackageName = initCommsParams.sdvPackageName,
                             .serviceBundleName = initCommsParams.serviceBundleName,
                             .serviceInstanceName = initCommsParams.serviceInstanceName.has_value()
                                     ? initCommsParams.serviceInstanceName.value()
                                     : std::string("default")};
    SdvGatewayResult identityCheckResult =
            mIdentityVerifier->verifyFqinForProcess(localServiceFqin, callerProcessId,
                                                    &identityAllowed);
    if (!identityCheckResult.isOk()) {
        return identityCheckResult;
    }
    if (!identityAllowed) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::PERMISSION_DENIED,
                                         "The calling process is not allowed to claim the "
                                         "provided identity.");
    }
    ALOGI("Identity verification passed for package %s with uid %" PRId64,
          initCommsParams.sdvPackageName.c_str(), callerProcessId.uid);

    std::optional<ServiceIdentity> existingServiceIdentity;
    ScopedAStatus status =
            mCommStack.identityAgent->findIdentityByProcess(callerProcessId,
                                                            &existingServiceIdentity);
    if (!status.isOk()) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INTERNAL,
                                         "Failed to check for existing identity: " +
                                                 status.getDescription());
    }
    ServiceIdentity::EcPublicKey ecPubKey = ServiceIdentity::EcPublicKey{
            .keyValue = initCommsParams.identityKey.keyValue,
    };
    ServiceFqin newServiceFqin = ServiceFqin{
            .sdvVmName = "",
            .sdvPackageName = localServiceFqin.sdvPackageName,
            .serviceBundleName = localServiceFqin.serviceBundleName,
            .serviceInstanceName = localServiceFqin.serviceInstanceName,
    };

    ServiceIdentity serviceIdentity;
    if (existingServiceIdentity.has_value()) {
        // The process has been already registered, ensure they are reusing the same identity.
        // Ignore sdvVmName;
        serviceIdentity = *existingServiceIdentity;
        newServiceFqin.sdvVmName = serviceIdentity.name.sdvVmName;
        if (ecPubKey != existingServiceIdentity->publicKey &&
            existingServiceIdentity->name != newServiceFqin) {
            return SdvGatewayResult::
                    failure(SdvGatewayStatusCode::INVALID_ARGUMENT,
                            "Must use the same identity when recovering comm stack.");
        }
        ALOGI("Process (uid %" PRId64 " pid %" PRId64
              ") has been registered before, skip identity creation.",
              callerProcessId.uid, callerProcessId.pid);
    } else {
        status = mCommStack.privilegedIdentityAgent
                         ->createIdentityForProcess(ecPubKey, newServiceFqin,
                                                    initCommsParams.linkToDeath, callerProcessId,
                                                    &serviceIdentity);
        if (!status.isOk()) {
            return SdvGatewayResult::failure(SdvGatewayStatusCode::INTERNAL,
                                             "Failed to create identity for " +
                                                     initCommsParams.serviceBundleName +
                                                     " with SD IdentityAgent due to " +
                                                     status.getDescription());
        }
    }

    // Cache the identity of the service
    {
        std::lock_guard guard(mServiceIdentityMutex);
        mServiceIdentity = serviceIdentity;
    }

    // Connect to Data Tunnel
    {
        std::lock_guard guard(mRegistrationMutex);
        status = mCommStack.dataTunnelAgent->Connect(serviceIdentity.sid,
                                                     &mDataTunnelClientDescriptor);
        mIsRegistered.store(status.isOk());
    }

    // Cache the RPC secure/insecure flag
    if (status.isOk()) {
        bool isCaEnabled;
        status = mCommStack.certificateAuthority->isEnabled(&isCaEnabled);
        if (!status.isOk()) {
            return SdvGatewayResult::failure(SdvGatewayStatusCode::INTERNAL,
                                             "Failed to get CA enabled status due to " +
                                                     status.getDescription());
        }
        mUseInsecureRpc.store(!isCaEnabled);
    }

    if (status.isOk()) {
        ALOGI("Registered identity successfully for service bundle: %s from package %s",
              initCommsParams.serviceBundleName.c_str(), initCommsParams.sdvPackageName.c_str());
    }
    return SdvGatewayResult::fromScopedAStatus(status);
}

SdvGatewayResult SdvGatewaySessionImpl::ownServiceIdentity(ServiceIdentity* outResult) {
    if (!mIsRegistered.load()) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::FAILED_PRECONDITION,
                                         "not allowed before init comms");
    }
    std::lock_guard guard(mServiceIdentityMutex);
    if (!mServiceIdentity.has_value()) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INTERNAL,
                                         "no cached identity although comms should be initialized");
    }
    *outResult = mServiceIdentity.value();
    return SdvGatewayResult::ok();
}

SdvGatewayResult SdvGatewaySessionImpl::authzService(std::shared_ptr<IAuthzService>* outResult) {
    if (!mIsRegistered.load()) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::FAILED_PRECONDITION,
                                         "not allowed before init comms");
    }
    *outResult = mCommStack.authzService;
    if (*outResult == nullptr) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INTERNAL,
                                         "no authz service although comms should be initialized");
    }
    return SdvGatewayResult::ok();
}

SdvGatewayResult SdvGatewaySessionImpl::serviceDiscoveryAgent(
        std::shared_ptr<IServiceDiscoveryAgent>* outResult) {
    if (!mIsRegistered.load()) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::FAILED_PRECONDITION,
                                         "not allowed before init comms");
    }
    *outResult = mCommStack.serviceDiscoveryAgent;
    if (*outResult == nullptr) {
        return SdvGatewayResult::
                failure(SdvGatewayStatusCode::INTERNAL,
                        "no discovery service although comms should be initialized");
    }
    return SdvGatewayResult::ok();
}

SdvGatewayResult SdvGatewaySessionImpl::dataTunnelAgent(
        std::shared_ptr<IDataTunnelAgent>* outResult) {
    if (!mIsRegistered.load()) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::FAILED_PRECONDITION,
                                         "not allowed before init comms");
    }
    *outResult = mCommStack.dataTunnelAgent;
    if (*outResult == nullptr) {
        return SdvGatewayResult::
                failure(SdvGatewayStatusCode::INTERNAL,
                        "no data tunnel agent although comms should be initialized");
    }
    return SdvGatewayResult::ok();
}

SdvGatewayResult SdvGatewaySessionImpl::serviceRegistrationAgent(
        std::shared_ptr<IServiceRegistrationAgent>* outResult) {
    if (!mIsRegistered.load()) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::FAILED_PRECONDITION,
                                         "not allowed before init comms");
    }
    *outResult = mCommStack.serviceRegistrationAgent;
    if (*outResult == nullptr) {
        return SdvGatewayResult::
                failure(SdvGatewayStatusCode::INTERNAL,
                        "no service registration agent although comms should be initialized");
    }
    return SdvGatewayResult::ok();
}

SdvGatewayResult SdvGatewaySessionImpl::rpcCredentialsConfig(
        RpcCredentialsConfigResult* outRpcCredentialsConfigResult) {
    if (!mIsRegistered.load()) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::FAILED_PRECONDITION,
                                         "not allowed before init comms");
    }
    ServiceFqin fqin;
    {
        std::lock_guard guard(mServiceIdentityMutex);
        if (!mServiceIdentity.has_value()) {
            return SdvGatewayResult::
                    failure(SdvGatewayStatusCode::INTERNAL,
                            "no cached identity although comms should be initialized");
        }
        fqin = mServiceIdentity.value().name;
    }
    *outRpcCredentialsConfigResult = RpcCredentialsConfigResult{
            .useInsecureRpc = mUseInsecureRpc.load(),
            .subjectAlternativeName = fqinAsDns(fqin),
    };
    return SdvGatewayResult::ok();
}

SdvGatewayResult SdvGatewaySessionImpl::setAuthoritiesListener(
        const std::shared_ptr<aidl::google::sdv::gateway::ca::IAuthoritiesListener>& listener) {
    if (listener == nullptr) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INVALID_ARGUMENT,
                                         "listener is null");
    }
    if (!mIsRegistered.load()) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::FAILED_PRECONDITION,
                                         "not allowed before init comms");
    }
    if (mUseInsecureRpc.load()) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::FAILED_PRECONDITION,
                                         "not allowed in insecure mode");
    }

    std::lock_guard guard(mAuthoritiesListenerMutex);
    if (mAuthoritiesListener != nullptr) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::ALREADY_EXISTS,
                                         "listener is already set");
    }
    auto wrapper = ndk::SharedRefBase::make<AuthoritiesListenerWrapper>(listener);
    ScopedAStatus status = mCommStack.certificateAuthority->addAuthoritiesListener(wrapper);
    if (status.isOk()) {
        mAuthoritiesListener = wrapper;
    }
    return SdvGatewayResult::fromScopedAStatus(status);
}

SdvGatewayResult SdvGatewaySessionImpl::requestCertificateChain(
        const RequestCertificateChainParams& params, RequestCertificateChainResult* outResult) {
    if (!mIsRegistered.load()) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::FAILED_PRECONDITION,
                                         "not allowed before init comms");
    }
    if (mUseInsecureRpc.load()) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::FAILED_PRECONDITION,
                                         "not allowed in insecure mode");
    }

    std::string certChainPem;
    ScopedAStatus status =
            mCommStack.certificateAuthority->requestCertification(params.certificationRequestPem,
                                                                  &certChainPem);
    if (status.isOk()) {
        *outResult = RequestCertificateChainResult{
                .certificateChainPem = std::move(certChainPem),
        };
    }
    return SdvGatewayResult::fromScopedAStatus(status);
}

SdvGatewayResult SdvGatewaySessionImpl::registerRpcServer(
        const RegisterRpcServerParams& registerRpcServerParams) {
    std::vector<uint8_t>
            clonedValueHolder(registerRpcServerParams.serverUnitMetadata.valueHolder.begin(),
                              registerRpcServerParams.serverUnitMetadata.valueHolder.end());
    SdApplicationMetadata appMetadata(SdApplicationMetadata::TypedMetadata{ServerUnitMetadata{
                                              registerRpcServerParams.serverUnitMetadata.version}},
                                      clonedValueHolder);

    RegistrationToken registrationToken;
    const auto serviceMgrResult =
            mCommStack.privilegedServiceRegistrationAgent
                    ->registerServiceUnitForProcess(registerRpcServerParams.serviceUnitName,
                                                    CommsUnitType{
                                                            .sdvPackageName =
                                                                    registerRpcServerParams.unitType
                                                                            .sdvPackageName,
                                                            .serviceBundleName =
                                                                    registerRpcServerParams.unitType
                                                                            .serviceBundleName,
                                                            .typeName = registerRpcServerParams
                                                                                .unitType.typeName,
                                                    },
                                                    AccessControl{}, appMetadata,
                                                    currentCallerProcessId(), &registrationToken);

    if (!serviceMgrResult.isOk()) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INTERNAL,
                                         "Service Discovery Registration Agent failed to register "
                                         "service");
    }
    // Register listening port of server with RpcAgent.
    const auto rpcAgentResult =
            mCommStack.rpcAgent->registerServerPort(registrationToken,
                                                    registerRpcServerParams.listeningPort);
    if (!rpcAgentResult.isOk()) {
        return SdvGatewayResult::
                failure(SdvGatewayStatusCode::INTERNAL,
                        "RPC Agent failed to register the service's listening port " +
                                std::to_string(registerRpcServerParams.listeningPort));
    }

    ALOGI("Server created successfully for: %s at port %d",
          registerRpcServerParams.serviceUnitName.c_str(), registerRpcServerParams.listeningPort);
    return SdvGatewayResult::ok();
}

SdvGatewayResult SdvGatewaySessionImpl::unregisterRpcServer(const std::string& serviceUnitName) {
    const auto serviceMgrResult =
            mCommStack.privilegedServiceRegistrationAgent
                    ->unregisterServiceUnitForProcess(serviceUnitName, currentCallerProcessId());

    if (!serviceMgrResult.isOk()) {
        return SdvGatewayResult::
                failure(SdvGatewayStatusCode::INTERNAL,
                        "Service Discovery Registration Agent failed to unregister service");
    }
    ALOGI("Server unregistered successfully for: %s", serviceUnitName.c_str());
    return SdvGatewayResult::ok();
}

SdvGatewayResult SdvGatewaySessionImpl::findRpcServerByName(
        const FindRpcServerByNameParams& findRpcServerByNameParams,
        FindRpcServerResult* outFindRpcServerResult) {
    // Find service using Service Discovery.
    UnitNameParameters unitNameParameters = {
            findRpcServerByNameParams.sdvVmName.empty()
                    ? std::nullopt
                    : std::make_optional(findRpcServerByNameParams.sdvVmName),  // sdvVmName
            findRpcServerByNameParams.packageName,                              // sdvPackageName
            findRpcServerByNameParams.serviceBundleName,                        // serviceBundleName
            findRpcServerByNameParams.serviceUnitName                           // unitName
    };

    auto listener = ndk::SharedRefBase::make<ServiceUnitFetchListenerImpl>();
    auto currentCallerPid = currentCallerProcessId();

    ScopedAStatus status = mCommStack.privilegedServiceDiscoveryAgent
                                   ->fetchServiceUnitsByNameForProcess(unitNameParameters, listener,
                                                                       currentCallerPid);

    const auto serviceUnitDefinitions = listener->getServiceUnitDefinitions();

    if (serviceUnitDefinitions.size() < 1) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::NOT_FOUND,
                                         "No services found for " +
                                                 findRpcServerByNameParams.serviceUnitName);
    }
    auto& serviceUnitDefinition = serviceUnitDefinitions[0];

    // Get remote server address from RpcAgent.
    std::string hostAndPort;
    const auto rpcAgentResult =
            mCommStack.rpcAgent->getAddressConnection(serviceUnitDefinition.identity.sid,
                                                      serviceUnitDefinition.serviceUnitName,
                                                      &hostAndPort);

    if (!rpcAgentResult.isOk()) {
        return SdvGatewayResult::
                failure(SdvGatewayStatusCode::INTERNAL,
                        "RPC Agent failed to get the remote server's address for " +
                                findRpcServerByNameParams.serviceUnitName);
    }

    const auto pos = hostAndPort.find_last_of(':');
    if (pos == std::string::npos || pos == 0 || pos == hostAndPort.size() - 1) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INTERNAL,
                                         "Failed to parse host/port: " + hostAndPort);
    }

    SocketAddress socketAddress;
    socketAddress.host = hostAndPort.substr(0, pos);
    const char* portStrBegin = hostAndPort.data() + pos + 1;
    const char* portStrEnd = hostAndPort.data() + hostAndPort.size();
    auto conversionResult =
            std::from_chars(portStrBegin, portStrEnd, /* output value */ socketAddress.port);
    if (conversionResult.ec != std::errc{}) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INTERNAL,
                                         "Failed to parse port number: " + hostAndPort);
    }

    *outFindRpcServerResult = FindRpcServerResult{
            .socketAddress = socketAddress,
            .subjectAlternativeName = fqinAsDns(serviceUnitDefinition.identity.name),
            .vmName = serviceUnitDefinition.identity.name.sdvVmName,
    };

    ALOGI("Connected to service %s at address %s",
          findRpcServerByNameParams.serviceUnitName.c_str(), hostAndPort.c_str());

    return SdvGatewayResult::ok();
}

SdvGatewayResult SdvGatewaySessionImpl::subscribeToPublicationByName(
        const std::string& sdvVmName, const std::string& sdvPackageName,
        const std::string& serviceBundleName, const std::string& serviceUnitName,
        std::shared_ptr<DataTunnelSubscriptionImpl>* outPublication) {
    auto listener = ndk::SharedRefBase::make<ServiceUnitFetchListenerImpl>();
    auto currentCallerPid = currentCallerProcessId();
    ScopedAStatus status =
            mCommStack.privilegedServiceDiscoveryAgent->fetchServiceUnitsByNameForProcess(
                    UnitNameParameters{
                            .sdvVmName = sdvVmName.empty() ? std::nullopt
                                                           : std::make_optional(sdvVmName),
                            .sdvPackageName = sdvPackageName,
                            .serviceBundleName = serviceBundleName,
                            .unitName = serviceUnitName,
                    },
                    listener, currentCallerPid);
    const auto serviceUnitDefinitions = listener->getServiceUnitDefinitions();

    if (!status.isOk()) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INTERNAL,
                                         status.getDescription().c_str());
    }
    if (serviceUnitDefinitions.empty()) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INTERNAL,
                                         "No publication service unit found");
    }
    if (serviceUnitDefinitions.size() > 1) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INTERNAL,
                                         "Multiple publication service units found");
    }
    const auto& serviceUnitDefinition = serviceUnitDefinitions[0];
    if (serviceUnitDefinition.appMetadata.typedMetadata.getTag() !=
        ApplicationMetadata::TypedMetadata::Tag::publisherUnit) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INTERNAL,
                                         "Service does not container publisher metadata");
    }
    const auto& commsPublisherUnitMetadata =
            serviceUnitDefinition.appMetadata.typedMetadata
                    .get<ApplicationMetadata::TypedMetadata::Tag::publisherUnit>();
    CommsPublicationDescriptor commsPublicationDescriptor;
    status = mCommStack.dataTunnelAgent->SubscribeToPublication(
            UnitIdentifier{
                    .service_identity = serviceUnitDefinition.identity,
                    .unit_name = serviceUnitName,
            },
            &commsPublicationDescriptor);

    if (!status.isOk()) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INTERNAL,
                                         "Cannot subscribe to DT publication: " +
                                                 status.getDescription());
    }
    *outPublication = std::make_shared<
            DataTunnelSubscriptionImpl>(mCommStack.dataTunnelAgent,
                                        /*privilegedServiceRegistrationAgent*/ nullptr,
                                        /*serviceUnitName*/ "",
                                        /*callerProcessIdentifier*/ ProcessIdentifier{},
                                        fromCommsPublicationDescriptor(
                                                std::move(commsPublicationDescriptor)),
                                        PublisherUnitMetadata{
                                                .version = commsPublisherUnitMetadata.version,
                                                .messageSizeBytes =
                                                        commsPublisherUnitMetadata.message_size,
                                                .messageCount =
                                                        commsPublisherUnitMetadata.message_count,
                                        });
    std::lock_guard guard(mPublicationsMutex);
    mPublications.push_back(*outPublication);

    return SdvGatewayResult::ok();
}

SdvGatewayResult SdvGatewaySessionImpl::takeOwnershipOfClientDescriptor(
        ClientDescriptor* out_client_desc) {
    std::lock_guard guard(mRegistrationMutex);
    if (mDataTunnelClientDescriptor == CommsClientDescriptor{}) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INTERNAL,
                                         "Failed to return filled ClientDescriptor. "
                                         "Likely means it was already returned");
    }
    *out_client_desc = ClientDescriptor{
            .clientId = mDataTunnelClientDescriptor.client_id,
            .readPipeHandle = std::move(mDataTunnelClientDescriptor.comm_pipe_handle.fds[0]),
            .writePipeHandle = std::move(mDataTunnelClientDescriptor.comm_pipe_handle.fds[1]),
    };
    mDataTunnelClientDescriptor = CommsClientDescriptor{};
    return SdvGatewayResult::ok();
}

SdvGatewayResult SdvGatewaySessionImpl::getRpcNetworkHandle(int64_t* outValue) {
    auto gatewayContext = mGatewayContext.lock();
    if (gatewayContext == nullptr) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INTERNAL,
                                         "RPC network interface not yet available");
    }

    return gatewayContext->getRpcNetworkHandle(outValue);
}

SdvGatewayResult SdvGatewaySessionImpl::setListener(
        const std::shared_ptr<ISdvGatewaySessionListener>& listener) {
    if (listener == nullptr) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INVALID_ARGUMENT,
                                         "listener is null");
    }

    auto gatewayContext = mGatewayContext.lock();
    if (gatewayContext == nullptr) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INTERNAL,
                                         "RPC network interface not yet available");
    }

    {
        std::lock_guard guard(mListenerMutex);
        if (mListener != nullptr) {
            return SdvGatewayResult::failure(SdvGatewayStatusCode::ALREADY_EXISTS,
                                             "listener is already set");
        }
        mListener = listener;
    }
    gatewayContext->addRpcNetworkHandleListener(listener);
    return SdvGatewayResult::ok();
}

}  // namespace android::sdv::gateway
