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

#include "libsdvgatewayclient.h"

#include <sdv/sdv_comms.hpp>
#include <sdv/status.hpp>

namespace android::sdv::gateway::client {

::sdv::SdvResult<sdv_comms::sd::UnitType> toSdkUnitType(const ::ASDVGateway_UnitType_t* unitType);

::sdv::SdvResult<sdv_comms::sd::UnitNameDiscoveryArgs> toSdkUnitNameDiscoveryArgs(
        const ::ASDVGateway_UnitNameDiscoveryArgs_t* unitName);

::sdv::SdvResult<sdv_comms::sd::UnitNameDiscoveryArgs> toSdkUnitNameDiscoveryArgs(
        const ::ASDVGateway_FindRpcServerByNameParams_t* params);

}  // namespace android::sdv::gateway::client
