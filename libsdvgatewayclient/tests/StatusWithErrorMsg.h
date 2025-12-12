// Copyright 2025 Google LLC

#pragma once

#include "libsdvgatewayclient.h"

#include <array>

namespace android::sdv::gateway::client {
namespace test {

struct StatusWithErrorMsg : ASDVGateway_Status_t {
    StatusWithErrorMsg() {
        statusCode = ASDVGateway_StatusCode_OK;
        errorMessage = errorMessageBuffer.data();
        maxErrorMessageSize = errorMessageBuffer.size();
    }

    std::array<char, 2048> errorMessageBuffer;
};

}  // namespace test
}  // namespace android::sdv::gateway::client
