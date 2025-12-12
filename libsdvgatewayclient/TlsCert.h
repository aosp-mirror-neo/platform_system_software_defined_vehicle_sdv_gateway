// Copyright 2024 Google LLC

#pragma once

#include "libsdvgatewayclient.h"

#include <string>

namespace android::sdv::gateway::client {

struct PrivKeyAndTlsCertRequest {
    std::string privateKeyPem;
    std::string certRequestPem;
};

ASDVGateway_StatusCode_t generatePrivKeyAndTlsCertRequest(
        const std::string& subjectAlternativeName,
        PrivKeyAndTlsCertRequest* outPrivKeyAndTlsCertRequest, ASDVGateway_Status_t* outStatus);

}  // namespace android::sdv::gateway::client
