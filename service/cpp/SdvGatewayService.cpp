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

#include "IdentityVerifier.h"
#include "IdentityVerifierImpl.h"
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
using ::android::sdv::gateway::IdentityVerifierImpl;
using ::android::sdv::gateway::SdvGatewayConfig;
using ::android::sdv::gateway::SdvGatewayContextImpl;
using ::android::sdv::gateway::SdvGatewayResult;

// Flag storing if the DT agent was created. This is needed because shutting down the DT agent does
// not internally check if the service exists.
static bool gIsDtAgentCreated = false;

const char* NETWORK_INTERFACE_PROPERTY_NAME = "ro.boot.sdv.rpc.interface";

std::string getRpcNetworkInterfaceName() {
    // We are using the __system_property_find and __system_property_read_callback API (instead of
    // the android::base::GetProperty C++ API wrapping this internal C APIs) because the C APIs
    // allow us to differentiate between property does not exist and empty property value.
    const prop_info* property = __system_property_find(NETWORK_INTERFACE_PROPERTY_NAME);
    if (property == nullptr) {
        ALOGE("Unable to find system property %s", NETWORK_INTERFACE_PROPERTY_NAME);
        return "";
    }

    // The __system_property_read_callback is a blocking call executed in the calling thread.
    std::string networkInterfaceName;
    __system_property_read_callback(
            property,
            [](void* cookie, const char*, const char* value, unsigned) {
                auto networkInterfaceName = reinterpret_cast<std::string*>(cookie);
                *networkInterfaceName = value;
            },
            &networkInterfaceName);

    if (networkInterfaceName.empty()) {
        ALOGE("Unable to read system property %s", NETWORK_INTERFACE_PROPERTY_NAME);
    }
    return networkInterfaceName;
}

bool getRpcNetworkInterfaceAddress(in_addr* outAddress) {
    std::string interfaceName = getRpcNetworkInterfaceName();
    if (interfaceName.empty()) {
        return false;
    }
    if (interfaceName.size() >= IFNAMSIZ) {
        ALOGE("Invalid network interface name: %s", interfaceName.c_str());
        return false;
    }

    // Retrieve the configured interface.
    struct ifreq ifr = {
            .ifr_addr.sa_family = AF_INET,
    };
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    // IFNAMSIZ includes the null terminator. strncpy might not null-terminate if the source
    // string is as long as the destination. We must ensure null termination to prevent reads
    // past the end of the buffer by ioctl.
    strncpy(ifr.ifr_name, interfaceName.c_str(), IFNAMSIZ);
    ifr.ifr_name[IFNAMSIZ - 1] = '\0';
    int result = ioctl(fd, SIOCGIFADDR, &ifr);
    close(fd);

    if (result == 0) {
        *outAddress = ((struct sockaddr_in*)&ifr.ifr_addr)->sin_addr;
        return true;
    }
    ALOGE("Failed to get IP address for: %s", interfaceName.c_str());
    return false;
}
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

void startAllSdvGatewayServices(
        std::function<void(aidl::google::sdv::privileged::gatewaynetworking::CarPowerState)>
                powerStateChangedCallback,
        const std::string& configText, std::function<void(in_addr)> dtAgentStartFunc,
        const std::string& networkReadyPropName) {
    if (powerStateChangedCallback == nullptr) {
        ALOGE("SdvGateway cannot start if powerStateChangedCallback == null");
        exit(EXIT_FAILURE);
    }
    if (dtAgentStartFunc == nullptr) {
        ALOGE("SdvGateway cannot start if dtAgentStartFunc == null");
        exit(EXIT_FAILURE);
    }

    // Create the context object for the SDV Gateway
    auto gatewayContext = createSdvGatewayContext(configText);
    ALOGI("SdvGateway PrivilegedGatewayNetworking service starting...");
    startPrivilegedGatewayNetworkingService(gatewayContext);
    ALOGI("Waiting for %s=true", networkReadyPropName.c_str());
    bool waitResult = gatewayContext->waitForNetworkReadyProp(networkReadyPropName);
    ALOGI("Wait for %s=true finished with status: %d", networkReadyPropName.c_str(), waitResult);

    // Start the Data Tunnel Agent
    ALOGI("Data Tunnel agent service starting...");
    in_addr listenAddress = {INADDR_ANY};
    if (gatewayContext->getSdvGatewayConfig().shouldPropagateRpcToDataTunnel()) {
        getRpcNetworkInterfaceAddress(&listenAddress);
    }
    dtAgentStartFunc(listenAddress);
    gIsDtAgentCreated = true;
    ALOGI("Data Tunnel agent service started");

    // The power state changed callback interacts with DT agent. It must be set after DT is created
    // to avoid a crash since the DT function for handling power state changes assumes that the DT
    // was started.
    gatewayContext->setOnCarPowerStateChangedCallback(powerStateChangedCallback);
    gatewayContext->waitForServices();

    // Start the identity verifier.
    auto identityVerifier =
            std::make_shared<IdentityVerifierImpl>(gatewayContext->getSdvGatewayConfig(), nullptr);
    identityVerifier->init();
    auto identityVerifierService = IdentityVerifier::startService(identityVerifier);
    if (!identityVerifierService.ok()) {
        ALOGE("IdentityVerifier service failed to start: %s",
              identityVerifierService.error().message().c_str());
        // TODO: b/453984640 - Implement consistent behaviour for terminating started services in
        // case of error. All started services should should be terminated before the exit.
        exit(identityVerifierService.error().code());
    }
    gatewayContext->setIdentityVerifier(identityVerifier);

    // Start the SdvGateway service
    ALOGI("SdvGateway service starting...");
    startSdvGatewayService(gatewayContext);
    ALOGI("SdvGateway service started");
}

void shutdownAllSdvGatewayServices(std::function<void()> dtAgentShutdownFunc) {
    if (dtAgentShutdownFunc == nullptr) {
        ALOGE("SdvGateway cannot shutdown if dtAgentShutdownFunc == null");
        exit(EXIT_FAILURE);
    }

    SdvGateway::terminateService();
    if (gIsDtAgentCreated) {
        ALOGI("Data Tunnel agent service shutting down");
        dtAgentShutdownFunc();
        gIsDtAgentCreated = false;
    }
    PrivilegedGatewayNetworking::terminateService();
    IdentityVerifier::terminateService();
}

}  // namespace google::sdv::gateway
