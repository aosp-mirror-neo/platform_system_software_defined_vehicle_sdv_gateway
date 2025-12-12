// Copyright 2024 Google LLC

#include "StatusWithErrorMsg.h"
#include "TlsCert.h"

#include <gtest/gtest.h>

namespace android::sdv::gateway::client {
namespace test {

class TlsCertTest : public ::testing::Test {};

TEST_F(TlsCertTest, generatePrivKeyAndTlsCertRequestShouldSucceed) {
    StatusWithErrorMsg status;
    PrivKeyAndTlsCertRequest pkAndTlsCertRequest;
    const auto statusCode =
            generatePrivKeyAndTlsCertRequest("testSAN", &pkAndTlsCertRequest, &status);

    ASSERT_EQ(statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(status.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(status.errorMessage, "");
    ASSERT_FALSE(pkAndTlsCertRequest.privateKeyPem.empty());
    ASSERT_FALSE(pkAndTlsCertRequest.certRequestPem.empty());
}

}  // namespace test
}  // namespace android::sdv::gateway::client
