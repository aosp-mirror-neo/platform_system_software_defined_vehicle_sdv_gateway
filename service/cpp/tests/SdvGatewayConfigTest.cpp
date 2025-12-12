// Copyright 2025 Google LLC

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
                "allowed_native_packagename": {
                    "-1": [
                        "a.b",
                        "c.d.*",
                        "com.android.sdv.gateway.test"
                    ],
                    "123": ["x.y.z"]
                },
                "propagate_rpc_network_changes_to_data_tunnel": false,
                "propagate_rpc_network_changes_to_service_discovery": false
            }
        )",
                                                   &result);

    std::map<int, std::vector<std::string>> expectConfig;
    expectConfig[-1] = {"a.b", "c.d.*", "com.android.sdv.gateway.test"};
    expectConfig[123] = {"x.y.z"};
    EXPECT_EQ(result.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_TRUE(config.has_value());
    EXPECT_EQ(config->allowedNativePackagename(), expectConfig);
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
                {.testName = "InvalidAllowedNativePackagename",
                 .jsonContent = R"({"allowed_native_packagename": 42})",
                 .expectedErrorMessage = "allowed_native_packagename should be an object"},
                {.testName = "InvalidAllowedNativePackagenameKey",
                 .jsonContent = R"({"allowed_native_packagename": {"": []}})",
                 .expectedErrorMessage =
                         "allowed_native_packagename should be a map of int to array of string"},
                {.testName = "DuplicatedOrInvalidAllowedNativePackagenameKey",
                 .jsonContent = R"({"allowed_native_packagename": {"x": [], "y": []}})",
                 .expectedErrorMessage =
                         "allowed_native_packagename contains duplicated or invalid uid"},
                {.testName = "AllowedNativePackagenameValueIsNotArray",
                 .jsonContent = R"({"allowed_native_packagename": {"1": 42}})",
                 .expectedErrorMessage =
                         "allowed_native_packagename should be a map of int to array of string"},
                {.testName = "AllowedNativePackagenameValueArrayElementInvalidType",
                 .jsonContent = R"({"allowed_native_packagename": {"1": [42]}})",
                 .expectedErrorMessage =
                         "allowed_native_packagename should be a map of int to array of string"},
                {.testName = "AllowedNativePackagenameValueArrayElementEmpty",
                 .jsonContent = R"({"allowed_native_packagename": {"1": [""]}})",
                 .expectedErrorMessage = "allowed_native_packagename should contain valid package "
                                         "name or prefixes"},
        }),
        [](const testing::TestParamInfo<SdvGatewayConfigNegativeTest::ParamType>& info) {
            return info.param.testName;
        });

}  // namespace test
}  // namespace android::sdv::gateway
