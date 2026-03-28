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

#include "SdvGatewayConfig.h"

#include "SdvGatewayResult.h"

#include <json/json.h>
#include <log/log.h>

#include <optional>

using aidl::google::sdv::gateway::SdvGatewayStatusCode;

namespace android::sdv::gateway {

namespace {
bool parseBoolValue(const Json::Value& jsonValue, const char fieldName[], bool defaultValue) {
    const Json::Value jsonBoolValue = jsonValue[fieldName];
    if (!jsonBoolValue.isBool()) {
        ALOGW("%s is not set, default to %s", fieldName, defaultValue ? "true" : "false");
        return defaultValue;
    }
    return jsonBoolValue.asBool();
}
}  // namespace

std::optional<SdvGatewayConfig> SdvGatewayConfig::createFromJson(const std::string& json,
                                                                 SdvGatewayResult* outResult) {
    Json::Reader jsonReader;
    Json::Value parsedJson;

    jsonReader.parse(json, parsedJson);
    if (!parsedJson.isObject()) {
        if (outResult != nullptr) {
            *outResult = SdvGatewayResult::failure(SdvGatewayStatusCode::INVALID_ARGUMENT,
                                                   "config should be a valid JSON file");
        }
        return std::nullopt;
    }

    bool propagateRpcToDataTunnel = parseBoolValue(parsedJson, kPropagateRpcToDataTunnelFieldName,
                                                   /* defaultValue= */ false);
    bool propagateRpcToServiceDiscovery =
            parseBoolValue(parsedJson, kPropagateRpcToServiceDiscoveryFieldName,
                           /* defaultValue= */ false);
    return SdvGatewayConfig(propagateRpcToDataTunnel, propagateRpcToServiceDiscovery);
}

}  // namespace android::sdv::gateway
