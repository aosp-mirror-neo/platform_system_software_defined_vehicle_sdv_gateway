// Copyright 2024 Google LLC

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
