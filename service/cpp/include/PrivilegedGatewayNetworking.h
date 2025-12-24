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

#include "SdvGatewayContextImpl.h"

#include <aidl/google/sdv/privileged/gatewaynetworking/BnPrivilegedGatewayNetworking.h>
#include <android-base/result.h>

#include <atomic>
#include <memory>
#include <optional>
#include <string>

namespace google::sdv::gateway {

// Privileged APIs allowing the Java GatewayNetworking service to retrieve the RPC network interface
// and set the RPC network handle. The implementation checks the identity of the caller.
//
// This class overrides the IPrivilegedGatewayNetworking.aidl specific methods.
class PrivilegedGatewayNetworking final :
      public aidl::google::sdv::privileged::gatewaynetworking::BnPrivilegedGatewayNetworking {
public:
    static ::android::base::Result<std::shared_ptr<PrivilegedGatewayNetworking>> startService(
            std::shared_ptr<android::sdv::gateway::SdvGatewayContextImpl> gatewayContext);
    static void terminateService();

    ndk::ScopedAStatus getRpcNetworkInterfaceName(std::string* outValue) override;
    ndk::ScopedAStatus setRpcNetworkHandle(int64_t networkHandle) override;
    ndk::ScopedAStatus onCarPowerStateChanged(
            aidl::google::sdv::privileged::gatewaynetworking::CarPowerState newState) override;
    ndk::ScopedAStatus registerNetworkStateListener(
            const std::shared_ptr<
                    aidl::google::sdv::privileged::gatewaynetworking::INetworkStateListener>&
                    listener) override;
    ndk::ScopedAStatus setNetworkServiceWatcher(const ndk::SpAIBinder& linkToDeath) override;

private:
    friend class ndk::SharedRefBase;

    PrivilegedGatewayNetworking(
            std::shared_ptr<android::sdv::gateway::SdvGatewayContextImpl> gatewayContext);
    ::android::base::Result<void> init();
    void terminate();

    static std::shared_ptr<PrivilegedGatewayNetworking> sPrivilegedGatewayNetworking;

    std::shared_ptr<android::sdv::gateway::SdvGatewayContextImpl> mGatewayContext;
};

}  // namespace google::sdv::gateway
