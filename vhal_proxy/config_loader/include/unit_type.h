// Copyright 2025 Google LLC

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
