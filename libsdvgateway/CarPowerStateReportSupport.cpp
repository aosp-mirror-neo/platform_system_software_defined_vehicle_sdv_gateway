// Copyright 2025 Google LLC

#include "CarPowerStateReportSupport.h"

using ::aidl::google::sdv::privileged::gatewaynetworking::CarPowerState;
using ::aidl::google::sdv::vpm::PowerStateReport;

namespace android::sdv::gateway {

PowerStateReport toVpmPowerStateReport(CarPowerState powerState) {
    switch (powerState) {
        case CarPowerState::INVALID:
            return PowerStateReport::REPORT_UNSPECIFIED;
        case CarPowerState::WAIT_FOR_VHAL:
            return PowerStateReport::REPORT_UNSPECIFIED;
        case CarPowerState::SUSPEND_ENTER:
            return PowerStateReport::SUSPEND_TO_RAM_ENTER;
        case CarPowerState::SUSPEND_EXIT:
            return PowerStateReport::SUSPEND_TO_RAM_EXIT;
        case CarPowerState::SHUTDOWN_ENTER:
            return PowerStateReport::POWER_OFF_ENTER;
        case CarPowerState::ON:
            return PowerStateReport::ON;
        case CarPowerState::SHUTDOWN_PREPARE:
            return PowerStateReport::POWER_OFF_ENTER;
        case CarPowerState::SHUTDOWN_CANCELLED:
            return PowerStateReport::SHUTDOWN_CANCELLED;
        case CarPowerState::HIBERNATION_ENTER:
            return PowerStateReport::SUSPEND_TO_DISK_ENTER;
        case CarPowerState::HIBERNATION_EXIT:
            return PowerStateReport::SUSPEND_TO_DISK_EXIT;
        case CarPowerState::PRE_SHUTDOWN_PREPARE:
            return PowerStateReport::POWER_OFF_ENTER;
        case CarPowerState::POST_SUSPEND_ENTER:
            return PowerStateReport::SUSPEND_TO_RAM_POST_FINISH;
        case CarPowerState::POST_SHUTDOWN_ENTER:
            return PowerStateReport::POWER_OFF_POST_FINISH;
        case CarPowerState::POST_HIBERNATION_ENTER:
            return PowerStateReport::SUSPEND_TO_DISK_POST_FINISH;
    }
    // No default to get compile errors when CarPowerState changes (unlikely).
}
}  // namespace android::sdv::gateway
