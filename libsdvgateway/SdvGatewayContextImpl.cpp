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

#include "SdvGatewayContextImpl.h"

#include "SdvGatewayConfig.h"
#include "SdvGatewayResult.h"

#include <android-base/logging.h>
#include <android-base/properties.h>
#include <android/binder_manager.h>
#include <android/multinetwork.h>
#include <log/log.h>

#include <inttypes.h>
#include <sys/system_properties.h>

#include <algorithm>

namespace android::sdv::gateway {

namespace {
using aidl::google::sdv::gateway::ISdvGatewaySessionListener;
using aidl::google::sdv::gateway::SdvGatewayStatusCode;
using aidl::google::sdv::packagemanagerproxy::IPackageManagerProxy;
using aidl::google::sdv::privileged::gatewaynetworking::CarPowerState;
using aidl::google::sdv::privileged::gatewaynetworking::INetworkStateListener;

const char* VENDOR_RPC_READY_PROPERTY_NAME = "ro.vendor.sdv.rpc.network.ready";
const char* VENDOR_RPC_AVAILABLE_PROPERTY_NAME = "vendor.sdv.rpc.network.available";

// Callback called after the unlinkToDeath, or after the binder died, or after the death recipient
// is deleted.
static void NetworkServiceOnUnlink(void* cookie) {
    int cookieValue = reinterpret_cast<intptr_t>(cookie);
    SdvGatewayContextImpl::clearNetworkServiceContext(std::make_optional(cookieValue));
}

static void NetworkServiceBinderDied(void* cookie) {
    ALOGD("NetworkServiceBinderDied");
    SdvGatewayContextImpl::onNetworkServiceDeath(reinterpret_cast<intptr_t>(cookie));
}
}  // namespace

std::mutex SdvGatewayContextImpl::sNetworkServiceDeathMutex;
SdvGatewayContextImpl* SdvGatewayContextImpl::sNetworkServiceDeathContext = nullptr;
intptr_t SdvGatewayContextImpl::sNetworkServiceDeathCookie = 0;

SdvGatewayContextImpl::SdvGatewayContextImpl(
        const SdvGatewayConfig& sdvGatewayConfig, const CommStackForGateway& commStack,
        std::shared_ptr<aidl::google::sdv::packagemanagerproxy::IPackageManagerProxy>
                pmProxyService) :
      mSdvGatewayConfig(sdvGatewayConfig),
      mCommStack(commStack),
      mPmProxyService(pmProxyService),
      mNetworkServiceDeathRecipient(AIBinder_DeathRecipient_new(NetworkServiceBinderDied)) {
    // The onUnlink callback clears the context from the cookie. This avoids use after free for this
    // context if the binder dies after the this is deleted but before the binder thread pool is
    // shutdown.
    AIBinder_DeathRecipient_setOnUnlinked(mNetworkServiceDeathRecipient, NetworkServiceOnUnlink);
    if (mPmProxyService == nullptr) {
        mPmProxyService =
                IPackageManagerProxy::fromBinder(ndk::SpAIBinder(AServiceManager_waitForService(
                        "google.sdv.packagemanagerproxy.IPackageManagerProxy/default")));
    }
}

SdvGatewayContextImpl::~SdvGatewayContextImpl() {
    // Clear the this context from the cookie to avoid use a after free if the death recipient
    // triggers immediately after the context is destroyed.
    {
        std::lock_guard guard(mNetworkServiceBinderMutex);
        clearNetworkServiceWatcherInternal();
        AIBinder_DeathRecipient_delete(mNetworkServiceDeathRecipient);
        mNetworkServiceDeathRecipient = nullptr;
    }
    ALOGI("~SdvGatewayContextImpl()");
}

void SdvGatewayContextImpl::waitForServices() {
    mCommStack.waitForServices();
}

bool SdvGatewayContextImpl::waitForNetworkReadyProp(const std::string& propertyName) {
    return ::android::base::WaitForProperty(propertyName, "true");
}

const CommStackForGateway& SdvGatewayContextImpl::commStack() const {
    return mCommStack;
}

std::shared_ptr<aidl::google::sdv::packagemanagerproxy::IPackageManagerProxy>
SdvGatewayContextImpl::pmProxyService() const {
    return mPmProxyService;
}

void SdvGatewayContextImpl::addRpcNetworkHandleListener(
        std::shared_ptr<ISdvGatewaySessionListener> listener) {
    std::lock_guard guard(mSessionListenersMutex);
    mSessionListeners.insert(listener);
}

void SdvGatewayContextImpl::removeRpcNetworkHandleListener(
        std::shared_ptr<ISdvGatewaySessionListener> listener) {
    std::lock_guard guard(mSessionListenersMutex);
    mSessionListeners.erase(listener);
}

SdvGatewayResult SdvGatewayContextImpl::getRpcNetworkInterfaceName(
        std::string* rpcNetworkInterfaceName) {
    auto result = checkCallerAuthorizedForNetworkRequests();
    if (!result.isOk()) {
        return result;
    }

    if (mCommStack.rpcAgent == nullptr) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INTERNAL, "RPC Agent is null");
    }

    std::string iface;
    const auto rpcAgentResult = mCommStack.rpcAgent->getNetworkInterfaceName(&iface);
    if (!rpcAgentResult.isOk()) {
        return SdvGatewayResult::
                failure(SdvGatewayStatusCode::INTERNAL,
                        "RPC Agent failed to return a valid network interface name");
    }

    *rpcNetworkInterfaceName = iface;
    return SdvGatewayResult::ok();
}

