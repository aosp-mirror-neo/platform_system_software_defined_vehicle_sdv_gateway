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
