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

#include "ServiceDiscoveryCommon.h"

#include "Conversion.h"

#include <string>

using android::base::unexpected;

namespace android::sdv::gateway::client {

::sdv::SdvResult<sdv_comms::sd::UnitType> toSdkUnitType(const ::ASDVGateway_UnitType_t* unitType) {
    if (unitType == nullptr) {
        return unexpected(
                ::sdv::SdvStatus(::sdv::SdvStatusCode::kInvalidArgument, "unitType is null"));
    }

    std::string sdvPackageName;
    if (!charBufferToString(unitType->sdvPackageName, sdvPackageName)) {
        return unexpected(::sdv::SdvStatus(::sdv::SdvStatusCode::kInvalidArgument,
                                           "sdvPackageName too long or not null terminated"));
    }

    std::string serviceBundleName;
    if (!charBufferToString(unitType->serviceBundleName, serviceBundleName)) {
        return unexpected(::sdv::SdvStatus(::sdv::SdvStatusCode::kInvalidArgument,
                                           "serviceBundleName too long or not null terminated"));
    }

    std::string unitTypeName;
    if (!charBufferToString(unitType->unitTypeName, unitTypeName)) {
        return unexpected(::sdv::SdvStatus(::sdv::SdvStatusCode::kInvalidArgument,
                                           "unitTypeName too long or not null terminated"));
    }

    auto unitTypeResult =
            sdv_comms::sd::UnitType::Create(sdvPackageName, serviceBundleName, unitTypeName);
    if (!unitTypeResult.has_value()) {
        return unexpected(unitTypeResult.error());
    }

    return unitTypeResult.value();
}

::sdv::SdvResult<sdv_comms::sd::UnitNameDiscoveryArgs> toSdkUnitNameDiscoveryArgs(
        const ::ASDVGateway_UnitNameDiscoveryArgs_t* unitName) {
    if (unitName == nullptr) {
        return unexpected(
                ::sdv::SdvStatus(::sdv::SdvStatusCode::kInvalidArgument, "unitName is null"));
    }

    std::string sdvPackageName;
    if (!charBufferToString(unitName->packageName, sdvPackageName)) {
        return unexpected(::sdv::SdvStatus(::sdv::SdvStatusCode::kInvalidArgument,
                                           "packageName too long or not null terminated"));
    }

    std::string serviceBundleName;
    if (!charBufferToString(unitName->serviceBundleName, serviceBundleName)) {
        return unexpected(::sdv::SdvStatus(::sdv::SdvStatusCode::kInvalidArgument,
                                           "serviceBundleName too long or not null terminated"));
    }

    std::string serviceUnitName;
    if (!charBufferToString(unitName->serviceUnitName, serviceUnitName)) {
        return unexpected(::sdv::SdvStatus(::sdv::SdvStatusCode::kInvalidArgument,
                                           "serviceUnitName too long or not null terminated"));
    }

    std::string sdvVmName;
    if (!charBufferToString(unitName->sdvVmName, sdvVmName)) {
        return unexpected(::sdv::SdvStatus(::sdv::SdvStatusCode::kInvalidArgument,
                                           "sdvVmName too long or not null terminated"));
    }

    auto undaResult =
            sdv_comms::sd::UnitNameDiscoveryArgs::Create(sdvPackageName, serviceBundleName,
                                                         serviceUnitName, sdvVmName);
    if (!undaResult.has_value()) {
        return unexpected(undaResult.error());
    }

    return undaResult.value();
}

}  // namespace android::sdv::gateway::client
