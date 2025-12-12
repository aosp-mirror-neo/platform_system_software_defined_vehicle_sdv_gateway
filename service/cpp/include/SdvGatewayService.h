// Copyright 2024 Google LLC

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
