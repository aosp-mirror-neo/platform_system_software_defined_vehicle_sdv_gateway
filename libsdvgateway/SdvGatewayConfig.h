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

#include "SdvGatewayResult.h"

#include <map>
#include <string>
#include <vector>

namespace android::sdv::gateway {

/**
 * Configs for SdvGateway
 */
class SdvGatewayConfig {
public:
    // Creates the SDVGatewayConfig from the given JSON string.
    static std::optional<SdvGatewayConfig> createFromJson(const std::string& json,
                                                          SdvGatewayResult* parseResult);

    // Creates an empty config.
    SdvGatewayConfig() = default;

    bool shouldPropagateRpcToDataTunnel() const { return mPropagateRpcToDataTunnel; }

    bool shouldPropagateRpcToServiceDiscovery() const { return mPropagateRpcToServiceDiscovery; }

private:
    SdvGatewayConfig(bool propagateRpcToDataTunnel, bool propagateRpcToServiceDiscovery) :
          mPropagateRpcToDataTunnel(propagateRpcToDataTunnel),
          mPropagateRpcToServiceDiscovery(propagateRpcToServiceDiscovery) {}

    constexpr static char kPropagateRpcToDataTunnelFieldName[] =
            "propagate_rpc_network_changes_to_data_tunnel";
    constexpr static char kPropagateRpcToServiceDiscoveryFieldName[] =
            "propagate_rpc_network_changes_to_service_discovery";

    bool mPropagateRpcToDataTunnel;
    bool mPropagateRpcToServiceDiscovery;
};

}  // namespace android::sdv::gateway
