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

#include "unit_type.h"

#include <map>
#include <optional>
#include <string>

namespace android::sdv::vhal_proxy {

struct MessageMapping {
    enum class Action { Publish, Subscribe };

    /* Type of interaction with SDV service */
    Action action;

    /* UnitType of service unit */
    std::optional<UnitType> unit_type_opt;

    /* Field path for vhal property */
    std::string field_path;

    /* Maximum size of message in bytes of the proto message */
    int32_t message_size;

    /* The number of messages a publication queue can hold */
    int32_t message_count;

    static bool GetActionFromString(const std::string& actionString, Action& actionValue) {
        static std::map<std::string, Action> stringToValue{
                {"ACTION_PUBLISH", Action::Publish},
                {"ACTION_SUBSCRIBE", Action::Subscribe},
        };
        const auto value = stringToValue.find(actionString);
        if (value != std::end(stringToValue)) {
            actionValue = value->second;
            return true;
        }
        return false;
    }
};

}  // namespace android::sdv::vhal_proxy
