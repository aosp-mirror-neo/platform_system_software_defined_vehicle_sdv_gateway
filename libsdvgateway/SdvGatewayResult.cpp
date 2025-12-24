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

#include "SdvGatewayResult.h"

namespace android::sdv::gateway {

namespace {
using aidl::google::sdv::gateway::SdvGatewayStatusCode;
using ndk::ScopedAStatus;
}  // namespace

bool SdvGatewayResult::isOk() const {
    return statusCode == SdvGatewayStatusCode::OK;
}

ScopedAStatus SdvGatewayResult::toScopedAStatus() const {
    if (statusCode == SdvGatewayStatusCode::OK) {
        return ScopedAStatus::ok();
    }
    return ScopedAStatus::fromServiceSpecificErrorWithMessage(static_cast<int>(statusCode),
                                                              errorMessage.c_str());
}

SdvGatewayResult SdvGatewayResult::ok(std::optional<std::string> returnValue) {
    return SdvGatewayResult{.statusCode = SdvGatewayStatusCode::OK, .returnValue = returnValue};
}

SdvGatewayResult SdvGatewayResult::failure(SdvGatewayStatusCode statusCode,
                                           std::string_view errorMessage) {
    return SdvGatewayResult{.statusCode = statusCode, .errorMessage = std::string(errorMessage)};
}

SdvGatewayResult SdvGatewayResult::fromScopedAStatus(const ScopedAStatus& status) {
    if (status.isOk()) {
        return ok();
    } else {
        return failure(SdvGatewayStatusCode::INTERNAL, status.getDescription());
    }
}

}  // namespace android::sdv::gateway
