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

#include "MockAuthzService.h"
#include "MockCertificateAuthority.h"
#include "MockDataTunnelAgentService.h"
#include "MockSdvGatewaySession.h"
#include "MockServiceDiscoveryAgent.h"
#include "MockServiceRegistrationAgent.h"
#include "SdvGatewayClientImpl.h"
#include "SdvGatewayClientUnitTestCommon.h"

#include <aidl/google/sdv/gateway/InitCommsParams.h>
#include <aidl/google/sdv/gateway/PublicKey.h>
#include <aidl/google/sdv/gateway/service_discovery/PublisherUnitMetadata.h>
#include <aidl/google/sdv/gateway/service_discovery/UnitType.h>
#include <android/binder_auto_utils.h>
#include <android/binder_manager.h>
#include <fmq/AidlMessageQueue.h>
#include <gtest/gtest.h>

#include <libsdv_dt_core.h>

#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <vector>

namespace android::sdv::gateway::client {
namespace test {

namespace {
using ::ndk::ScopedAStatus;
using ::testing::Eq;
using ::testing::HasSubstr;
using ::testing::Return;
}  // namespace

class SdvGatewayClientNotInitCommTest : public SdvGatewayInitClientAndCommsTestBase {
protected:
    // Placeholder callback that does nothing.
    static void noOpClientNotificationCallback(
            ASDVGateway_ClientNotificationType_t /*notificationType*/, void* /*userData*/) {}
    static void noOpSubscriptionNotificationCallback(
            const ASDVGateway_SubscriptionNotificationData_t* /*notification*/,
            void* /*userData*/) {}
    static void noOpServiceUnitChangeListenerCallback(
            ASDVGateway_ServiceUnitChangeEventType /*eventType*/,
            const ASDVGateway_ServiceUnitDefinition* /*serviceUnitDefinition*/,
            void* /*userData*/) {}
    static void noOpFetchServiceUnitsCallback(
            const ASDVGateway_ServiceUnitDefinition* /*serviceUnitDefinition*/,
            void* /*userData*/) {}

    void SetUp() override {
        SdvGatewayInitClientAndCommsTestBase::SetUp();

        const auto returnStatusCode = ASDVGateway_Client_new(&mClient, &mStatus);

        ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
        ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
        ASSERT_STREQ(mStatus.errorMessage, "");
    }

    void TearDown() override { SdvGatewayInitClientAndCommsTestBase::TearDown(); }

