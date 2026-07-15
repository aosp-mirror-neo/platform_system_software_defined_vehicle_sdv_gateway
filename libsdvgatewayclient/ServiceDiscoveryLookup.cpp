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

#include "Conversion.h"
#include "SdvGatewayClientSdkImpl.h"
#include "ServiceDiscoveryCommon.h"
#include "ServiceUnitDefinition.h"
#include "libsdvgatewayclient.h"

#include <cstring>
#include <string>
#include <variant>
#include <vector>

#include <sdv/sdv_comms.hpp>

using android::sdv::gateway::client::fillStatusIfFirstError;
using android::sdv::gateway::client::fillStatusWithOk;
using android::sdv::gateway::client::toSdkUnitNameDiscoveryArgs;
using android::sdv::gateway::client::toSdkUnitType;
using sdv_comms::sd::ServiceUnitListResult;

namespace {

template <typename F>
ASDVGateway_StatusCode_t fetchServiceUnits(const ASDVGateway_Client* client,
                                           ASDVGateway_FetchServiceUnitsCallback callback,
                                           void* userData, ASDVGateway_Status_t* outStatus,
                                           F&& listFn) {
    fillStatusWithOk(outStatus);

    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }
    if (!client->isInitialized()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      "Comms is not initialized", outStatus);
    }

    if (callback == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "callback is null",
                                      outStatus);
    }

    auto listResult = listFn();
    if (!listResult.has_value()) {
        return fillStatusIfFirstError(listResult.error(), outStatus);
    }

    for (const auto& unitDef : listResult.value()) {
        callback(static_cast<const ASDVGateway_ServiceUnitDefinition*>(&unitDef), userData);
    }

    return ASDVGateway_StatusCode_OK;
}

}  // namespace

extern "C" {

ASDVGateway_StatusCode_t ASDVGateway_Client_fetchServiceUnitsByType(
        const ASDVGateway_Client* client, const ASDVGateway_UnitType_t* unitType,
        ASDVGateway_FetchServiceUnitsCallback callback, void* userData,
        ASDVGateway_Status_t* outStatus) {
    return fetchServiceUnits(client, callback, userData, outStatus, [&]() -> ServiceUnitListResult {
        auto sdkUnitTypeResult = toSdkUnitType(unitType);
        if (!sdkUnitTypeResult.has_value()) {
            return android::base::unexpected(sdkUnitTypeResult.error());
        }
        return client->getSdvComms()->ListUnitsByType(sdkUnitTypeResult.value());
    });
}

ASDVGateway_StatusCode_t ASDVGateway_Client_fetchServiceUnitsByName(
        const ASDVGateway_Client* client, const ASDVGateway_UnitNameDiscoveryArgs_t* unitName,
        ASDVGateway_FetchServiceUnitsCallback callback, void* userData,
        ASDVGateway_Status_t* outStatus) {
    return fetchServiceUnits(client, callback, userData, outStatus, [&]() -> ServiceUnitListResult {
        auto sdkUnitNameResult = toSdkUnitNameDiscoveryArgs(unitName);
        if (!sdkUnitNameResult.has_value()) {
            return android::base::unexpected(sdkUnitNameResult.error());
        }
        return client->getSdvComms()->ListUnitsByName(sdkUnitNameResult.value());
    });
}

}  // extern "C"