SdvGatewayResult SdvGatewayContextImpl::setRpcNetworkHandle(int64_t value) {
    auto result = checkCallerAuthorizedForNetworkRequests();
    if (!result.isOk()) {
        return result;
    }
    return setRpcNetworkHandleInternal(value);
}

SdvGatewayResult SdvGatewayContextImpl::setRpcNetworkHandleInternal(int64_t value) {
    auto oldNetworkHandle = mRpcNetworkHandle.exchange(std::make_optional(value));
    if ((!oldNetworkHandle.has_value()) || oldNetworkHandle.value() != value) {
        ALOGI("RPC network handled changed from %" PRIx64 " to %" PRIx64,
              oldNetworkHandle.value_or(NETWORK_UNSPECIFIED), value);
        // Notify the listeners
        {
            std::lock_guard guard(mSessionListenersMutex);
            for (const auto& listener : mSessionListeners) {
                listener->onEvent(
                        ISdvGatewaySessionListener::EventType::RPC_NETWORK_HANDLE_CHANGED);
            }
        }
        // Set the system properties
        bool isReadyNotified = mRpcNetworkReadyNotified.exchange(true);
        if (!isReadyNotified) {
            bool setResult = ::android::base::SetProperty(VENDOR_RPC_READY_PROPERTY_NAME, "true");
            ALOGD("Set %s=true finished with status: %d", VENDOR_RPC_READY_PROPERTY_NAME,
                  setResult);
        } else {
            const char* availableValue = (value != NETWORK_UNSPECIFIED) ? "true" : "false";
            ALOGD("setRpcNetworkAvailableProp %s", availableValue);
            bool setResult = ::android::base::SetProperty(VENDOR_RPC_AVAILABLE_PROPERTY_NAME,
                                                          availableValue);
            ALOGD("Set %s=%s finished with status: %d", VENDOR_RPC_AVAILABLE_PROPERTY_NAME,
                  availableValue, setResult);
        }

        if (mSdvGatewayConfig.shouldPropagateRpcToDataTunnel()) {
            if (value != NETWORK_UNSPECIFIED) {
                android_setprocnetwork(value);
            }

            // FIXME: Simulate SUSPEND_ENTER when network is down, and simulate SUSPEND_EXIT when
            // network is back on. This acts as a full suspend cycle when the value is just changed,
            // and issue setprocnetwork before restarting the services.
            std::lock_guard guard(mOnCarPowerStateChangedCallbackMutex);
            if (mOnCarPowerStateChangedCallback) {
                mOnCarPowerStateChangedCallback(CarPowerState::POST_SUSPEND_ENTER);
                if (value != NETWORK_UNSPECIFIED) {
                    mOnCarPowerStateChangedCallback(CarPowerState::SUSPEND_EXIT);
                }
            }
            ALOGD("DT finished handling power state change");
        }

        if (mSdvGatewayConfig.shouldPropagateRpcToServiceDiscovery()) {
            // FIXME: This assumes only ServiceDiscovery is listening to the network state change
            // using the Gateway networking AIDL API.
            std::lock_guard guard(mNetworkStateListenersMutex);
            for (const auto& listener : mNetworkStateListeners) {
                listener->onSdvNetworkHandleChanged(value);
            }
        }
    } else {
        ALOGD("Ignore RPC network change for handle %" PRIx64, value);
    }
    return SdvGatewayResult::ok();
}

