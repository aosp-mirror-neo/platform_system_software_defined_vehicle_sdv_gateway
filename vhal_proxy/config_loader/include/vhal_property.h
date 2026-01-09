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

#include "message_mapping.h"
#include "sdv_service_unit.h"

#include <memory>
#include <ostream>
#include <string>
#include <unordered_map>

#include <google/protobuf/descriptor.pb.h>

namespace android::sdv::vhal_proxy {

// Represents the SDV service binding for one property.
struct VhalProperty {
    /* File descriptor pool for the protobuf representation of the vhal properties */
    std::shared_ptr<google::protobuf::DescriptorPool> descriptor_pool;

    /* VHAL property ID in the VSIDL catalog */
    int32_t property_id;

    /* VHAL property to Unit Type Mapping*/
    MessageMapping message_mapping;

    /* Hashmap to store service units keyed by area id received from the vsidl catalog*/
    std::unordered_map<int32_t, SdvServiceUnit> service_units_by_area_id;
};

}  // namespace android::sdv::vhal_proxy
