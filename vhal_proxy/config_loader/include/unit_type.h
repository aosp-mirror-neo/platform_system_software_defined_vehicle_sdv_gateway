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

#include <algorithm>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

class UnitType {
public:
    // Getter methods
    const std::string& sdv_package_name() const;

    [[deprecated("service_bundle_name is no longer used; returns empty string")]]
    const std::string& service_bundle_name() const;

    const std::string& unit_type_name() const;

    static std::optional<UnitType> FromString(const std::string& s);

    std::string ToString();

private:
    UnitType(const std::string& package_name, const std::string& unit_type_name);

    std::string package_name_;
    std::string unit_type_name_;
    static constexpr size_t UNIT_TYPE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL = 96;
};