SdvGatewayResult SdvGatewayContextImpl::getRpcNetworkHandle(int64_t* outValue) {
    auto networkHandle = mRpcNetworkHandle.load();
    if (!networkHandle.has_value()) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::UNAVAILABLE,
                                         "RPC network handle not yet available");
    }
    *outValue = networkHandle.value();
    return SdvGatewayResult::ok();
}

SdvGatewayResult SdvGatewayContextImpl::onCarPowerStateChanged(CarPowerState newState) {
    ALOGI("CarPowerState changed to %" PRId32, newState);
    {
        std::lock_guard guard(mOnCarPowerStateChangedCallbackMutex);
        if (mOnCarPowerStateChangedCallback) {
            mOnCarPowerStateChangedCallback(newState);
        }
    }
    ALOGD("DT finished handling power state change");
    {
        std::lock_guard guard(mNetworkStateListenersMutex);
        for (const auto& listener : mNetworkStateListeners) {
            listener->onCarPowerStateChanged(newState);
        }
    }
    return SdvGatewayResult::ok();
}

SdvGatewayResult SdvGatewayContextImpl::registerNetworkStateListener(
        std::shared_ptr<INetworkStateListener> listener) {
    if (listener == nullptr) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INVALID_ARGUMENT,
                                         "Listener is null");
    }

    ALOGI("Registering new listener for SdvGatewayNetworking");

    {
        std::lock_guard guard(mNetworkStateListenersMutex);
        mNetworkStateListeners.insert(listener);
    }
    if (mSdvGatewayConfig.shouldPropagateRpcToServiceDiscovery()) {
        listener->onSdvNetworkHandleChanged(mRpcNetworkHandle.load().value_or(NETWORK_UNSPECIFIED));
    }
    return SdvGatewayResult::ok();
}

void SdvGatewayContextImpl::clearNetworkServiceWatcherInternal() {
    if (mNetworkServiceBinder == nullptr) {
        return;
    }
    // Prevent any linked watcher from executing by clearing the cookie.
    clearNetworkServiceContext(/*cookie=*/std::nullopt);
    binder_status_t binderStatus =
            AIBinder_unlinkToDeath(mNetworkServiceBinder.get(), mNetworkServiceDeathRecipient,
                                   /*cookie=*/nullptr);
    // Unlink to death should fail because the binder should already be dead. A success might
    // indicate unexpected behavior.
    if (binderStatus == STATUS_OK) {
        ALOGW("Unlink to death succeeded. Might indicate unexpected behavior unless the gateway is "
              "shutting down");
    }
    mNetworkServiceBinder = nullptr;
}

