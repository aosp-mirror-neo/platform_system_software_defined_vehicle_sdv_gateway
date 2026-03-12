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

#include "PrivilegedGatewayNetworking.h"
#include "SdvGateway.h"
#include "SdvGatewayConfig.h"
#include "SdvGatewayResult.h"
#include "SdvGatewayService.h"
#include "SdvGatewayServiceTestBase.h"
#include "SdvGatewaySessionImpl.h"

#include <aidl/google/sdv/privileged/gatewaynetworking/CarPowerState.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <CarPowerStateReportSupport.h>

namespace {
using namespace ::android::sdv::gateway::test;
using ::aidl::google::sdv::privileged::gatewaynetworking::CarPowerState;
using ::android::sdv::gateway::SdvGatewayConfig;
using ::google::sdv::gateway::PrivilegedGatewayNetworking;
using ::testing::_;
using ::testing::ByMove;
using ::testing::DoAll;
using ::testing::HasSubstr;
using ::testing::IsEmpty;
using ::testing::Return;
using ::testing::SetArgPointee;
}  // namespace

namespace android::sdv::gateway {
namespace test {

TEST_F(SdvGatewayServiceTestBase, PrivilegedGatewayNetworkingFailsToStartWhenANullContextIsPassed) {
    // Arrange: Given that a null gateway context is created.
    std::shared_ptr<android::sdv::gateway::SdvGatewayContextImpl> gatewayContext = nullptr;

    // Act: When the PrivilegedGatewayNetworking service is called to start using the null context.
    auto startResult = PrivilegedGatewayNetworking::startService(gatewayContext);

    // Assert: The service fails to start.
    EXPECT_FALSE(startResult.ok());
    EXPECT_THAT(startResult.error().message(),
                HasSubstr("Failed to init PrivilegedGatewayNetworking due to missing "
                          "gateway context"));
}

TEST_F(SdvGatewayServiceTestBase,
       PrivilegedGatewayNetworkingGetRpcNetworkInterfaceNameNotSupported) {
    // Arrange: Given that the agents are started, and a correct JSON configuration is provided.
    startAgentsExceptDt();
    auto configText = createValidJsonConfigurationString();

    SdvGatewayResult result;
    std::optional<SdvGatewayConfig> gatewayConfig =
            SdvGatewayConfig::createFromJson(configText, &result);
    std::shared_ptr<android::sdv::gateway::SdvGatewayContextImpl> gatewayContext =
            std::make_shared<android::sdv::gateway::SdvGatewayContextImpl>(*gatewayConfig);

    // And that the privileged gateway networking service is started.
    auto startResult = PrivilegedGatewayNetworking::startService(gatewayContext);
    ASSERT_TRUE(startResult.ok());
    std::shared_ptr<google::sdv::gateway::PrivilegedGatewayNetworking> privilegedGatewayNetworking =
            startResult.value();

    // Act: When getRpcNetworkInterfaceName is called
    std::string interfaceName;
    auto status = privilegedGatewayNetworking->getRpcNetworkInterfaceName(&interfaceName);

    // Assert: The call failed. The operation is not supported.
    EXPECT_FALSE(status.isOk());
    EXPECT_THAT(status.getDescription(), HasSubstr("Not supported"));
}

TEST_F(SdvGatewayServiceTestBase, PrivilegedGatewayNetworkingSetRpcNetworkHandleNotSupported) {
    // Arrange: Given that the agents are started, and a correct JSON configuration is provided.
    startAgentsExceptDt();
    auto configText = createValidJsonConfigurationString();

    SdvGatewayResult result;
    std::optional<SdvGatewayConfig> gatewayConfig =
            SdvGatewayConfig::createFromJson(configText, &result);
    std::shared_ptr<android::sdv::gateway::SdvGatewayContextImpl> gatewayContext =
            std::make_shared<android::sdv::gateway::SdvGatewayContextImpl>(*gatewayConfig);

    // And that the privileged gateway networking service is started.
    auto startResult = PrivilegedGatewayNetworking::startService(gatewayContext);
    ASSERT_TRUE(startResult.ok());
    std::shared_ptr<google::sdv::gateway::PrivilegedGatewayNetworking> privilegedGatewayNetworking =
            startResult.value();

    // Act: When setRpcNetworkHandle is called.
    int64_t networkHandle = 0xdeadbeef;
    auto status = privilegedGatewayNetworking->setRpcNetworkHandle(networkHandle);

    // Assert: The call failed. The operation is not supported.
    EXPECT_FALSE(status.isOk());
    EXPECT_THAT(status.getDescription(), HasSubstr("Not supported"));
}

TEST_F(SdvGatewayServiceTestBase, PrivilegedGatewayNetworkingSucceedsToCallOnCarPowerStateChanged) {
    // Arrange: Given that the agents are started, a correct JSON configuration is provided.
    startAgentsExceptDt();
    auto configText = createValidJsonConfigurationString();

    SdvGatewayResult result;
    std::optional<SdvGatewayConfig> gatewayConfig =
            SdvGatewayConfig::createFromJson(configText, &result);
    std::shared_ptr<android::sdv::gateway::SdvGatewayContextImpl> gatewayContext =
            std::make_shared<android::sdv::gateway::SdvGatewayContextImpl>(*gatewayConfig);

    // And that the privileged gateway networking service is started.
    auto startResult = PrivilegedGatewayNetworking::startService(gatewayContext);

    std::shared_ptr<google::sdv::gateway::PrivilegedGatewayNetworking> privilegedGatewayNetworking =
            startResult.value();

    // Act: When onCarPowerStateChanged is called.
    CarPowerState newCarPowerState = CarPowerState::ON;
    auto status = privilegedGatewayNetworking->onCarPowerStateChanged(newCarPowerState);

    // Assert: The call is successful.
    EXPECT_TRUE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), IsEmpty());
}

}  // namespace test
}  // namespace android::sdv::gateway
