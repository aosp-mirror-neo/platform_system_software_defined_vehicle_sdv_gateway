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

#include <string>

namespace android::sdv::vhal_proxy {

struct SdvServiceUnit {
    /* VHAL mapping */
    /*
     * This is used to map service unit to vhal property using area id.
     */
    int32_t area_id;

    /*
     * sdv package in which the service unit is implemented
     * NOTE: Not specified in case of PUBLISH action
     */
    std::string package_name;

    /*
     * Sdv service bundle in which the service unit is implemented
     * NOTE: Not specified in case of PUBLISH action
     */
    std::string service_bundle_name;

    /* Name of SDV service unit
     * In case of PUBLISH action the unit_name is used as part of UnitRegistrationArgs
     * In case of SUBSCRIBE action the unit_name is used as part of UnitNameDiscoveryArgs
     */
    std::string unit_name;
};

}  // namespace android::sdv::vhal_proxy
