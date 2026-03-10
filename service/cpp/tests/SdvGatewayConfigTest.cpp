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

#include "SdvGatewayConfig.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace android::sdv::gateway {
namespace test {

using aidl::google::sdv::gateway::SdvGatewayStatusCode;

class SdvGatewayConfigTest : public ::testing::Test {};

TEST_F(SdvGatewayConfigTest, ValidConfigFileShouldPass) {
    SdvGatewayResult result;
    auto config = SdvGatewayConfig::createFromJson(R"(
            {
                "propagate_rpc_network_changes_to_data_tunnel": false,
                "propagate_rpc_network_changes_to_service_discovery": false
            }
        )",
                                                   &result);

    EXPECT_EQ(result.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_TRUE(config.has_value());
}

struct SdvGatewayConfigNegativeTestCase {
    std::string testName;
    std::string jsonContent;
    std::string expectedErrorMessage;
};

class SdvGatewayConfigNegativeTest :
      public ::testing::TestWithParam<SdvGatewayConfigNegativeTestCase> {};

TEST_P(SdvGatewayConfigNegativeTest, InitShouldFail) {
    const SdvGatewayConfigNegativeTestCase& testCase = GetParam();

    SdvGatewayResult result;
    auto config = SdvGatewayConfig::createFromJson(testCase.jsonContent, &result);

    EXPECT_FALSE(config.has_value());
    EXPECT_EQ(result.statusCode, SdvGatewayStatusCode::INVALID_ARGUMENT);
    EXPECT_EQ(result.errorMessage, testCase.expectedErrorMessage);
}

INSTANTIATE_TEST_SUITE_P(
        SdvGatewayConfigNegativeTestInstantiation,  // This name is only used for
                                                    // instantiation
        SdvGatewayConfigNegativeTest,               // This is the name of your parameterized test
        testing::ValuesIn<SdvGatewayConfigNegativeTestCase>({
                {.testName = "InvalidJson",
                 .jsonContent = R"(!)",
                 .expectedErrorMessage = "config should be a valid JSON file"},
        }),
        [](const testing::TestParamInfo<SdvGatewayConfigNegativeTest::ParamType>& info) {
            return info.param.testName;
        });

}  // namespace test
}  // namespace android::sdv::gateway