SdvGatewayResult SdvGatewayContextImpl::setNetworkServiceWatcher(
        const ndk::SpAIBinder& linkToDeath) {
    std::lock_guard guard(mNetworkServiceBinderMutex);
    clearNetworkServiceWatcherInternal();
    mNetworkServiceBinder = linkToDeath;
    if (mNetworkServiceBinder != nullptr) {
        intptr_t cookie = prelinkNetworkServiceWatcher();
        auto binderStatus =
                AIBinder_linkToDeath(mNetworkServiceBinder.get(), mNetworkServiceDeathRecipient,
                                     reinterpret_cast<void*>(static_cast<intptr_t>(cookie)));
        if (binderStatus != STATUS_OK) {
            SdvGatewayResult::failure(SdvGatewayStatusCode::INTERNAL,
                                      "Could not link to binder death with status " +
                                              std::to_string(binderStatus));
        }
    }
    return SdvGatewayResult::ok();
}

intptr_t SdvGatewayContextImpl::prelinkNetworkServiceWatcher() {
    std::lock_guard guard(sNetworkServiceDeathMutex);
    sNetworkServiceDeathContext = this;
    sNetworkServiceDeathCookie++;
    return sNetworkServiceDeathCookie;
}

void SdvGatewayContextImpl::onNetworkServiceDeath(intptr_t cookie) {
    std::lock_guard guard(sNetworkServiceDeathMutex);
    if (sNetworkServiceDeathContext == nullptr) {
        return;
    }
    // A mismatched cookie indicates that the death event of the previous binder occurred while a
    // new death watcher was being registered.
    if (sNetworkServiceDeathCookie != cookie) {
        return;
    }
    sNetworkServiceDeathContext->setRpcNetworkHandleInternal(NETWORK_UNSPECIFIED);
    sNetworkServiceDeathContext = nullptr;
}

void SdvGatewayContextImpl::clearNetworkServiceContext(std::optional<intptr_t> cookie) {
    std::lock_guard guard(sNetworkServiceDeathMutex);
    // A mismatched cookie indicates that the death event of the previous binder occurred while a
    // new death watcher was being registered.
    if (cookie.has_value() && cookie.value() != sNetworkServiceDeathCookie) {
        return;
    }
    sNetworkServiceDeathContext = nullptr;
}

void SdvGatewayContextImpl::setOnCarPowerStateChangedCallback(
        std::function<void(aidl::google::sdv::privileged::gatewaynetworking::CarPowerState)>
                callback) {
    std::lock_guard guard(mOnCarPowerStateChangedCallbackMutex);
    mOnCarPowerStateChangedCallback = callback;
}

SdvGatewayResult SdvGatewayContextImpl::checkCallerAuthorizedForNetworkRequests() {
    if (mPmProxyService == nullptr) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INTERNAL, "mPmProxyService is null");
    }

    std::vector<int32_t> uids{static_cast<int32_t>(AIBinder_getCallingUid())};
    std::vector<std::string> fetchedNames;
    const auto result = mPmProxyService->getNamesForUids(uids, &fetchedNames);
    if (!result.isOk()) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INTERNAL,
                                         "Failed to getNamesForUids with exception " +
                                                 std::to_string(result.getExceptionCode()) +
                                                 ", error " +
                                                 std::to_string(result.getServiceSpecificError()) +
                                                 ", message " + result.getMessage());
    }
    if (fetchedNames.size() != 1) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INTERNAL,
                                         "Package manager fetched incorrect number of names " +
                                                 std::to_string(fetchedNames.size()) +
                                                 " for calling application with uid " +
                                                 std::to_string(uids[0]) + ", cannot init comms!");
    }
    if (fetchedNames[0] != kGatewayNetworkingPackageName) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::PERMISSION_DENIED,
                                         fetchedNames[0] + " is not authorized");
    }
    return SdvGatewayResult::ok();
}

// Returns the config for SDV gateway.
const SdvGatewayConfig& SdvGatewayContextImpl::getSdvGatewayConfig() {
    return mSdvGatewayConfig;
}

}  // namespace android::sdv::gateway