    ASDVGateway_Client* mNullClient{nullptr};
};

TEST_F(SdvGatewayClientNotInitCommTest, GetOwnServiceFqinReturnsError) {
    ASDVGateway_ServiceFqin fqin;
    const auto returnStatusCode = ASDVGateway_Client_getOwnServiceFqin(mClient, &fqin, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_STREQ(mStatus.errorMessage, "No ServiceIdentity present. Client comms not initialized?");
}

TEST_F(SdvGatewayClientNotInitCommTest, GetOwnServiceFqinAsStringReturnsError) {
    std::string fqinBuffer(ASDVGATEWAY_SERVICE_FQIN_NAME_MAX_SIZE_BYTES_INCLUDING_NUL, '\0');
    const auto returnStatusCode =
            ASDVGateway_Client_getOwnServiceFqinAsString(mClient, fqinBuffer.size(),
                                                         fqinBuffer.data(), &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_STREQ(mStatus.errorMessage, "No ServiceIdentity present. Client comms not initialized?");
}

TEST_F(SdvGatewayClientNotInitCommTest, FindRpcServerByNameReturnsError) {
    ASDVGateway_FindRpcServerByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    ASDVGateway_SocketAddress_t socketAddress;
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    const auto returnStatusCode =
            ASDVGateway_Client_findRpcServerByName(mClient, &params, &socketAddress,
                                                   &rpcCredentials, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_STREQ(mStatus.errorMessage, "initComms has not been successfully called");
}

TEST_F(SdvGatewayClientNotInitCommTest, VerifyRpcClientAuthorizationReturnsError) {
    const std::string clientFqinHeader =
            "instance1:com.sdv.oem.user_preferences.UserPreferencesServiceBundle/default";
    const std::string serviceUnitName = "com-android-sdv-user-preferences-view-change-notifier";

    const auto returnStatusCode =
            ASDVGateway_Client_verifyRpcClientAuthorization(mClient,
                                                            /*clientSubjectAlternativeName*/
                                                            nullptr,
                                                            /*clientSubjectAlternativeNameSize*/ 0,
                                                            clientFqinHeader.data(),
                                                            clientFqinHeader.size(),
                                                            serviceUnitName.data(),
                                                            serviceUnitName.size(), &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_STREQ(mStatus.errorMessage, "initComms has not been successfully called");
}

TEST_F(SdvGatewayClientNotInitCommTest, SettingNotificationCallbackReturnsError) {
    const auto returnStatusCode = ASDVGateway_Client_setNotificationCallbackForPublicationId(
            mClient, kPublicationId,
            SdvGatewayClientNotInitCommTest::noOpSubscriptionNotificationCallback,
            /*notificationCallbackUserData*/
            nullptr, &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_STREQ(mStatus.errorMessage, "Client comms not initialized");
}

TEST_F(SdvGatewayClientNotInitCommTest, SubscribeToPublicationByNameReturnsError) {
    ASDVGateway_SubscribeToPublicationByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    ASDVGateway_PublicationMetadata_t publicationMetadata;
    const auto returnStatusCode = ASDVGateway_Client_subscribeToPublicationByName(
            mClient, &params, nullptr,
            SdvGatewayClientNotInitCommTest::noOpSubscriptionNotificationCallback, nullptr,
            &publicationMetadata, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "serviceDiscoveryAgent is null");
}

TEST_F(SdvGatewayClientNotInitCommTest, UnsubscribeFromPublicationReturnsError) {
    const auto returnStatusCode =
            ASDVGateway_Client_unsubscribeFromPublication(mClient, kPublicationId, &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_STREQ(mStatus.errorMessage, "Client comms not initialized");
}

TEST_F(SdvGatewayClientNotInitCommTest, CreatePublicationReturnsError) {
    ASDVGateway_CreatePublicationParams_t params{
            .serviceUnitName = "mirror-position-adjust-impl-1",
            .unitType =
                    ASDVGateway_UnitType_t{
                            .sdvPackageName = "test.package.interface.name",
                            .serviceBundleName = "TestPublisher",
                            .unitTypeName = "MirrorPositionAdjust",
                    },
            .publisherUnitMetadata =
                    ASDVGateway_PublisherUnitMetadata_t{
                            .version = 1,
                            .messageSizeBytes = 64,
                            .messageCount = 16,
                    },
    };
    ASDVGateway_PublicationMetadata_t metadata;
    const auto returnStatusCode =
            ASDVGateway_Client_createPublication(mClient, &params, &metadata, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "serviceRegistrationAgent is null");
}

TEST_F(SdvGatewayClientNotInitCommTest, DestroyPublicationReturnsError) {
    const auto returnStatusCode =
            ASDVGateway_Client_destroyPublication(mClient, kPublicationId, &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_STREQ(mStatus.errorMessage, "Client comms not initialized");
}

TEST_F(SdvGatewayClientNotInitCommTest, RpcCredentialsReturnsError) {
    ASDVGateway_RpcCredentials_t* rpcCredentials;

    const auto returnStatusCode =
            ASDVGateway_Client_rpcCredentials(mClient, &rpcCredentials, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_STREQ(mStatus.errorMessage, "initComms has not been successfully called");
    ASSERT_EQ(rpcCredentials, nullptr);
}

TEST_F(SdvGatewayClientNotInitCommTest, RegisterRpcServerReturnsError) {
    ASDVGateway_RegisterRpcServerParams_t params{
            .serviceUnitName = "GrpcServerImpl",
            .unitType =
                    ASDVGateway_UnitType_t{
                            .sdvPackageName = "test.package.interface.name",
                            .serviceBundleName = "TestBundleInterfaces",
                            .unitTypeName = "GrpcServerInterface",
                    },
            .listeningPort = 8080,
            .serverUnitMetadata =
                    ASDVGateway_ServerUnitMetadata_t{
                            .version = 2,
                    },
    };
    const auto returnStatusCode = ASDVGateway_Client_registerRpcServer(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_STREQ(mStatus.errorMessage, "initComms has not been successfully called");
}

TEST_F(SdvGatewayClientNotInitCommTest, UnregisterRpcServerCallsAgentWhenParameterAreValid) {
    EXPECT_CALL(*mSessionService, unregisterRpcServer(Eq("GrpcServerImpl")))
            .WillOnce(Return(
                    ScopedAStatus::
                            fromServiceSpecificErrorWithMessage(ASDVGateway_StatusCode_UNAVAILABLE,
                                                                "Mock gateway agent error")));

    ASDVGateway_UnregisterRpcServerParams_t params{
            .serviceUnitName = "GrpcServerImpl",
    };
    const auto returnStatusCode =
            ASDVGateway_Client_unregisterRpcServer(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_UNAVAILABLE);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_UNAVAILABLE);
    ASSERT_THAT(mStatus.errorMessage, HasSubstr("Mock gateway agent error"));
}

}  // namespace test
}  // namespace android::sdv::gateway::client
