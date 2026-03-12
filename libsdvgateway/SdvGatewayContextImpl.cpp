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
}  // namespace

SdvGatewayContextImpl::SdvGatewayContextImpl(
        const SdvGatewayConfig& sdvGatewayConfig, const CommStackForGateway& commStack,
        std::shared_ptr<aidl::google::sdv::packagemanagerproxy::IPackageManagerProxy>
                pmProxyService) :
      mSdvGatewayConfig(sdvGatewayConfig), mCommStack(commStack), mPmProxyService(pmProxyService) {
    if (mPmProxyService == nullptr) {
        mPmProxyService =
                IPackageManagerProxy::fromBinder(ndk::SpAIBinder(AServiceManager_waitForService(
                        "google.sdv.packagemanagerproxy.IPackageManagerProxy/default")));
    }
}

SdvGatewayContextImpl::~SdvGatewayContextImpl() {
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
        std::string* /*rpcNetworkInterfaceName*/) {
    return SdvGatewayResult::failure(SdvGatewayStatusCode::UNIMPLEMENTED, "Not supported");
}

SdvGatewayResult SdvGatewayContextImpl::setRpcNetworkHandle(int64_t /*value*/) {
    return SdvGatewayResult::failure(SdvGatewayStatusCode::UNIMPLEMENTED, "Not supported");
}

SdvGatewayResult SdvGatewayContextImpl::getRpcNetworkHandle(int64_t* /*outValue*/) {
    return SdvGatewayResult::failure(SdvGatewayStatusCode::UNIMPLEMENTED, "Not supported");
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
    return SdvGatewayResult::ok();
}

SdvGatewayResult SdvGatewayContextImpl::setNetworkServiceWatcher(
        const ndk::SpAIBinder& /*linkToDeath*/) {
    return SdvGatewayResult::failure(SdvGatewayStatusCode::UNIMPLEMENTED, "Not supported");
}

void SdvGatewayContextImpl::setOnCarPowerStateChangedCallback(
        std::function<void(aidl::google::sdv::privileged::gatewaynetworking::CarPowerState)>
                callback) {
    std::lock_guard guard(mOnCarPowerStateChangedCallbackMutex);
    mOnCarPowerStateChangedCallback = callback;
}

// Returns the config for SDV gateway.
const SdvGatewayConfig& SdvGatewayContextImpl::getSdvGatewayConfig() {
    return mSdvGatewayConfig;
}

}  // namespace android::sdv::gateway
