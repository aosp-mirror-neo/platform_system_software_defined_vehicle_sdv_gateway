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
 *
 * Example JSON file for schema (with comments)
 * {
 *   // Allowlist for package names can be used by native applications.
 *   "allowed_native_packagename": {
 *      // An integer for the UID of the calling binary, -1 means all UIDs
 *      "-1": [
 *          // A single package name, matches exactly android.sdv.samples.gateway
 *          "android.sdv.samples.gateway",
 *          // A package name prefix, matches com.android.sdv.a, com.android.sdv.somename, but not
 *          // com.android.sdv.a.b
 *          "com.android.sdv.*"
 *      ]
 *   }
 * }
 *
 */
class SdvGatewayConfig {
public:
    // Creates the SDVGatewayConfig from the given JSON string.
    static std::optional<SdvGatewayConfig> createFromJson(const std::string& json,
                                                          SdvGatewayResult* parseResult);

    // Creates an empty config.
    SdvGatewayConfig() = default;

    const std::map<int, std::vector<std::string>>& allowedNativePackagename() const {
        return mAllowedNativePackagenameMap;
    }

    bool shouldPropagateRpcToDataTunnel() const { return mPropagateRpcToDataTunnel; }

    bool shouldPropagateRpcToServiceDiscovery() const { return mPropagateRpcToServiceDiscovery; }

private:
    SdvGatewayConfig(std::map<int, std::vector<std::string>> allowedNativePackagenameMap,
                     bool propagateRpcToDataTunnel, bool propagateRpcToServiceDiscovery) :
          mAllowedNativePackagenameMap(std::move(allowedNativePackagenameMap)),
          mPropagateRpcToDataTunnel(propagateRpcToDataTunnel),
          mPropagateRpcToServiceDiscovery(propagateRpcToServiceDiscovery) {}

    constexpr static char kAllowedNativePackagenameListFieldName[] = "allowed_native_packagename";
    constexpr static char kPropagateRpcToDataTunnelFieldName[] =
            "propagate_rpc_network_changes_to_data_tunnel";
    constexpr static char kPropagateRpcToServiceDiscoveryFieldName[] =
            "propagate_rpc_network_changes_to_service_discovery";

    std::map<int, std::vector<std::string>> mAllowedNativePackagenameMap;
    bool mPropagateRpcToDataTunnel;
    bool mPropagateRpcToServiceDiscovery;
};

}  // namespace android::sdv::gateway
