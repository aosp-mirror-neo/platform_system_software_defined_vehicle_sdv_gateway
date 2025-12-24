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

#include "MockSdvGatewaySessionListener.h"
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
using ::testing::_;
using ::testing::ByMove;
using ::testing::DoAll;
using ::testing::HasSubstr;
using ::testing::IsEmpty;
using ::testing::Return;
using ::testing::SetArgPointee;

using ::android::sdv::gateway::SdvGatewayConfig;

void handleCarPowerStateChange(CarPowerState /*newPowerState*/) {
    // No Op: Not under test here
}
}  // namespace

namespace android::sdv::gateway {
namespace test {

TEST_F(SdvGatewayServiceTestBase, ShutdownAllSdvGatewayServicesFailsWhenDtAgentShutdownFuncIsNull) {
    // Arrange: Given that no agents are running and a bad JSON configuration is provided.
    std::string badJsonConfigText = "{wrong-json: true}";

    // Act: When it is attempted to shutdown the gateway service.
    // Assert: The process must die.
    EXPECT_EXIT(google::sdv::gateway::shutdownAllSdvGatewayServices(/* dtAgentStartFunc */ nullptr),
                testing::ExitedWithCode(1), "");
}

TEST_F(SdvGatewayServiceTestBase, StartAllSdvGatewayServicesFailsWhenWrongJsonConfigIsProvided) {
    // Arrange: Given that no agents are running and a bad JSON configuration is provided.
    std::string badJsonConfigText = "{wrong-json: true}";

    // Act: When it is attempted to start the gateway service.
    // Assert: The process must die.
    EXPECT_EXIT(google::sdv::gateway::startAllSdvGatewayServices(
                        handleCarPowerStateChange, badJsonConfigText,
                        /* dtAgentStartFunc */ [](in_addr) {}, NETWORK_READY_PROP_TEST_NAME),
                testing::ExitedWithCode(1), "");
}

TEST_F(SdvGatewayServiceTestBase, StartAllSdvGatewayServicesFailsWhenDtAgentStartCbIsNull) {
    // Arrange: Given that the agents are started and a correct JSON configuration is provided.
    startAgentsExceptDt();
    auto configText = createValidJsonConfigurationString();

    // Act: When it is attempted to start the gateway service.
    // Assert: The process must die.
    EXPECT_EXIT(google::sdv::gateway::startAllSdvGatewayServices(handleCarPowerStateChange,
                                                                 configText,
                                                                 /* dtAgentStartFunc */ nullptr,
                                                                 NETWORK_READY_PROP_TEST_NAME),
                testing::ExitedWithCode(1), "");
}

TEST_F(SdvGatewayServiceTestBase, StartAllSdvGatewayServicesFailsWhenCarPowerStateCallbackIsNull) {
    // Arrange: Given that the agents are started and a correct JSON configuration is provided.
    startAgentsExceptDt();
    auto configText = createValidJsonConfigurationString();

    // Act: When it is attempted to start the gateway service.
    // Assert: The process must die.
    EXPECT_EXIT(google::sdv::gateway::startAllSdvGatewayServices(/*handleCarPowerStateChange*/
                                                                 nullptr, configText,
                                                                 [this](in_addr) {
                                                                     dtAgentStartFunc();
                                                                 },
                                                                 NETWORK_READY_PROP_TEST_NAME),
                testing::ExitedWithCode(1), "");
}

TEST_F(SdvGatewayServiceTestBase, StartAllSdvGatewayServicesFailsWhenStartedTwice) {
    // Arrange: Given that the agents are started and a correct JSON configuration is provided.
    startAgentsExceptDt();
    auto configText = createValidJsonConfigurationString();

    // Act: When we try start the sdv gateway service twice.
    google::sdv::gateway::startAllSdvGatewayServices(
            handleCarPowerStateChange, configText, [this](in_addr) { dtAgentStartFunc(); },
            NETWORK_READY_PROP_TEST_NAME);

    // Assert: The process must die.
    EXPECT_EXIT(google::sdv::gateway::startAllSdvGatewayServices(
                        handleCarPowerStateChange, configText,
                        [this](in_addr) { dtAgentStartFunc(); }, NETWORK_READY_PROP_TEST_NAME),
                testing::ExitedWithCode(1), "");
}

TEST_F(SdvGatewayServiceTestBase, SdvGatewayFailsWhenStartedTwice) {
    // Arrange: Given that the agents are started and a correct JSON configuration is provided.
    startAgentsExceptDt();
    auto configText = createValidJsonConfigurationString();

    // And SdvGateway::startService is called
    SdvGatewayResult result;
    std::optional<SdvGatewayConfig> gatewayConfig =
            SdvGatewayConfig::createFromJson(configText, &result);
    std::shared_ptr<android::sdv::gateway::SdvGatewayContextImpl> gatewayContext =
            std::make_shared<android::sdv::gateway::SdvGatewayContextImpl>(*gatewayConfig);
    auto startResult = google::sdv::gateway::SdvGateway::startService(gatewayContext);

    // Act: When we try to start the SdvGateway service again (i.e. call SdvGateway::startService)
    std::shared_ptr<android::sdv::gateway::SdvGatewayContextImpl> gatewayContext2 =
            std::make_shared<android::sdv::gateway::SdvGatewayContextImpl>(*gatewayConfig);
    startResult = google::sdv::gateway::SdvGateway::startService(gatewayContext2);

    // Assert: the call to startService should return an error
    ASSERT_FALSE(startResult.ok());
    EXPECT_THAT(std::string(startResult.error().message()),
                HasSubstr("Cannot start service more than once"));
}

TEST_F(SdvGatewayServiceTestBase, SdvGatewayStartServiceFailsWhenANullContextIsPassed) {
    // Arrange: Given that a null gateway context is created.
    std::shared_ptr<android::sdv::gateway::SdvGatewayContextImpl> gatewayContext = nullptr;

    // Act: When the SdvGateway service is called to start using the null context.
    auto startResult = google::sdv::gateway::SdvGateway::startService(gatewayContext);

    // Assert: The service fails to start.
    EXPECT_FALSE(startResult.ok());
    EXPECT_THAT(startResult.error().message(),
                HasSubstr("Failed to init ISdvGateway due to missing gateway context"));
}

TEST_F(SdvGatewayServiceTestBase,
       SdvGatewaySessionFailsToGetRpcNetworkHandleWhenNullContextIsGiven) {
    // Arrange: Given that the agents are started.
    startAgentsExceptDt();
    dtAgentStartFunc();

    // And that the gateway session is created with a null context (default arg value in constructor
    // is null).
    std::shared_ptr<android::sdv::gateway::SdvGatewaySessionImpl> gatewaySession =
            std::make_shared<android::sdv::gateway::SdvGatewaySessionImpl>();

    // Act: When getRpcNetworkHandle is called.
    int64_t networkHandle;
    auto status = gatewaySession->getRpcNetworkHandle(&networkHandle);

    // Assert: The call fails as the network interface is not available.
    EXPECT_FALSE(status.isOk());
    EXPECT_THAT(status.errorMessage, HasSubstr("RPC network interface not yet available"));
}

TEST_F(SdvGatewayServiceTestBase, SdvGatewaySessionFailsToSetListenerWhenNullContextIsGiven) {
    // Arrange: Given that the agents are started.
    startAgentsExceptDt();
    dtAgentStartFunc();

    // And that the gateway session is created with a null context (default arg value in constructor
    // is null).
    std::shared_ptr<android::sdv::gateway::SdvGatewaySessionImpl> gatewaySession =
            std::make_shared<android::sdv::gateway::SdvGatewaySessionImpl>();

    // Act: When setListener is called.
    std::shared_ptr<MockSdvGatewaySessionListener> listener =
            ndk::SharedRefBase::make<MockSdvGatewaySessionListener>();
    auto status = gatewaySession->setListener(listener);

    // Assert: The call fails as the network interface is not available.
    EXPECT_FALSE(status.isOk());
    EXPECT_THAT(status.errorMessage, HasSubstr("RPC network interface not yet available"));
}

}  // namespace test
}  // namespace android::sdv::gateway
