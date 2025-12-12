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

#pragma once

#include "CommStackForGateway.h"
#include "IdentityVerifierImpl.h"
#include "SdvGatewayConfig.h"
#include "SdvGatewayResult.h"

#include <aidl/google/sdv/gateway/ISdvGatewaySessionListener.h>
#include <aidl/google/sdv/packagemanagerproxy/IPackageManagerProxy.h>
#include <aidl/google/sdv/privileged/gatewaynetworking/CarPowerState.h>
#include <aidl/google/sdv/privileged/gatewaynetworking/INetworkStateListener.h>
#include <android/binder_ibinder.h>

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>

namespace android::sdv::gateway {

// Class that holds global SDV Gateway state and implements global SDV Gateway functions. Caches the
// AIDL service references and stores the RPC network handle.
class SdvGatewayContextImpl {
public:
    SdvGatewayContextImpl(
            const SdvGatewayConfig& sdvGatewayConfig,
            const CommStackForGateway& commStack = CommStackForGateway{},
            std::shared_ptr<aidl::google::sdv::packagemanagerproxy::IPackageManagerProxy>
                    pmProxyService = nullptr);
    ~SdvGatewayContextImpl();

    void waitForServices();
    bool waitForNetworkReadyProp(const std::string& propertyName);

    const CommStackForGateway& commStack() const;
    std::shared_ptr<aidl::google::sdv::packagemanagerproxy::IPackageManagerProxy> pmProxyService()
            const;
    void addRpcNetworkHandleListener(
            std::shared_ptr<aidl::google::sdv::gateway::ISdvGatewaySessionListener> listener);
    void removeRpcNetworkHandleListener(
            std::shared_ptr<aidl::google::sdv::gateway::ISdvGatewaySessionListener> listener);

    inline void setIdentityVerifier(std::shared_ptr<IdentityVerifierImpl> identityVerifier) {
        mIdentityVerifier = identityVerifier;
    }

    inline std::shared_ptr<IdentityVerifierImpl> getIdentityVerifier() const {
        return mIdentityVerifier;
    }

    // Returns the RPC network interface name. Can only be called by the Java GatewayNetworking
    // service.
    SdvGatewayResult getRpcNetworkInterfaceName(std::string* rpcNetworkInterfaceName);

    // Sets the RPC network handle. Can only be called by the Java GatewayNetworking service.
    SdvGatewayResult setRpcNetworkHandle(int64_t value);

    // Returns the RPC network handle or UNAVAILABLE (until the Java GatewayNetworking service sets
    // the network handle), allowing the client to add a listener and enable RPC once the handler is
    // available. Only used internally by the SDV gateway.
    SdvGatewayResult getRpcNetworkHandle(int64_t* outValue);

    // Receives the event when the car power state changed. The newState is expected to be one of
    // the values of android.car.hardware.power.CarPowerManager.STATE_*.
    SdvGatewayResult onCarPowerStateChanged(
            aidl::google::sdv::privileged::gatewaynetworking::CarPowerState newState);

    // Returns the config for SDV gateway.
    const SdvGatewayConfig& getSdvGatewayConfig();

    // Sets the callback to be invoked when car power state changed.
    // This method is for passing related signal to data tunnel agent for service registration.
    void setOnCarPowerStateChangedCallback(
            std::function<void(aidl::google::sdv::privileged::gatewaynetworking::CarPowerState)>
                    callback);

    SdvGatewayResult registerNetworkStateListener(
            std::shared_ptr<aidl::google::sdv::privileged::gatewaynetworking::INetworkStateListener>
                    listener);
    SdvGatewayResult setNetworkServiceWatcher(const ndk::SpAIBinder& linkToDeath);

    // React to Java networking service death (corresponding to System Server crash).
    // Is public and static to allow the method to be called from the C callback used by
    // AIBinder_linkToDeath.
    static void onNetworkServiceDeath(intptr_t cookie);

    // Clears the context used by the Java networking service death watcher. When set, a cookie
    // checks if the call is permitted (e.g. callback from AIBinder_linkToDeath is still valid). Is
    // public and static to allow the method to be called from the C callback used by
    // AIBinder_linkToDeath.
    static void clearNetworkServiceContext(std::optional<intptr_t> cookie);

private:
    static constexpr char kGatewayNetworkingPackageName[] = "com.google.sdv.gateway.networking";

    SdvGatewayResult checkCallerAuthorizedForNetworkRequests();

    // Sets the RPC network handle without the caller check.
    SdvGatewayResult setRpcNetworkHandleInternal(int64_t value);
    void clearNetworkServiceWatcherInternal();
    intptr_t prelinkNetworkServiceWatcher();

    SdvGatewayConfig mSdvGatewayConfig;
    CommStackForGateway mCommStack;
    std::shared_ptr<aidl::google::sdv::packagemanagerproxy::IPackageManagerProxy> mPmProxyService;
    AIBinder_DeathRecipient* mNetworkServiceDeathRecipient;
    std::atomic<std::optional<int64_t>> mRpcNetworkHandle{std::nullopt};
    std::atomic<bool> mRpcNetworkReadyNotified{false};

    std::mutex mSessionListenersMutex;
    std::set<std::shared_ptr<aidl::google::sdv::gateway::ISdvGatewaySessionListener>>
            mSessionListeners;

    std::mutex mOnCarPowerStateChangedCallbackMutex;
    std::mutex mNetworkStateListenersMutex;
    std::set<std::shared_ptr<
            aidl::google::sdv::privileged::gatewaynetworking::INetworkStateListener>>
            mNetworkStateListeners;

    std::function<void(aidl::google::sdv::privileged::gatewaynetworking::CarPowerState)>
            mOnCarPowerStateChangedCallback;

    std::shared_ptr<IdentityVerifierImpl> mIdentityVerifier;

    std::mutex mNetworkServiceBinderMutex;
    ndk::SpAIBinder mNetworkServiceBinder;

    // TODO: b/453984640 - Rework to avoid using static fields.
    static std::mutex sNetworkServiceDeathMutex;
    static SdvGatewayContextImpl* sNetworkServiceDeathContext;
    static intptr_t sNetworkServiceDeathCookie;
};

}  // namespace android::sdv::gateway
