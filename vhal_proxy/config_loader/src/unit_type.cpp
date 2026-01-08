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

#include "unit_type.h"

#include <string>

UnitType::UnitType(const std::string& package_name, const std::string& unit_type_name) :
      package_name_(package_name), unit_type_name_(unit_type_name) {}

const std::string& UnitType::sdv_package_name() const {
    return package_name_;
}

const std::string& UnitType::service_bundle_name() const {
    static const std::string emptyString;
    return emptyString;
}
const std::string& UnitType::unit_type_name() const {
    return unit_type_name_;
}

std::optional<UnitType> UnitType::FromString(const std::string& s) {
    if (s.empty()) {
        return std::nullopt;
    }

    if (s.length() >= UNIT_TYPE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL) {
        return std::nullopt;
    }

    std::vector<size_t> dots_indices;
    std::vector<size_t> hash_indices;

    for (size_t i = 0; i < s.length(); ++i) {
        if (s[i] == '.') {
            dots_indices.push_back(i);
        } else if (s[i] == '#') {
            hash_indices.push_back(i);
        }
    }

    if (dots_indices.size() < 2) {
        return std::nullopt;
    }
    if (hash_indices.size() > 1) {
        return std::nullopt;
    }

    size_t dot_index = dots_indices.back();

    std::string package_name;
    std::string unit_type_name;

    if (!hash_indices.empty()) {
        // --- Case: Hash is present (Backwards-compatibility) ---
        // e.g., "a.B#C"

        size_t hash_index = hash_indices[0];

        if (dot_index > hash_index) {
            return std::nullopt;
        }

        if (dot_index == hash_index - 1) {
            return std::nullopt;
        }

        std::string prefix = s.substr(0, hash_index);  // "a.B"

        // "a.B" -> package_name = "a"
        package_name = prefix.substr(0, dot_index);
        unit_type_name = s.substr(hash_index + 1);  // "C"
    } else {
        // --- Case: No hash is present (Standard) ---
        // e.g., "a.b.C"

        package_name = s.substr(0, dot_index);     // "a.b"
        unit_type_name = s.substr(dot_index + 1);  // "C"
    }

    return UnitType(package_name, unit_type_name);
}

std::string UnitType::ToString() {
    return package_name_ + "." + unit_type_name_;
}