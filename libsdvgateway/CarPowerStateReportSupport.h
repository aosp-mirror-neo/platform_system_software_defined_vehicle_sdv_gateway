// Copyright 2025 Google LLC

#pragma once

#include <aidl/google/sdv/privileged/gatewaynetworking/CarPowerState.h>
#include <aidl/google/sdv/vpm/PowerStateReport.h>

namespace android::sdv::gateway {
::aidl::google::sdv::vpm::PowerStateReport toVpmPowerStateReport(
        aidl::google::sdv::privileged::gatewaynetworking::CarPowerState powerState);
}  // namespace android::sdv::gateway
