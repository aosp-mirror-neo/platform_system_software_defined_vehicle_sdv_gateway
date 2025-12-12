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

#include <aidl/google/sdv/privileged/gatewaynetworking/CarPowerState.h>
#include <netinet/in.h>

#include <functional>
#include <string>

namespace google::sdv::gateway {

std::shared_ptr<::android::sdv::gateway::SdvGatewayContextImpl> createSdvGatewayContext(
        std::function<void(aidl::google::sdv::privileged::gatewaynetworking::CarPowerState)>
                powerStateChangedCallback,
        std::string configText);

void startPrivilegedGatewayNetworkingService(
        std::shared_ptr<::android::sdv::gateway::SdvGatewayContextImpl> gatewayContext);
void startSdvGatewayService(
        std::shared_ptr<::android::sdv::gateway::SdvGatewayContextImpl> gatewayContext);
void startAllSdvGatewayServices(
        std::function<void(aidl::google::sdv::privileged::gatewaynetworking::CarPowerState)>
                powerStateChangedCallback,
        const std::string& configText, std::function<void(in_addr)> dtAgentStartFunc,
        const std::string& networkReadyPropName);
void shutdownAllSdvGatewayServices(std::function<void()> dtAgentShutdownFunc);

}  // namespace google::sdv::gateway
