// Copyright 2025 Google LLC

#include "SdvGatewayConfig.h"

#include "SdvGatewayResult.h"

#include <json/json.h>
#include <log/log.h>

#include <optional>

using aidl::google::sdv::gateway::SdvGatewayStatusCode;

namespace android::sdv::gateway {

namespace {
SdvGatewayResult parseAllowedNativePackagenameValue(const Json::Value& jsonValue,
                                                    std::vector<std::string>* outVector) {
    if (!jsonValue.isArray()) {
        return SdvGatewayResult::
                failure(SdvGatewayStatusCode::INVALID_ARGUMENT,
                        "allowed_native_packagename should be a map of int to array of string");
    }
    for (const Json::Value& packagename : jsonValue) {
        if (!packagename.isString()) {
            return SdvGatewayResult::
                    failure(SdvGatewayStatusCode::INVALID_ARGUMENT,
                            "allowed_native_packagename should be a map of int to array of string");
        }
        if (packagename.asString().empty()) {
            return SdvGatewayResult::failure(SdvGatewayStatusCode::INVALID_ARGUMENT,
                                             "allowed_native_packagename should contain valid "
                                             "package name or prefixes");
        }
        outVector->push_back(packagename.asString());
    }
    return SdvGatewayResult::ok();
}

SdvGatewayResult parseAllowedNativePackagenameList(
        const Json::Value& jsonValue, std::map<int, std::vector<std::string>>* outPackagenameMap) {
    if (!jsonValue.isObject()) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INVALID_ARGUMENT,
                                         "allowed_native_packagename should be an object");
    }

    for (const std::string& expectedUid : jsonValue.getMemberNames()) {
        std::vector<std::string> parsedList;
        if (expectedUid.empty()) {
            return SdvGatewayResult::
                    failure(SdvGatewayStatusCode::INVALID_ARGUMENT,
                            "allowed_native_packagename should be a map of int to array of string");
        }
        int uid = atoi(expectedUid.c_str());
        if (outPackagenameMap->find(uid) != outPackagenameMap->end()) {
            return SdvGatewayResult::
                    failure(SdvGatewayStatusCode::INVALID_ARGUMENT,
                            "allowed_native_packagename contains duplicated or invalid uid");
        }
        const auto result = parseAllowedNativePackagenameValue(jsonValue[expectedUid], &parsedList);
        if (!result.isOk()) {
            return result;
        }
        outPackagenameMap->emplace(std::make_pair(uid, std::move(parsedList)));
    }

    return SdvGatewayResult::ok();
}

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

    const Json::Value& allowedNativePackagenameList =
            parsedJson[kAllowedNativePackagenameListFieldName];
    std::map<int, std::vector<std::string>> packagenameMap;
    auto result = parseAllowedNativePackagenameList(allowedNativePackagenameList, &packagenameMap);
    if (!result.isOk()) {
        if (outResult != nullptr) {
            *outResult = result;
        }
        return std::nullopt;
    }

    bool propagateRpcToDataTunnel = parseBoolValue(parsedJson, kPropagateRpcToDataTunnelFieldName,
                                                   /* defaultValue= */ false);
    bool propagateRpcToServiceDiscovery =
            parseBoolValue(parsedJson, kPropagateRpcToServiceDiscoveryFieldName,
                           /* defaultValue= */ false);
    return SdvGatewayConfig(packagenameMap, propagateRpcToDataTunnel,
                            propagateRpcToServiceDiscovery);
}

}  // namespace android::sdv::gateway
