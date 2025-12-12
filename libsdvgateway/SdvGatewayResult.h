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

#include <aidl/google/sdv/gateway/SdvGatewayStatusCode.h>
#include <android/binder_auto_utils.h>

#include <optional>
#include <string>
#include <string_view>

namespace android::sdv::gateway {

// Structure holding the internal status and result of a SDV Gateway operation.
// In case of error the |errorMessage| is set to an non-empty value and |returnValue| is not set.
struct SdvGatewayResult {
    aidl::google::sdv::gateway::SdvGatewayStatusCode statusCode;
    std::string errorMessage;
    std::optional<std::string> returnValue;

    bool isOk() const;
    ndk::ScopedAStatus toScopedAStatus() const;
    static SdvGatewayResult ok(std::optional<std::string> returnValue = std::nullopt);
    static SdvGatewayResult failure(aidl::google::sdv::gateway::SdvGatewayStatusCode statusCode,
                                    std::string_view errorMessage);
    static SdvGatewayResult fromScopedAStatus(const ndk::ScopedAStatus& status);
};

}  // namespace android::sdv::gateway
