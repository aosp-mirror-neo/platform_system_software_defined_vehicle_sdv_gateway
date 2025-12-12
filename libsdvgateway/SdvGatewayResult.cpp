// Copyright 2024 Google LLC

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
