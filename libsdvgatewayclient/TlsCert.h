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

#include "libsdvgatewayclient.h"

#include <array>
#include <cstdint>
#include <string>

namespace android::sdv::gateway::client {

struct PrivKeyAndTlsCertRequest {
    std::string privateKeyPem;
    std::string certRequestPem;
};

ASDVGateway_StatusCode_t generatePrivKeyAndTlsCertRequest(
        const std::string& subjectAlternativeName,
        PrivKeyAndTlsCertRequest* outPrivKeyAndTlsCertRequest, ASDVGateway_Status_t* outStatus);

std::array<uint8_t, 32> sha256(const uint8_t* inputBytes, size_t inputBytesCount);

std::string base32DnsSec(const std::array<uint8_t, 32>& input);

}  // namespace android::sdv::gateway::client
