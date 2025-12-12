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

#include <aidl/google/sdv/gateway/BnSdvGateway.h>
#include <android-base/result.h>

#include <memory>
#include <string>

namespace google::sdv::gateway {

// SDV Gateway on IVI service implementation.
// The SDV Gateway on IVI works with SDV Comms components brought up to run on
// IVI's runtime and enables calling applications and services to communicate with remote
// services using SDV Service Discovery (SDV-SD), SDV RPC and SDV Data Tunnel (SDV-DT),
//
// This class overrides the ISdvGateway.aidl specific methods.
class SdvGateway final : public aidl::google::sdv::gateway::BnSdvGateway {
public:
    static ::android::base::Result<std::shared_ptr<SdvGateway>> startService(
            std::shared_ptr<android::sdv::gateway::SdvGatewayContextImpl> gatewayContext);
    static void terminateService();

    ndk::ScopedAStatus getVersion(std::string* _aidl_return) override;
    ndk::ScopedAStatus createSession(
            std::shared_ptr<aidl::google::sdv::gateway::ISdvGatewaySession>* _aidl_return) override;

private:
    friend class ndk::SharedRefBase;

    SdvGateway(std::shared_ptr<android::sdv::gateway::SdvGatewayContextImpl> gatewayContext);
    ::android::base::Result<void> init();
    void terminate();

    static std::shared_ptr<SdvGateway> sSdvGateway;

    std::shared_ptr<android::sdv::gateway::SdvGatewayContextImpl> mGatewayContext;
};

}  // namespace google::sdv::gateway
