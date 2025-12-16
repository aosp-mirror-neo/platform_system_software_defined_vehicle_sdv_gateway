// Copyright 2024 Google LLC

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
