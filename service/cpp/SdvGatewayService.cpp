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

#define LOG_TAG "SdvGatewayService"

#include "SdvGatewayService.h"

#include "PrivilegedGatewayNetworking.h"
#include "SdvGateway.h"
#include "SdvGatewayConfig.h"
#include "SdvGatewayContextImpl.h"

#include <log/log.h>
#include <net/if.h>
#include <netinet/in.h>

#include <sys/system_properties.h>

#include <cstdlib>
#include <functional>
#include <iterator>
#include <string>

namespace google::sdv::gateway {

namespace {
using ::android::sdv::gateway::SdvGatewayConfig;
using ::android::sdv::gateway::SdvGatewayContextImpl;
using ::android::sdv::gateway::SdvGatewayResult;
}  // namespace

std::shared_ptr<SdvGatewayContextImpl> createSdvGatewayContext(const std::string& configText) {
    SdvGatewayResult result;
    auto maybeSdvGatewayConfig = SdvGatewayConfig::createFromJson(configText, &result);
    if (!result.isOk()) {
        ALOGE("Failed to parse gateway config: %s", result.errorMessage.c_str());
        exit(1);
    }
    return std::make_shared<SdvGatewayContextImpl>(*maybeSdvGatewayConfig);
}

void startPrivilegedGatewayNetworkingService(
        std::shared_ptr<SdvGatewayContextImpl> gatewayContext) {
    // Start the PrivilegedGatewayNetworking service
    auto result = PrivilegedGatewayNetworking::startService(gatewayContext);
    if (!result.ok()) {
        ALOGE("PrivilegedGatewayNetworking service failed to start: %s",
              result.error().message().c_str());
        PrivilegedGatewayNetworking::terminateService();
        exit(result.error().code());
    }
}

void startSdvGatewayService(std::shared_ptr<SdvGatewayContextImpl> gatewayContext) {
    // Start the SdvGateway service
    auto result = SdvGateway::startService(gatewayContext);
    if (!result.ok()) {
        ALOGE("SdvGateway service failed to start: %s", result.error().message().c_str());
        SdvGateway::terminateService();
        PrivilegedGatewayNetworking::terminateService();
        exit(result.error().code());
    }
}

void startAllSdvGatewayServices(const std::string& configText) {
    // Create the context object for the SDV Gateway
    auto gatewayContext = createSdvGatewayContext(configText);
    ALOGI("SdvGateway PrivilegedGatewayNetworking service starting...");
    startPrivilegedGatewayNetworkingService(gatewayContext);

    gatewayContext->waitForServices();

    // Start the SdvGateway service
    ALOGI("SdvGateway service starting...");
    startSdvGatewayService(gatewayContext);
    ALOGI("SdvGateway service started");
}

void shutdownAllSdvGatewayServices() {
    SdvGateway::terminateService();
    PrivilegedGatewayNetworking::terminateService();
}

}  // namespace google::sdv::gateway
