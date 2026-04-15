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
using aidl::android::hardware::common::fmq::MQDescriptor;
using aidl::google::sdv::gateway::CreatePublicationParams;
using aidl::google::sdv::gateway::FindRpcServerByNameParams;
using aidl::google::sdv::gateway::FindRpcServerResult;
using aidl::google::sdv::gateway::IDataTunnelPublication;
using aidl::google::sdv::gateway::InitCommsParams;
using aidl::google::sdv::gateway::ISdvGatewaySession;
using aidl::google::sdv::gateway::ISdvGatewaySessionListener;
using aidl::google::sdv::gateway::PublicKey;
using aidl::google::sdv::gateway::RegisterRpcServerParams;
using aidl::google::sdv::gateway::RpcCredentialsConfigResult;
using aidl::google::sdv::gateway::SocketAddress;
using aidl::google::sdv::gateway::SubscribeToPublicationByNameParams;
using aidl::google::sdv::gateway::ca::IAuthoritiesListener;
using aidl::google::sdv::gateway::data_tunnel::ClientDescriptor;
using aidl::google::sdv::gateway::data_tunnel::PublicationDescriptor;
using aidl::google::sdv::gateway::service_discovery::PublisherUnitMetadata;
using aidl::google::sdv::gateway::service_discovery::ServerUnitMetadata;
using aidl::google::sdv::gateway::service_discovery::UnitType;
using aidl::google::sdv::identity::ServiceFqin;
using aidl::google::sdv::identity::ServiceIdentity;
using aidl::google::sdv::identity::UnitIdentifier;
using aidl::google::sdv::service_discovery::common::RegistrationToken;
using aidl::google::sdv::service_discovery::discovery::IServiceUnitFetchListener;
using aidl::google::sdv::service_discovery::discovery::ServiceUnitDefinition;
using aidl::google::sdv::service_discovery::discovery::UnitNameParameters;
using android::sdv::dt::core::CommChannel;
using android::sdv::dt::core::InvalidTopicId;
using android::sdv::gateway::test::MockDataTunnelAgentService;
using android::sdv::gateway::test::MockServiceRegistrationAgent;
using ndk::ScopedAStatus;
using ndk::ScopedFileDescriptor;

using ::testing::_;
using ::testing::ByMove;
using ::testing::DoAll;
using ::testing::Eq;
using ::testing::FieldsAre;
using ::testing::HasSubstr;
using ::testing::IsEmpty;
using ::testing::MockFunction;
using ::testing::NotNull;
using ::testing::Optional;
using ::testing::Return;
using ::testing::SetArgPointee;

using aidl::android::hardware::common::fmq::UnsynchronizedWrite;
using AidlMQ = AidlMessageQueue<int8_t, UnsynchronizedWrite>;
using AidlMQDescriptor = MQDescriptor<int8_t, UnsynchronizedWrite>;

using CommPublicationDescriptor = aidl::google::sdv::data_tunnel::PublicationDescriptor;

using namespace std::chrono_literals;
}  // namespace

class SdvGatewayInitClientAndCommsTest : public SdvGatewayInitClientAndCommsTestBase {};

TEST_F(SdvGatewayInitClientAndCommsTest, InitClientShouldFailWhenSessionIsNull) {
    // Force the AIDL ISdvGateway::createSession call to return a null session.
    mSdvGatewayService->mSession.reset();
    const auto returnStatusCode = ASDVGateway_Client_new(&mClient, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_STREQ(mStatus.errorMessage, "createSession returned null session and ok status");
}

TEST_F(SdvGatewayInitClientAndCommsTest, InitClientShouldSucceedWhenSessionIsNotNull) {
    const auto returnStatusCode = ASDVGateway_Client_new(&mClient, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
}

TEST_F(SdvGatewayInitClientAndCommsTest, InitClientShouldFailWhenAlreadyInited) {
    ASDVGateway_Client* secondClient;
    ASDVGateway_Client_new(&mClient, nullptr);
    const auto returnStatusCode = ASDVGateway_Client_new(&secondClient, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_RESOURCE_EXHAUSTED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_RESOURCE_EXHAUSTED);
    ASSERT_STREQ(mStatus.errorMessage,
                 "A single client can be alive per process because its "
                 "identity is tied to the process.");
}

TEST_F(SdvGatewayInitClientAndCommsTest, InitCommsShouldFailWhenInitCommsParamsIsNull) {
    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    const auto returnStatusCode =
            ASDVGateway_Client_initComms(mClient, /* initCommsParams */ nullptr, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "initCommsParams is null");
}

TEST_F(SdvGatewayInitClientAndCommsTest, InitCommsShouldFailWhenInitCommsParamsIsInvalid) {
    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    memset(params.packageName, 's', sizeof(params.packageName));
    const auto returnStatusCode = ASDVGateway_Client_initComms(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "initCommsParams->packageName too long");
}

TEST_F(SdvGatewayInitClientAndCommsTest, InitCommsShouldFailWhenAidlInitCommsCallFails) {
    EXPECT_CALL(*mSessionService, initComms(EqInitCommsParams()))
            .WillOnce(Return(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                    ASDVGateway_StatusCode_UNAUTHENTICATED, "Mock initComms AIDL error")));
    EXPECT_CALL(*mDataTunnelAgent, Connect(_, _)).Times(0);

    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    const auto returnStatusCode = ASDVGateway_Client_initComms(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_STREQ(mStatus.errorMessage,
                 "Status(-8, EX_SERVICE_SPECIFIC): '16: Mock initComms AIDL error'");
}

TEST_F(SdvGatewayInitClientAndCommsTest, InitCommsShouldFailWhenServiceDiscoveryAgentCallFails) {
    EXPECT_CALL(*mSessionService, initComms(EqInitCommsParams()))
            .WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, serviceDiscoveryAgent(_))
            .WillOnce(Return(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                    ASDVGateway_StatusCode_UNAUTHENTICATED,
                    "Mock serviceDiscoveryAgent AIDL error")));

    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    const auto returnStatusCode = ASDVGateway_Client_initComms(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_STREQ(mStatus.errorMessage,
                 "Status(-8, EX_SERVICE_SPECIFIC): '16: Mock serviceDiscoveryAgent AIDL error'");
}

TEST_F(SdvGatewayInitClientAndCommsTest,
       InitCommsShouldFailWhenServiceDiscoveryAgentCallReturnsNull) {
    EXPECT_CALL(*mSessionService, initComms(EqInitCommsParams()))
            .WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, serviceDiscoveryAgent(_))
            .WillOnce(DoAll(SetArgPointee<0>(nullptr), Return(ScopedAStatus::ok())));

    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    const auto returnStatusCode = ASDVGateway_Client_initComms(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_STREQ(mStatus.errorMessage, "IServiceDiscoveryAgent is null");
}

TEST_F(SdvGatewayInitClientAndCommsTest, InitCommsShouldFailWhenAuthzServiceFails) {
    EXPECT_CALL(*mSessionService, initComms(EqInitCommsParams()))
            .WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, serviceDiscoveryAgent(_))
            .WillOnce(DoAll(SetArgPointee<0>(mServiceDiscoveryAgent), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, authzService(_))
            .WillOnce(Return(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                    ASDVGateway_StatusCode_UNAUTHENTICATED, "Mock authzService AIDL error")));

    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    const auto returnStatusCode = ASDVGateway_Client_initComms(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_STREQ(mStatus.errorMessage,
                 "Status(-8, EX_SERVICE_SPECIFIC): '16: Mock authzService AIDL error'");
}

TEST_F(SdvGatewayInitClientAndCommsTest, InitCommsShouldFailWhenAuthzServiceReturnsNull) {
    EXPECT_CALL(*mSessionService, initComms(EqInitCommsParams()))
            .WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, serviceDiscoveryAgent(_))
            .WillOnce(DoAll(SetArgPointee<0>(mServiceDiscoveryAgent), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, authzService(_)).WillOnce(Return(ScopedAStatus::ok()));

    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    const auto returnStatusCode = ASDVGateway_Client_initComms(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_STREQ(mStatus.errorMessage, "IAuthzService is null");
}

TEST_F(SdvGatewayInitClientAndCommsTest, InitCommsShouldFailWhenDataTunnelAgentFails) {
    EXPECT_CALL(*mSessionService, initComms(EqInitCommsParams()))
            .WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, serviceDiscoveryAgent(_))
            .WillOnce(DoAll(SetArgPointee<0>(mServiceDiscoveryAgent), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, authzService(_))
            .WillOnce(DoAll(SetArgPointee<0>(mAuthzService), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, ownServiceIdentity(_))
            .WillOnce(DoAll(SetArgPointee<0>(mOwnServiceIdentity), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, dataTunnelAgent(_))
            .WillOnce(Return(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                    ASDVGateway_StatusCode_UNAUTHENTICATED, "Mock error")));

    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    const auto returnStatusCode = ASDVGateway_Client_initComms(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_THAT(mStatus.errorMessage, HasSubstr("Mock error"));
}

TEST_F(SdvGatewayInitClientAndCommsTest, InitCommsShouldFailWhenDataTunnelAgentReturnsNull) {
    EXPECT_CALL(*mSessionService, initComms(EqInitCommsParams()))
            .WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, serviceDiscoveryAgent(_))
            .WillOnce(DoAll(SetArgPointee<0>(mServiceDiscoveryAgent), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, authzService(_))
            .WillOnce(DoAll(SetArgPointee<0>(mAuthzService), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, ownServiceIdentity(_))
            .WillOnce(DoAll(SetArgPointee<0>(mOwnServiceIdentity), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, dataTunnelAgent(_)).WillOnce(Return(ScopedAStatus::ok()));

    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    const auto returnStatusCode = ASDVGateway_Client_initComms(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_STREQ(mStatus.errorMessage, "data_tunnel::IAgentService is null");
}

TEST_F(SdvGatewayInitClientAndCommsTest,
       InitCommsShouldFailWhenServiceRegistrationAgentReturnsNull) {
    EXPECT_CALL(*mSessionService, initComms(EqInitCommsParams()))
            .WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, serviceDiscoveryAgent(_))
            .WillOnce(DoAll(SetArgPointee<0>(mServiceDiscoveryAgent), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, authzService(_))
            .WillOnce(DoAll(SetArgPointee<0>(mAuthzService), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, ownServiceIdentity(_))
            .WillOnce(DoAll(SetArgPointee<0>(mOwnServiceIdentity), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, dataTunnelAgent(_))
            .WillOnce(DoAll(SetArgPointee<0>(mDataTunnelAgent), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mDataTunnelAgent, Connect(Eq(mOwnServiceIdentity.sid), _))
            .WillOnce(
                    [this](int64_t,
                           aidl::google::sdv::data_tunnel::ClientDescriptor* outClientDescriptor) {
                        outClientDescriptor->client_id = kClientId;
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mSrv2ClientPipeFds[0]);
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mClient2SrvPipeFds[1]);
                        return ScopedAStatus::ok();
                    });
    EXPECT_CALL(*mSessionService, serviceRegistrationAgent(_))
            .WillOnce(Return(ScopedAStatus::ok()));

    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    const auto returnStatusCode = ASDVGateway_Client_initComms(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_STREQ(mStatus.errorMessage, "IServiceRegistrationAgent is null");
}

TEST_F(SdvGatewayInitClientAndCommsTest, InitCommsShouldFailWhenServiceRegistrationAgentFails) {
    EXPECT_CALL(*mSessionService, initComms(EqInitCommsParams()))
            .WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, serviceDiscoveryAgent(_))
            .WillOnce(DoAll(SetArgPointee<0>(mServiceDiscoveryAgent), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, authzService(_))
            .WillOnce(DoAll(SetArgPointee<0>(mAuthzService), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, ownServiceIdentity(_))
            .WillOnce(DoAll(SetArgPointee<0>(mOwnServiceIdentity), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, dataTunnelAgent(_))
            .WillOnce(DoAll(SetArgPointee<0>(mDataTunnelAgent), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mDataTunnelAgent, Connect(Eq(mOwnServiceIdentity.sid), _))
            .WillOnce(
                    [this](int64_t,
                           aidl::google::sdv::data_tunnel::ClientDescriptor* outClientDescriptor) {
                        outClientDescriptor->client_id = kClientId;
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mSrv2ClientPipeFds[0]);
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mClient2SrvPipeFds[1]);
                        return ScopedAStatus::ok();
                    });
    EXPECT_CALL(*mSessionService, serviceRegistrationAgent(_))
            .WillOnce(Return(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                    ASDVGateway_StatusCode_UNAUTHENTICATED, "Mock error")));

    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    const auto returnStatusCode = ASDVGateway_Client_initComms(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_THAT(mStatus.errorMessage, HasSubstr("Mock error"));
}

TEST_F(SdvGatewayInitClientAndCommsTest, InitCommsShouldFailWhenOwnIdentityCallFails) {
    EXPECT_CALL(*mSessionService, initComms(EqInitCommsParams()))
            .WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, serviceDiscoveryAgent(_))
            .WillOnce(DoAll(SetArgPointee<0>(mServiceDiscoveryAgent), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, authzService(_))
            .WillOnce(DoAll(SetArgPointee<0>(mAuthzService), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, ownServiceIdentity(_))
            .WillOnce(Return(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                    ASDVGateway_StatusCode_UNAUTHENTICATED, "Mock ownServiceIdentity AIDL error")));

    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    const auto returnStatusCode = ASDVGateway_Client_initComms(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_STREQ(mStatus.errorMessage,
                 "Status(-8, EX_SERVICE_SPECIFIC): '16: Mock ownServiceIdentity AIDL error'");
}

TEST_F(SdvGatewayInitClientAndCommsTest, InitCommsShouldFailWhenConnectSucceedsButContainsNoFDs) {
    EXPECT_CALL(*mSessionService, initComms(EqInitCommsParams()))
            .WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, serviceDiscoveryAgent(_))
            .WillOnce(DoAll(SetArgPointee<0>(mServiceDiscoveryAgent), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, authzService(_))
            .WillOnce(DoAll(SetArgPointee<0>(mAuthzService), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, ownServiceIdentity(_))
            .WillOnce(DoAll(SetArgPointee<0>(mOwnServiceIdentity), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, dataTunnelAgent(_))
            .WillOnce(DoAll(SetArgPointee<0>(mDataTunnelAgent), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mDataTunnelAgent, Connect(Eq(mOwnServiceIdentity.sid), _))
            .WillOnce(Return(ScopedAStatus::ok()));

    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    const auto returnStatusCode = ASDVGateway_Client_initComms(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_STREQ(mStatus.errorMessage, "comm_pipe_handle.size() != 2");
}

TEST_F(SdvGatewayInitClientAndCommsTest, InitCommsShouldFailWhenConnectCallFails) {
    EXPECT_CALL(*mSessionService, initComms(EqInitCommsParams()))
            .WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, serviceDiscoveryAgent(_))
            .WillOnce(DoAll(SetArgPointee<0>(mServiceDiscoveryAgent), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, authzService(_))
            .WillOnce(DoAll(SetArgPointee<0>(mAuthzService), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, ownServiceIdentity(_))
            .WillOnce(DoAll(SetArgPointee<0>(mOwnServiceIdentity), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mDataTunnelAgent, Connect(Eq(mOwnServiceIdentity.sid), _))
            .WillOnce(Return(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                    ASDVGateway_StatusCode_UNAUTHENTICATED, "Mock Connect AIDL error")));

    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    const auto returnStatusCode = ASDVGateway_Client_initComms(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_STREQ(mStatus.errorMessage,
                 "Status(-8, EX_SERVICE_SPECIFIC): '16: Mock Connect AIDL error'");
}

TEST_F(SdvGatewayInitClientAndCommsTest, InitCommsShouldFailWhenRpcCredentialsConfigCallFails) {
    EXPECT_CALL(*mSessionService, initComms(EqInitCommsParams()))
            .WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, serviceDiscoveryAgent(_))
            .WillOnce(DoAll(SetArgPointee<0>(mServiceDiscoveryAgent), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, authzService(_))
            .WillOnce(DoAll(SetArgPointee<0>(mAuthzService), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, ownServiceIdentity(_))
            .WillOnce(DoAll(SetArgPointee<0>(mOwnServiceIdentity), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mDataTunnelAgent, Connect(Eq(mOwnServiceIdentity.sid), _))
            .WillOnce(
                    [this](int64_t,
                           aidl::google::sdv::data_tunnel::ClientDescriptor* outClientDescriptor) {
                        outClientDescriptor->client_id = kClientId;
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mSrv2ClientPipeFds[0]);
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mClient2SrvPipeFds[1]);
                        return ScopedAStatus::ok();
                    });
    EXPECT_CALL(*mSessionService, rpcCredentialsConfig(_))
            .WillOnce(Return(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                    ASDVGateway_StatusCode_UNAUTHENTICATED,
                    "Mock rpcCredentialsConfig AIDL error")));

    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    const auto returnStatusCode = ASDVGateway_Client_initComms(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_STREQ(mStatus.errorMessage,
                 "Status(-8, EX_SERVICE_SPECIFIC): '16: Mock rpcCredentialsConfig AIDL error'");
}

TEST_F(SdvGatewayInitClientAndCommsTest, InitCommsShouldSucceedWhenSessionCallsSucceeds) {
    EXPECT_CALL(*mSessionService, initComms(EqInitCommsParams()))
            .WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, serviceDiscoveryAgent(_))
            .WillOnce(DoAll(SetArgPointee<0>(mServiceDiscoveryAgent), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, authzService(_))
            .WillOnce(DoAll(SetArgPointee<0>(mAuthzService), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, ownServiceIdentity(_))
            .WillOnce(DoAll(SetArgPointee<0>(mOwnServiceIdentity), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mDataTunnelAgent, Connect(Eq(mOwnServiceIdentity.sid), _))
            .WillOnce(
                    [this](int64_t,
                           aidl::google::sdv::data_tunnel::ClientDescriptor* outClientDescriptor) {
                        outClientDescriptor->client_id = kClientId;
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mSrv2ClientPipeFds[0]);
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mClient2SrvPipeFds[1]);
                        return ScopedAStatus::ok();
                    });
    EXPECT_CALL(*mSessionService, rpcCredentialsConfig(_))
            .WillOnce([](RpcCredentialsConfigResult* outRpcCredentialsConfigResult) {
                outRpcCredentialsConfigResult->useInsecureRpc = true;
                return ScopedAStatus::ok();
            });
    EXPECT_CALL(*mSessionService, getRpcNetworkHandle(_))
            .WillOnce(DoAll(SetArgPointee<0>(kRpcNetworkHandle), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, setListener(_)).WillOnce(Return(ScopedAStatus::ok()));

    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    const auto returnStatusCode = ASDVGateway_Client_initComms(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
}

TEST_F(SdvGatewayInitClientAndCommsTest,
       InitCommsShouldReturnFailureWhenSecureRpcEnabledButFailedToRegisterAuthoritiesListener) {
    EXPECT_CALL(*mSessionService, initComms(EqInitCommsParams()))
            .WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, serviceDiscoveryAgent(_))
            .WillOnce(DoAll(SetArgPointee<0>(mServiceDiscoveryAgent), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, authzService(_))
            .WillOnce(DoAll(SetArgPointee<0>(mAuthzService), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, ownServiceIdentity(_))
            .WillOnce(DoAll(SetArgPointee<0>(mOwnServiceIdentity), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mDataTunnelAgent, Connect(Eq(mOwnServiceIdentity.sid), _))
            .WillOnce(
                    [this](int64_t,
                           aidl::google::sdv::data_tunnel::ClientDescriptor* outClientDescriptor) {
                        outClientDescriptor->client_id = kClientId;
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mSrv2ClientPipeFds[0]);
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mClient2SrvPipeFds[1]);
                        return ScopedAStatus::ok();
                    });
    EXPECT_CALL(*mSessionService, rpcCredentialsConfig(_))
            .WillOnce([](RpcCredentialsConfigResult* outRpcCredentialsConfigResult) {
                outRpcCredentialsConfigResult->useInsecureRpc = false;
                return ScopedAStatus::ok();
            });
    EXPECT_CALL(*mSessionService, getRpcNetworkHandle(_))
            .WillOnce(DoAll(SetArgPointee<0>(kRpcNetworkHandle), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, setListener(_)).WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, setAuthoritiesListener(_))
            .WillOnce(Return(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                    ASDVGateway_StatusCode_UNAUTHENTICATED, "Mock error")));

    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    const auto returnStatusCode = ASDVGateway_Client_initComms(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_THAT(mStatus.errorMessage, HasSubstr("Mock error"));
}

TEST_F(SdvGatewayInitClientAndCommsTest,
       InitCommsShouldReturnFailureWhenSecureRpcEnabledButNoAuthoritiesReceived) {
    EXPECT_CALL(*mSessionService, initComms(EqInitCommsParams()))
            .WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, serviceDiscoveryAgent(_))
            .WillOnce(DoAll(SetArgPointee<0>(mServiceDiscoveryAgent), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, authzService(_))
            .WillOnce(DoAll(SetArgPointee<0>(mAuthzService), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, ownServiceIdentity(_))
            .WillOnce(DoAll(SetArgPointee<0>(mOwnServiceIdentity), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mDataTunnelAgent, Connect(Eq(mOwnServiceIdentity.sid), _))
            .WillOnce(
                    [this](int64_t,
                           aidl::google::sdv::data_tunnel::ClientDescriptor* outClientDescriptor) {
                        outClientDescriptor->client_id = kClientId;
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mSrv2ClientPipeFds[0]);
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mClient2SrvPipeFds[1]);
                        return ScopedAStatus::ok();
                    });
    EXPECT_CALL(*mSessionService, rpcCredentialsConfig(_))
            .WillOnce([](RpcCredentialsConfigResult* outRpcCredentialsConfigResult) {
                outRpcCredentialsConfigResult->useInsecureRpc = false;
                return ScopedAStatus::ok();
            });
    EXPECT_CALL(*mSessionService, getRpcNetworkHandle(_))
            .WillOnce(DoAll(SetArgPointee<0>(kRpcNetworkHandle), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, setListener(_)).WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, setAuthoritiesListener(_)).WillOnce(Return(ScopedAStatus::ok()));

    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    const auto returnStatusCode = ASDVGateway_Client_initComms(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_THAT(mStatus.errorMessage, HasSubstr("AuthoritiesListener callback timeout"));
}

TEST_F(SdvGatewayInitClientAndCommsTest,
       InitCommsShouldReturnFailureWhenSecureRpcEnabledButCannotFindAuthority) {
    EXPECT_CALL(*mSessionService, initComms(EqInitCommsParams()))
            .WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, serviceDiscoveryAgent(_))
            .WillOnce(DoAll(SetArgPointee<0>(mServiceDiscoveryAgent), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, authzService(_))
            .WillOnce(DoAll(SetArgPointee<0>(mAuthzService), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, ownServiceIdentity(_))
            .WillOnce(DoAll(SetArgPointee<0>(mOwnServiceIdentity), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mDataTunnelAgent, Connect(Eq(mOwnServiceIdentity.sid), _))
            .WillOnce(
                    [this](int64_t,
                           aidl::google::sdv::data_tunnel::ClientDescriptor* outClientDescriptor) {
                        outClientDescriptor->client_id = kClientId;
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mSrv2ClientPipeFds[0]);
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mClient2SrvPipeFds[1]);
                        return ScopedAStatus::ok();
                    });
    EXPECT_CALL(*mSessionService, rpcCredentialsConfig(_))
            .WillOnce([](RpcCredentialsConfigResult* outRpcCredentialsConfigResult) {
                outRpcCredentialsConfigResult->useInsecureRpc = false;
                return ScopedAStatus::ok();
            });
    EXPECT_CALL(*mSessionService, getRpcNetworkHandle(_))
            .WillOnce(DoAll(SetArgPointee<0>(kRpcNetworkHandle), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, setListener(_)).WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, setAuthoritiesListener(_))
            .WillOnce([&](const std::shared_ptr<IAuthoritiesListener>& listener) {
                listener->onAuthoritiesChanged("");
                return ScopedAStatus::ok();
            });

    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    const auto returnStatusCode = ASDVGateway_Client_initComms(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_THAT(mStatus.errorMessage, HasSubstr("not declared"));
}

TEST_F(SdvGatewayInitClientAndCommsTest,
       InitCommsShouldReturnFailureWhenSecureRpcEnabledButFailedToGenerateCertificate) {
    EXPECT_CALL(*mSessionService, initComms(EqInitCommsParams()))
            .WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, serviceDiscoveryAgent(_))
            .WillOnce(DoAll(SetArgPointee<0>(mServiceDiscoveryAgent), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, authzService(_))
            .WillOnce(DoAll(SetArgPointee<0>(mAuthzService), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, ownServiceIdentity(_))
            .WillOnce(DoAll(SetArgPointee<0>(mOwnServiceIdentity), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mDataTunnelAgent, Connect(Eq(mOwnServiceIdentity.sid), _))
            .WillOnce(
                    [this](int64_t,
                           aidl::google::sdv::data_tunnel::ClientDescriptor* outClientDescriptor) {
                        outClientDescriptor->client_id = kClientId;
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mSrv2ClientPipeFds[0]);
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mClient2SrvPipeFds[1]);
                        return ScopedAStatus::ok();
                    });
    EXPECT_CALL(*mSessionService, rpcCredentialsConfig(_))
            .WillOnce([](RpcCredentialsConfigResult* outRpcCredentialsConfigResult) {
                outRpcCredentialsConfigResult->useInsecureRpc = false;
                return ScopedAStatus::ok();
            });
    EXPECT_CALL(*mSessionService, getRpcNetworkHandle(_))
            .WillOnce(DoAll(SetArgPointee<0>(kRpcNetworkHandle), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, setListener(_)).WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, setAuthoritiesListener(_))
            .WillOnce([&](const std::shared_ptr<IAuthoritiesListener>& listener) {
                listener->onAuthoritiesChanged("");
                return ScopedAStatus::ok();
            });
    auto mockCertificateAuthority = ndk::SharedRefBase::make<CertificateAuthority>();
    auto binder = mockCertificateAuthority->asBinder();
    ASSERT_NE(binder, nullptr);
    auto addServiceStatus =
            AServiceManager_addService(binder.get(), "google.sdv.ca.ICertificateAuthority/default");
    ASSERT_EQ(addServiceStatus, EX_NONE);
    EXPECT_CALL(*mockCertificateAuthority, requestCertification(_, _))
            .WillOnce(Return(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                    ASDVGateway_StatusCode_UNAUTHENTICATED, "Mock error")));

    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    const auto returnStatusCode = ASDVGateway_Client_initComms(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_THAT(mStatus.errorMessage, HasSubstr("Mock error"));
}

TEST_F(SdvGatewayInitClientAndCommsTest, InitCommsShouldReturnErrorWhenFailedToSetprocnetwork) {
    EXPECT_CALL(*mSessionService, initComms(EqInitCommsParams()))
            .WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, serviceDiscoveryAgent(_))
            .WillOnce(DoAll(SetArgPointee<0>(mServiceDiscoveryAgent), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, authzService(_))
            .WillOnce(DoAll(SetArgPointee<0>(mAuthzService), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, ownServiceIdentity(_))
            .WillOnce(DoAll(SetArgPointee<0>(mOwnServiceIdentity), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mDataTunnelAgent, Connect(Eq(mOwnServiceIdentity.sid), _))
            .WillOnce(
                    [this](int64_t,
                           aidl::google::sdv::data_tunnel::ClientDescriptor* outClientDescriptor) {
                        outClientDescriptor->client_id = kClientId;
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mSrv2ClientPipeFds[0]);
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mClient2SrvPipeFds[1]);
                        return ScopedAStatus::ok();
                    });
    EXPECT_CALL(*mSessionService, rpcCredentialsConfig(_))
            .WillOnce([](RpcCredentialsConfigResult* outRpcCredentialsConfigResult) {
                outRpcCredentialsConfigResult->useInsecureRpc = true;
                return ScopedAStatus::ok();
            });
    // Some random number, setprocnetwork should fail here.
    // This number should never match real network handle, as it does not have the magic number.
    EXPECT_CALL(*mSessionService, getRpcNetworkHandle(_))
            .WillOnce(DoAll(SetArgPointee<0>(0xabcd), Return(ScopedAStatus::ok())));

    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    const auto returnStatusCode = ASDVGateway_Client_initComms(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_THAT(mStatus.errorMessage, HasSubstr("Failed to android_setprocnetwork to"));
}

TEST_F(SdvGatewayInitClientAndCommsTest,
       SetClientNotificationCallbackShouldReceiveClientNotificationsOnRpcNetworkChanged) {
    // Common setup for initComms
    EXPECT_CALL(*mSessionService, initComms(EqInitCommsParams()))
            .WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, serviceDiscoveryAgent(_))
            .WillOnce(DoAll(SetArgPointee<0>(mServiceDiscoveryAgent), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, authzService(_))
            .WillOnce(DoAll(SetArgPointee<0>(mAuthzService), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, ownServiceIdentity(_))
            .WillOnce(DoAll(SetArgPointee<0>(mOwnServiceIdentity), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mDataTunnelAgent, Connect(Eq(mOwnServiceIdentity.sid), _))
            .WillOnce(
                    [this](int64_t,
                           aidl::google::sdv::data_tunnel::ClientDescriptor* outClientDescriptor) {
                        outClientDescriptor->client_id = kClientId;
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mSrv2ClientPipeFds[0]);
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mClient2SrvPipeFds[1]);
                        return ScopedAStatus::ok();
                    });
    EXPECT_CALL(*mSessionService, rpcCredentialsConfig(_))
            .WillOnce([](RpcCredentialsConfigResult* outRpcCredentialsConfigResult) {
                outRpcCredentialsConfigResult->useInsecureRpc = true;
                return ScopedAStatus::ok();
            });
    // Simulate the case when RPC is not available on initComms.
    EXPECT_CALL(*mSessionService, getRpcNetworkHandle(_))
            .WillOnce(DoAll(SetArgPointee<0>(kRpcNetworkHandle),
                            Return(ScopedAStatus::fromServiceSpecificError(1))));
    std::shared_ptr<ISdvGatewaySessionListener> listener;
    EXPECT_CALL(*mSessionService, setListener(_))
            .WillOnce([&, this](const std::shared_ptr<ISdvGatewaySessionListener>& clientListener) {
                listener = clientListener;
                return ScopedAStatus::ok();
            });
    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    const auto returnStatusCode = ASDVGateway_Client_initComms(mClient, &params, &mStatus);

    ASDVGateway_Client_setClientNotificationCallback(mClient, ClientNotification,
                                                     /*userData*/ nullptr, &mStatus);
    // Simulate the case when network handle is available.
    EXPECT_CALL(*mSessionService, getRpcNetworkHandle(_))
            .WillOnce(DoAll(SetArgPointee<0>(kRpcNetworkHandle), Return(ScopedAStatus::ok())));
    listener->onEvent(ISdvGatewaySessionListener::EventType::RPC_NETWORK_HANDLE_CHANGED);

    auto notifications = gClientNotifications.getWithin(50ms);
    ASSERT_EQ(notifications.size(), 1);
    ASSERT_EQ(notifications[0].event, ASDVGateway_ClientNotificationType_RpcAvailabilityChanged);
}

TEST_F(SdvGatewayInitClientAndCommsTest,
       ClientNotificationsWillNotBeInvokedOnRpcNetworkChangedButFailedToGetNetworkHandle) {
    // Common setup for initComms
    EXPECT_CALL(*mSessionService, initComms(EqInitCommsParams()))
            .WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, serviceDiscoveryAgent(_))
            .WillOnce(DoAll(SetArgPointee<0>(mServiceDiscoveryAgent), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, authzService(_))
            .WillOnce(DoAll(SetArgPointee<0>(mAuthzService), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, ownServiceIdentity(_))
            .WillOnce(DoAll(SetArgPointee<0>(mOwnServiceIdentity), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mDataTunnelAgent, Connect(Eq(mOwnServiceIdentity.sid), _))
            .WillOnce(
                    [this](int64_t,
                           aidl::google::sdv::data_tunnel::ClientDescriptor* outClientDescriptor) {
                        outClientDescriptor->client_id = kClientId;
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mSrv2ClientPipeFds[0]);
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mClient2SrvPipeFds[1]);
                        return ScopedAStatus::ok();
                    });
    EXPECT_CALL(*mSessionService, rpcCredentialsConfig(_))
            .WillOnce([](RpcCredentialsConfigResult* outRpcCredentialsConfigResult) {
                outRpcCredentialsConfigResult->useInsecureRpc = true;
                return ScopedAStatus::ok();
            });
    // Simulate the case when RPC is not available on initComms.
    EXPECT_CALL(*mSessionService, getRpcNetworkHandle(_))
            .WillOnce(DoAll(SetArgPointee<0>(kRpcNetworkHandle),
                            Return(ScopedAStatus::fromServiceSpecificError(1))));
    std::shared_ptr<ISdvGatewaySessionListener> listener;
    EXPECT_CALL(*mSessionService, setListener(_))
            .WillOnce([&, this](const std::shared_ptr<ISdvGatewaySessionListener>& clientListener) {
                listener = clientListener;
                return ScopedAStatus::ok();
            });
    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    const auto returnStatusCode = ASDVGateway_Client_initComms(mClient, &params, &mStatus);

    ASDVGateway_Client_setClientNotificationCallback(mClient, ClientNotification,
                                                     /*userData*/ nullptr, &mStatus);
    // Simulate the case when network handle is available.
    EXPECT_CALL(*mSessionService, getRpcNetworkHandle(_))
            .WillOnce(DoAll(SetArgPointee<0>(kRpcNetworkHandle),
                            Return(ScopedAStatus::fromServiceSpecificError(1))));
    listener->onEvent(ISdvGatewaySessionListener::EventType::RPC_NETWORK_HANDLE_CHANGED);

    ASSERT_TRUE(gClientNotifications.getWithin(5ms).empty());
}

TEST_F(SdvGatewayInitClientAndCommsTest,
       InitCommsShouldReturnErrorWhenNoRpcNetworkHandleReceivedAndFailedToRegisterListener) {
    // Common setup for initComms
    EXPECT_CALL(*mSessionService, initComms(EqInitCommsParams()))
            .WillOnce(Return(ScopedAStatus::ok()));
    EXPECT_CALL(*mSessionService, serviceDiscoveryAgent(_))
            .WillOnce(DoAll(SetArgPointee<0>(mServiceDiscoveryAgent), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, authzService(_))
            .WillOnce(DoAll(SetArgPointee<0>(mAuthzService), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mSessionService, ownServiceIdentity(_))
            .WillOnce(DoAll(SetArgPointee<0>(mOwnServiceIdentity), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mDataTunnelAgent, Connect(Eq(mOwnServiceIdentity.sid), _))
            .WillOnce(
                    [this](int64_t,
                           aidl::google::sdv::data_tunnel::ClientDescriptor* outClientDescriptor) {
                        outClientDescriptor->client_id = kClientId;
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mSrv2ClientPipeFds[0]);
                        outClientDescriptor->comm_pipe_handle.fds.emplace_back(
                                mClient2SrvPipeFds[1]);
                        return ScopedAStatus::ok();
                    });
    EXPECT_CALL(*mSessionService, rpcCredentialsConfig(_))
            .WillOnce([](RpcCredentialsConfigResult* outRpcCredentialsConfigResult) {
                outRpcCredentialsConfigResult->useInsecureRpc = true;
                return ScopedAStatus::ok();
            });
    // Simulate the case when RPC is not available on initComms.
    EXPECT_CALL(*mSessionService, getRpcNetworkHandle(_))
            .WillOnce(DoAll(SetArgPointee<0>(kRpcNetworkHandle),
                            Return(ScopedAStatus::fromServiceSpecificError(
                                    ASDVGateway_StatusCode_CANCELLED))));
    EXPECT_CALL(*mSessionService, setListener(_))
            .WillOnce(Return(ScopedAStatus::fromServiceSpecificError(1)));
    ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    const auto returnStatusCode = ASDVGateway_Client_initComms(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_CANCELLED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_CANCELLED);
}

/**
 * Base class for tests that use a new client without initComms.
 */
class SdvGatewayClientBeforeInitCommsTest : public SdvGatewayInitClientAndCommsTestBase {
protected:
    void SetUp() override {
        SdvGatewayInitClientAndCommsTestBase::SetUp();

        const auto returnStatusCode = ASDVGateway_Client_new(&mClient, &mStatus);
        ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
        ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
        ASSERT_STREQ(mStatus.errorMessage, "");
    }
};

TEST_F(SdvGatewayClientBeforeInitCommsTest,
       RpcIsNotAvailableAndProcessIsNotBoundToSdvRpcNetworkInterface) {
    ASSERT_FALSE(ASDVGateway_Client_isRpcAvailable(mClient));
    ASSERT_FALSE(ASDVGateway_Client_isProcessBoundToSdvRpcNetworkInterface(mClient));
}

TEST_F(SdvGatewayClientBeforeInitCommsTest, UnbindProcessFromSdvRpcNetworkInterfaceCallSucceeds) {
    const auto returnStatusCode =
            ASDVGateway_Client_unbindProcessFromSdvRpcNetworkInterface(mClient, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
}

TEST_F(SdvGatewayClientBeforeInitCommsTest, BindProcessToSdvRpcNetworkInterfaceCallFails) {
    const auto returnStatusCode =
            ASDVGateway_Client_bindProcessToSdvRpcNetworkInterface(mClient, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_STREQ(mStatus.errorMessage, "RPC network handle is not available");
}

TEST_F(SdvGatewayInitClientAndCommsTest, DeleteWillIgnoreErrorFromCommStack) {
    EXPECT_CALL(*mSessionService, close())
            .WillOnce(Return(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                    ASDVGateway_StatusCode_UNAUTHENTICATED, "Mock error")));

    ASDVGateway_Client_new(&mClient, &mStatus);
    const auto returnStatusCode = ASDVGateway_Client_delete(mClient, &mStatus);
    mClient = nullptr;

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
}

/**
 * Base class for tests that use a initialized client and insecure RPC.
 */
class SdvGatewayClientTest : public SdvGatewayInsecureRpcClientTestBase {};

TEST_F(SdvGatewayClientTest,
       NoClientNotificationsShouldBeReceivedWithoutSetClientNotificationCallback) {
    mCommChannel->SendMessage(
            CommChannel::Message::
                    ExceptionMessage(InvalidTopicId,
                                     CommChannel::Message::Exception_ClientDisconnected));
    ASSERT_TRUE(gClientNotifications.getWithin(2ms).empty());
}

TEST_F(SdvGatewayClientTest, SetClientNotificationCallbackShouldReceiveClientNotifications) {
    int userData = 123;
    ASDVGateway_Client_setClientNotificationCallback(mClient,
                                                     SdvGatewayClientTest::ClientNotification,
                                                     reinterpret_cast<void*>(&userData), &mStatus);
    mCommChannel->SendMessage(
            CommChannel::Message::
                    ExceptionMessage(InvalidTopicId,
                                     CommChannel::Message::Exception_ClientDisconnected));
    auto notifications = gClientNotifications.getWithin(50ms);
    ASSERT_EQ(notifications.size(), 1);
    ASSERT_EQ(notifications[0].event, ASDVGateway_ClientNotificationType_Disconnected);
    ASSERT_EQ(notifications[0].userData, reinterpret_cast<void*>(&userData));
}

TEST_F(SdvGatewayClientTest, CreateServiceFqinShouldSucceedWhenFqinIsValid) {
    std::string fqin = "vm1:com.android.sdv.gateway.test.BundleName/default";
    ASDVGateway_ServiceFqin_t serviceFqin;
    const auto returnStatusCode =
            ASDVGateway_Client_createServiceFqin(mClient, fqin.c_str(), fqin.size(), &serviceFqin,
                                                 &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_STREQ(serviceFqin.sdvVmName, "vm1");
    ASSERT_STREQ(serviceFqin.packageName, "com.android.sdv.gateway.test");
    ASSERT_STREQ(serviceFqin.serviceBundleName, "BundleName");
    ASSERT_STREQ(serviceFqin.serviceInstanceName, "default");
}

TEST_F(SdvGatewayClientTest, CreateServiceFqinReturnsErrorWhenServiceFqinIsNull) {
    ASDVGateway_ServiceFqin_t serviceFqin;
    const auto returnStatusCode =
            ASDVGateway_Client_createServiceFqin(mClient, /* serviceFqin */ nullptr,
                                                 /* serviceFqinSize */ 0, &serviceFqin, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "serviceFqin is null ");
}

TEST_F(SdvGatewayClientTest, CreateServiceFqinShouldSucceedWhenOutServiceFqinIsNull) {
    std::string fqin = "vm1:com.android.sdv.gateway.test.BundleName/default";
    const auto returnStatusCode =
            ASDVGateway_Client_createServiceFqin(mClient, fqin.c_str(), fqin.size(),
                                                 /* outServiceFqin */ nullptr, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "outServiceFqin is null ");
}

TEST_F(SdvGatewayClientTest, CreateServiceFqinShouldSucceedWhenFqinIsMaxSize) {
    std::string fqin = "vm-has-31-symbols-9012345678901:com.google.sdv.with_127_length_"
                       "x01234567890123456789012345678901234567890123456789012345678901234567890123"
                       "456789012345678901234.ServiceWith_47_Symbols0123456789012345678901234/"
                       "instance-has-47-symbols-90123456789012345678901";
    ASDVGateway_ServiceFqin_t serviceFqin;
    const auto returnStatusCode =
            ASDVGateway_Client_createServiceFqin(mClient, fqin.c_str(), fqin.size(), &serviceFqin,
                                                 &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_STREQ(serviceFqin.sdvVmName, "vm-has-31-symbols-9012345678901");
    ASSERT_STREQ(serviceFqin.packageName,
                 "com.google.sdv.with_127_length_"
                 "x01234567890123456789012345678901234567890123456789012345678901234567890123456789"
                 "012345678901234");
    ASSERT_STREQ(serviceFqin.serviceBundleName, "ServiceWith_47_Symbols0123456789012345678901234");
    ASSERT_STREQ(serviceFqin.serviceInstanceName,
                 "instance-has-47-symbols-90123456789012345678901");
}

TEST_F(SdvGatewayClientTest, CreateServiceFqinReturnsErrorWhenFqinIsInvalid) {
    std::string invalidFqin = "vm";
    ASDVGateway_ServiceFqin_t serviceFqin;
    const auto returnStatusCode =
            ASDVGateway_Client_createServiceFqin(mClient, invalidFqin.c_str(), invalidFqin.size(),
                                                 &serviceFqin, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    // Actual tests for this are in ConversionTest.cpp
}

TEST_F(SdvGatewayClientTest, GetOwnServiceFqinSuccessfullyReturnsFqin) {
    ASDVGateway_ServiceFqin fqin;
    const auto returnStatusCode = ASDVGateway_Client_getOwnServiceFqin(mClient, &fqin, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_STREQ(fqin.sdvVmName, "vm1");
    ASSERT_STREQ(fqin.packageName, "com.android.sdv.gateway.test");
    ASSERT_STREQ(fqin.serviceBundleName, "BundleName");
    ASSERT_STREQ(fqin.serviceInstanceName, "default");
}

TEST_F(SdvGatewayClientTest, GetOwnServiceFqinReturnsErrorWhenOutServiceFqinIsNull) {
    const auto returnStatusCode =
            ASDVGateway_Client_getOwnServiceFqin(mClient, /* outServiceFqin */ nullptr, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "outServiceFqin is null ");
}

TEST_F(SdvGatewayClientTest, GetOwnServiceFqinAsStringSuccessfullyReturnsFqin) {
    std::string fqinBuffer(ASDVGATEWAY_SERVICE_FQIN_NAME_MAX_SIZE_BYTES_INCLUDING_NUL, '\0');
    const auto returnStatusCode =
            ASDVGateway_Client_getOwnServiceFqinAsString(mClient, fqinBuffer.size(),
                                                         fqinBuffer.data(), &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_STREQ(fqinBuffer.c_str(), "vm1:com.android.sdv.gateway.test.BundleName/default");
}

TEST_F(SdvGatewayClientTest, GetOwnServiceFqinAsStringWithSmallBufferReturnsError) {
    std::string fqinBuffer(ASDVGATEWAY_SERVICE_FQIN_NAME_MAX_SIZE_BYTES_INCLUDING_NUL, '\0');
    const auto returnStatusCode =
            ASDVGateway_Client_getOwnServiceFqinAsString(mClient, 1, fqinBuffer.data(), &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage,
                 "maxFqinAsStringSizeBytes is too small to fit the NUL terminated FQIN string");
}

TEST_F(SdvGatewayClientTest, GetOwnServiceFqinAsStringReturnsErrorWhenOutFqinAsStringIsNull) {
    const auto returnStatusCode =
            ASDVGateway_Client_getOwnServiceFqinAsString(mClient, 1, /* outFqinAsString */ nullptr,
                                                         &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "outFqinAsString is null ");
}

TEST_F(SdvGatewayClientTest, IsRpcAvailableReturnsTrue) {
    const bool isRpcAvailable = ASDVGateway_Client_isRpcAvailable(mClient);

    ASSERT_TRUE(isRpcAvailable);
}

TEST_F(SdvGatewayClientTest, IsProcessBoundToSdvRpcNetworkInterfaceReturnsTrue) {
    const bool isRpcAvailable = ASDVGateway_Client_isProcessBoundToSdvRpcNetworkInterface(mClient);

    ASSERT_TRUE(isRpcAvailable);
}

TEST_F(SdvGatewayClientTest, UnbindProcessFromSdvRpcNetworkInterfaceCallSucceeds) {
    const auto returnStatusCode =
            ASDVGateway_Client_unbindProcessFromSdvRpcNetworkInterface(mClient, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
}

TEST_F(SdvGatewayClientTest, BindProcessToSdvRpcNetworkInterfaceCallSucceeds) {
    const auto returnStatusCode =
            ASDVGateway_Client_bindProcessToSdvRpcNetworkInterface(mClient, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
}

TEST_F(SdvGatewayClientTest,
       BindProcessToSdvRpcNetworkInterfaceReturnsErrorWhenUnderlyingCallFails) {
    const auto returnStatusCode =
            ASDVGateway_Client_bindProcessToSdvRpcNetworkInterface(mClient, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
}

TEST_F(SdvGatewayClientTest, FindRpcServerByNameShouldSucceedWhenSessionCallSucceeds) {
    EXPECT_CALL(*mSessionService,
                findRpcServerByName(Eq(FindRpcServerByNameParams{
                                            .sdvVmName = "vm1",
                                            .packageName = "test.package.impl.name",
                                            .serviceBundleName = "TestBundleImpl",
                                            .serviceUnitName = "GrpcServerImpl",
                                    }),
                                    _))
            .WillOnce(DoAll(SetArgPointee<1>(FindRpcServerResult{
                                    .socketAddress = SocketAddress{.host = "1.2.3.4", .port = 8080},
                                    .subjectAlternativeName = "placeholder-san1",
                            }),
                            Return(ScopedAStatus::ok())));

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

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
}

TEST_F(SdvGatewayClientTest,
       FindRpcServerByNameShouldReturnErrorWhenFindRpcServerByNameParamsIsNull) {
    ASDVGateway_SocketAddress_t socketAddress;
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    const auto returnStatusCode =
            ASDVGateway_Client_findRpcServerByName(mClient, /* findRpcServerByNameParams */ nullptr,
                                                   &socketAddress, &rpcCredentials, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "findRpcServerByNameParams is null");
}

TEST_F(SdvGatewayClientTest, FindRpcServerByNameShouldReturnErrorWhenOutSocketAddressIsNull) {
    ASDVGateway_FindRpcServerByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    const auto returnStatusCode =
            ASDVGateway_Client_findRpcServerByName(mClient, &params, /* outSocketAddress */ nullptr,
                                                   &rpcCredentials, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "outSocketAddress is null");
}

TEST_F(SdvGatewayClientTest, FindRpcServerByNameShouldReturnErrorWhenSessionCallFails) {
    EXPECT_CALL(*mSessionService,
                findRpcServerByName(Eq(FindRpcServerByNameParams{
                                            .sdvVmName = "vm1",
                                            .packageName = "test.package.impl.name",
                                            .serviceBundleName = "TestBundleImpl",
                                            .serviceUnitName = "GrpcServerImpl",
                                    }),
                                    _))
            .WillOnce(Return(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                    ASDVGateway_StatusCode_UNAUTHENTICATED, "Mock error")));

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

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_THAT(mStatus.errorMessage, HasSubstr("Mock error"));
}

TEST_F(SdvGatewayClientTest, RegisterRpcServerParamsShouldSucceedWhenSessionCallSucceeds) {
    EXPECT_CALL(*mSessionService,
                registerRpcServer(Eq(RegisterRpcServerParams{
                        .serviceUnitName = "GrpcServerImpl",
                        .unitType =
                                UnitType{
                                        .sdvPackageName = "test.package.interface.name",
                                        .serviceBundleName = "TestBundleInterfaces",
                                        .typeName = "GrpcServerInterface",
                                },
                        .listeningPort = 8080,
                        .serverUnitMetadata =
                                ServerUnitMetadata{
                                        .version = 2,
                                },
                })))
            .WillOnce(Return(ScopedAStatus::ok()));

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

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
}

TEST_F(SdvGatewayClientTest, RegisterRpcServerShouldReturnErrorWhenNoParamsProvided) {
    const auto returnStatusCode =
            ASDVGateway_Client_registerRpcServer(mClient, /* registerRpcServerParams */ nullptr,
                                                 &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "registerRpcServerParams is null");
}

TEST_F(SdvGatewayClientTest, UnregisterRpcServerShouldSucceedWhenSessionCallSucceeds) {
    EXPECT_CALL(*mSessionService, unregisterRpcServer(Eq("GrpcServerImpl")))
            .WillOnce(Return(ScopedAStatus::ok()));

    ASDVGateway_UnregisterRpcServerParams_t params{
            .serviceUnitName = "GrpcServerImpl",
    };
    const auto returnStatusCode =
            ASDVGateway_Client_unregisterRpcServer(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
}

TEST_F(SdvGatewayClientTest, UnregisterRpcServerShouldFailWhenSessionCallFails) {
    EXPECT_CALL(*mSessionService, unregisterRpcServer(Eq("GrpcServerImpl")))
            .WillOnce(Return(ndk::ScopedAStatus::fromExceptionCode(-1)));

    ASDVGateway_UnregisterRpcServerParams_t params{
            .serviceUnitName = "GrpcServerImpl",
    };
    const auto returnStatusCode =
            ASDVGateway_Client_unregisterRpcServer(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_STREQ(mStatus.errorMessage, "Status(-1, EX_SECURITY): ''");
}

TEST_F(SdvGatewayClientTest, UnregisterRpcServerShouldFailWhenParamsIsNullptr) {
    const auto returnStatusCode =
            ASDVGateway_Client_unregisterRpcServer(mClient, nullptr, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "params is null");
}

TEST_F(SdvGatewayClientTest, UnregisterRpcServerShouldFailWhenServiceUnitNameIsEmpty) {
    ASDVGateway_UnregisterRpcServerParams_t params{
            .serviceUnitName = "",
    };
    const auto returnStatusCode =
            ASDVGateway_Client_unregisterRpcServer(mClient, &params, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "serviceUnitName is empty");
}

TEST_F(SdvGatewayClientTest,
       VerifyRpcClientAuthorizationSucceedsWhenInputIsValidAndClientAuthorized) {
    const std::string clientFqinHeader =
            "instance1:com.sdv.oem.user_preferences.UserPreferencesServiceBundle/default";
    const std::string serviceUnitName = "com-android-sdv-user-preferences-view-change-notifier";
    EXPECT_CALL(*mAuthzService,
                isAuthorized(Eq(ServiceFqin{
                                     .sdvVmName = "instance1",
                                     .sdvPackageName = "com.sdv.oem.user_preferences",
                                     .serviceBundleName = "UserPreferencesServiceBundle",
                                     .serviceInstanceName = "default",
                             }),
                             Eq(mOwnServiceIdentity.name), Eq(serviceUnitName), _))
            .WillOnce(DoAll(SetArgPointee<3>(true), Return(ScopedAStatus::ok())));

    const auto returnStatusCode =
            ASDVGateway_Client_verifyRpcClientAuthorization(mClient,
                                                            /*clientSubjectAlternativeName*/
                                                            nullptr,
                                                            /*clientSubjectAlternativeNameSize*/ 0,
                                                            clientFqinHeader.data(),
                                                            clientFqinHeader.size(),
                                                            serviceUnitName.data(),
                                                            serviceUnitName.size(), &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
}

TEST_F(SdvGatewayClientTest,
       VerifyRpcClientAuthorizationDeniesPermissionWhenInputIsValidAndClientNotAuthorized) {
    const std::string clientFqinHeader =
            "instance1:com.sdv.oem.user_preferences.UserPreferencesServiceBundle/default";
    const std::string serviceUnitName = "com-android-sdv-user-preferences-view-change-notifier";
    EXPECT_CALL(*mAuthzService,
                isAuthorized(Eq(ServiceFqin{
                                     .sdvVmName = "instance1",
                                     .sdvPackageName = "com.sdv.oem.user_preferences",
                                     .serviceBundleName = "UserPreferencesServiceBundle",
                                     .serviceInstanceName = "default",
                             }),
                             Eq(mOwnServiceIdentity.name), Eq(serviceUnitName), _))
            .WillOnce(DoAll(SetArgPointee<3>(false), Return(ScopedAStatus::ok())));

    const auto returnStatusCode =
            ASDVGateway_Client_verifyRpcClientAuthorization(mClient,
                                                            /*clientSubjectAlternativeName*/
                                                            nullptr,
                                                            /*clientSubjectAlternativeNameSize*/ 0,
                                                            clientFqinHeader.data(),
                                                            clientFqinHeader.size(),
                                                            serviceUnitName.data(),
                                                            serviceUnitName.size(), &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_PERMISSION_DENIED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_PERMISSION_DENIED);
    ASSERT_STREQ(mStatus.errorMessage, "Not authorized");
}

TEST_F(SdvGatewayClientTest, VerifyRpcClientAuthorizationReturnsErrorWhenAuthzServiceCallFails) {
    const std::string clientFqinHeader =
            "instance1:com.sdv.oem.user_preferences.UserPreferencesServiceBundle/default";
    const std::string serviceUnitName = "com-android-sdv-user-preferences-view-change-notifier";
    EXPECT_CALL(*mAuthzService,
                isAuthorized(Eq(ServiceFqin{
                                     .sdvVmName = "instance1",
                                     .sdvPackageName = "com.sdv.oem.user_preferences",
                                     .serviceBundleName = "UserPreferencesServiceBundle",
                                     .serviceInstanceName = "default",
                             }),
                             Eq(mOwnServiceIdentity.name), Eq(serviceUnitName), _))
            .WillOnce(DoAll(SetArgPointee<3>(false),
                            Return(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                                    ASDVGateway_StatusCode_UNAUTHENTICATED, "Mock error"))));

    const auto returnStatusCode =
            ASDVGateway_Client_verifyRpcClientAuthorization(mClient,
                                                            /*clientSubjectAlternativeName*/
                                                            nullptr,
                                                            /*clientSubjectAlternativeNameSize*/ 0,
                                                            clientFqinHeader.data(),
                                                            clientFqinHeader.size(),
                                                            serviceUnitName.data(),
                                                            serviceUnitName.size(), &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_THAT(mStatus.errorMessage, HasSubstr("Mock error"));
}

TEST_F(SdvGatewayClientTest, SubscribeToPublicationByNameShouldSucceed) {
    const std::vector<ServiceUnitDefinition> services{ServiceUnitDefinition{
            .identity =
                    ServiceIdentity{
                            .name =
                                    ServiceFqin{
                                            .sdvVmName = "vm1",
                                            .sdvPackageName = "test.package.impl.name",
                                            .serviceBundleName = "TestBundleImpl",
                                            .serviceInstanceName = "default",
                                    },
                    },
            .serviceUnitName = "DtPubImpl",
    }};

    EXPECT_CALL(*mServiceDiscoveryAgent,
                fetchServiceUnitsByName(Eq(UnitNameParameters{
                                                .sdvVmName = std::make_optional("vm1"),
                                                .sdvPackageName = "test.package.impl.name",
                                                .serviceBundleName = "TestBundleImpl",
                                                .unitName = "DtPubImpl",
                                        }),
                                        _))
            .WillOnce([services](const UnitNameParameters&,
                                 const std::shared_ptr<IServiceUnitFetchListener>& listener) {
                listener->onServiceUnitFound(services);
                return ScopedAStatus::ok();
            });

    auto mq = std::make_unique<AidlMQ>(kMessageSizeBytes * kMessageCount);
    EXPECT_CALL(*mDataTunnelAgent,
                SubscribeToPublication(Eq(UnitIdentifier{
                                               .service_identity = services[0].identity,
                                               .unit_name = "DtPubImpl",
                                       }),
                                       _))
            .WillOnce([&](const UnitIdentifier&,
                          CommPublicationDescriptor* outPublicationDescriptor) {
                outPublicationDescriptor->publication_id = kPublicationId;
                outPublicationDescriptor->message_size = kMessageSizeBytes;
                outPublicationDescriptor->message_count = kMessageCount;
                outPublicationDescriptor->mq_desc = mq->dupeDesc();
                return ScopedAStatus::ok();
            });

    ASDVGateway_SubscribeToPublicationByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "DtPubImpl",
    };
    ASDVGateway_PublicationMetadata_t publicationMetadata;
    const auto returnStatusCode =
            ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, nullptr,
                                                            SdvGatewayClientTest::
                                                                    SubscriptionNotification,
                                                            nullptr, &publicationMetadata,
                                                            &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");

    ASSERT_EQ(publicationMetadata.publicationId, kPublicationId);
    ASSERT_EQ(publicationMetadata.messageSizeBytes, kMessageSizeBytes);
    ASSERT_EQ(publicationMetadata.messageCount, kMessageCount);

    auto notifications = gCommChannelNotifications.getWithin(50ms);
    ASSERT_EQ(notifications.size(), 1);
    ASSERT_EQ(notifications[0].event,
              CommChannel::Message::SetNotificationStateMessage(kPublicationId, true));
}

TEST_F(SdvGatewayClientTest,
       SubscribeToPublicationByNameShouldNotEnableDtNotificationIfSubscriptionCallbackIsNull) {
    std::vector<ServiceUnitDefinition> services{
            ServiceUnitDefinition{
                    .identity =
                            ServiceIdentity{
                                    .name =
                                            ServiceFqin{
                                                    .sdvVmName = "vm1",
                                                    .sdvPackageName = "test.package",
                                                    .serviceBundleName = "TestBundle",
                                                    .serviceInstanceName = "default",
                                            },
                            },
                    .serviceUnitName = "DtPubImpl",
            },
    };

    EXPECT_CALL(*mServiceDiscoveryAgent,
                fetchServiceUnitsByName(Eq(UnitNameParameters{
                                                .sdvVmName = std::make_optional("vm1"),
                                                .sdvPackageName = "test.package",
                                                .serviceBundleName = "TestBundle",
                                                .unitName = "DtPubImpl",
                                        }),
                                        _))
            .WillOnce([services](const UnitNameParameters&,
                                 const std::shared_ptr<IServiceUnitFetchListener>& listener) {
                listener->onServiceUnitFound(services);
                return ScopedAStatus::ok();
            });

    auto mq = std::make_unique<AidlMQ>(kMessageSizeBytes * kMessageCount);
    EXPECT_CALL(*mDataTunnelAgent,
                SubscribeToPublication(Eq(UnitIdentifier{
                                               .service_identity = services[0].identity,
                                               .unit_name = "DtPubImpl",
                                       }),
                                       _))
            .WillOnce([&](const UnitIdentifier&,
                          CommPublicationDescriptor* outPublicationDescriptor) {
                outPublicationDescriptor->publication_id = kPublicationId;
                outPublicationDescriptor->message_size = kMessageSizeBytes;
                outPublicationDescriptor->message_count = kMessageCount;
                outPublicationDescriptor->mq_desc = mq->dupeDesc();
                return ScopedAStatus::ok();
            });

    ASDVGateway_SubscribeToPublicationByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "DtPubImpl",
    };
    ASDVGateway_PublicationMetadata_t publicationMetadata;
    auto returnStatusCode =
            ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, nullptr,
                                                            /*notificationCallback*/ nullptr,
                                                            /*notificationCallbackUserData*/
                                                            nullptr, &publicationMetadata,
                                                            &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");

    ASSERT_EQ(publicationMetadata.publicationId, kPublicationId);
    ASSERT_EQ(publicationMetadata.messageSizeBytes, kMessageSizeBytes);
    ASSERT_EQ(publicationMetadata.messageCount, kMessageCount);

    ASSERT_TRUE(gCommChannelNotifications.getWithin(5ms).empty());
}

TEST_F(SdvGatewayClientTest,
       SettingNotificationCallbackTogglesDtNotificationDependingOnCallbackNullness) {
    std::vector<ServiceUnitDefinition> services{ServiceUnitDefinition{
            .identity =
                    ServiceIdentity{
                            .name =
                                    ServiceFqin{
                                            .sdvVmName = "vm1",
                                            .sdvPackageName = "test.package.impl.name",
                                            .serviceBundleName = "TestBundleImpl",
                                            .serviceInstanceName = "default",
                                    },
                    },
            .serviceUnitName = "GrpcServerImpl",
    }};

    EXPECT_CALL(*mServiceDiscoveryAgent,
                fetchServiceUnitsByName(Eq(UnitNameParameters{
                                                .sdvVmName = "vm1",
                                                .sdvPackageName = "test.package."
                                                                  "impl.name",
                                                .serviceBundleName = "TestBundleImp"
                                                                     "l",
                                                .unitName = "GrpcServerImp"
                                                            "l",
                                        }),
                                        _))
            .WillOnce([services](const UnitNameParameters&,
                                 const std::shared_ptr<IServiceUnitFetchListener>& listener) {
                listener->onServiceUnitFound(services);
                return ScopedAStatus::ok();
            });

    auto mq = std::make_unique<AidlMQ>(kMessageSizeBytes * kMessageCount);
    EXPECT_CALL(*mDataTunnelAgent,
                SubscribeToPublication(Eq(UnitIdentifier{
                                               .service_identity = services[0].identity,
                                               .unit_name = "GrpcServerImpl",
                                       }),
                                       _))
            .WillOnce([&](const UnitIdentifier&,
                          CommPublicationDescriptor* outPublicationDescriptor) {
                outPublicationDescriptor->publication_id = kPublicationId;
                outPublicationDescriptor->message_size = kMessageSizeBytes;
                outPublicationDescriptor->message_count = kMessageCount;
                outPublicationDescriptor->mq_desc = mq->dupeDesc();
                return ScopedAStatus::ok();
            });

    ASDVGateway_SubscribeToPublicationByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    ASDVGateway_PublicationMetadata_t publicationMetadata;
    auto returnStatusCode =
            ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, nullptr,
                                                            /*notificationCallback*/ nullptr,
                                                            /*notificationCallbackUserData*/
                                                            nullptr, &publicationMetadata,
                                                            &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");

    returnStatusCode = ASDVGateway_Client_setNotificationCallbackForPublicationId(
            mClient, kPublicationId, SdvGatewayClientTest::SubscriptionNotification,
            /*notificationCallbackUserData*/
            nullptr, &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    auto notifications = gCommChannelNotifications.getWithin(50ms);
    ASSERT_EQ(notifications.size(), 1);
    ASSERT_EQ(notifications[0].event,
              CommChannel::Message::SetNotificationStateMessage(kPublicationId, true));

    returnStatusCode = ASDVGateway_Client_setNotificationCallbackForPublicationId(
            mClient, kPublicationId,
            /*notificationCallback*/ nullptr,
            /*notificationCallbackUserData*/
            nullptr, &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    notifications = gCommChannelNotifications.getWithin(50ms);
    ASSERT_EQ(notifications.size(), 1);
    ASSERT_EQ(notifications[0].event,
              CommChannel::Message::SetNotificationStateMessage(kPublicationId, false));
}

TEST_F(SdvGatewayClientTest,
       SubscribeToPublicationByNameShouldReceiveNotificationInstantlyWhenNoOptionsAreSet) {
    std::vector<ServiceUnitDefinition> services{ServiceUnitDefinition{
            .identity =
                    ServiceIdentity{
                            .name =
                                    ServiceFqin{
                                            .sdvVmName = "vm1",
                                            .sdvPackageName = "test.package.impl.name",
                                            .serviceBundleName = "TestBundleImpl",
                                            .serviceInstanceName = "default",
                                    },
                    },
            .serviceUnitName = "GrpcServerImpl",
    }};

    EXPECT_CALL(*mServiceDiscoveryAgent,
                fetchServiceUnitsByName(Eq(UnitNameParameters{
                                                .sdvVmName = "vm1",
                                                .sdvPackageName = "test.package."
                                                                  "impl.name",
                                                .serviceBundleName = "TestBundleImp"
                                                                     "l",
                                                .unitName = "GrpcServerImp"
                                                            "l",
                                        }),
                                        _))
            .WillOnce([services](const UnitNameParameters&,
                                 const std::shared_ptr<IServiceUnitFetchListener>& listener) {
                listener->onServiceUnitFound(services);
                return ScopedAStatus::ok();
            });

    auto mq = std::make_unique<AidlMQ>(kMessageSizeBytes * kMessageCount);
    EXPECT_CALL(*mDataTunnelAgent,
                SubscribeToPublication(Eq(UnitIdentifier{
                                               .service_identity = services[0].identity,
                                               .unit_name = "GrpcServerImpl",
                                       }),
                                       _))
            .WillOnce([&](const UnitIdentifier&,
                          CommPublicationDescriptor* outPublicationDescriptor) {
                outPublicationDescriptor->publication_id = kPublicationId;
                outPublicationDescriptor->message_size = kMessageSizeBytes;
                outPublicationDescriptor->message_count = kMessageCount;
                outPublicationDescriptor->mq_desc = mq->dupeDesc();
                return ScopedAStatus::ok();
            });

    ASDVGateway_SubscribeToPublicationByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    ASDVGateway_PublicationMetadata_t publicationMetadata;
    const auto returnStatusCode =
            ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, nullptr,
                                                            SdvGatewayClientTest::
                                                                    SubscriptionNotification,
                                                            nullptr, &publicationMetadata,
                                                            &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");

    ASSERT_EQ(publicationMetadata.publicationId, kPublicationId);
    ASSERT_EQ(publicationMetadata.messageSizeBytes, kMessageSizeBytes);
    ASSERT_EQ(publicationMetadata.messageCount, kMessageCount);

    mCommChannel->SendMessage(CommChannel::Message::DataAvailableMessage(kPublicationId, 1));
    ASSERT_EQ(gSubscriptionNotifications.getWithin(50ms).size(), 1);
    mCommChannel->SendMessage(CommChannel::Message::DataAvailableMessage(kPublicationId, 1));
    ASSERT_EQ(gSubscriptionNotifications.getWithin(50ms).size(), 1);
    mCommChannel->SendMessage(
            CommChannel::Message::ExceptionMessage(kPublicationId,
                                                   CommChannel::Message::ExceptionType::
                                                           Exception_TopicDestroyed));
    ASSERT_EQ(gSubscriptionNotifications.getWithin(50ms).size(), 1);
}

TEST_F(SdvGatewayClientTest,
       SubscribeToPublicationByNameShouldReceive2ndNotificationWithDelayIntervalOfMinInterval) {
    std::vector<ServiceUnitDefinition> services{ServiceUnitDefinition{
            .identity =
                    ServiceIdentity{
                            .name =
                                    ServiceFqin{
                                            .sdvVmName = "vm1",
                                            .sdvPackageName = "test.package.impl.name",
                                            .serviceBundleName = "TestBundleImpl",
                                            .serviceInstanceName = "default",
                                    },
                    },
            .serviceUnitName = "GrpcServerImpl",
    }};

    EXPECT_CALL(*mServiceDiscoveryAgent,
                fetchServiceUnitsByName(Eq(UnitNameParameters{
                                                .sdvVmName = "vm1",
                                                .sdvPackageName = "test.package."
                                                                  "impl.name",
                                                .serviceBundleName = "TestBundleImp"
                                                                     "l",
                                                .unitName = "GrpcServerImp"
                                                            "l",
                                        }),
                                        _))
            .WillOnce([services](const UnitNameParameters&,
                                 const std::shared_ptr<IServiceUnitFetchListener>& listener) {
                listener->onServiceUnitFound(services);
                return ScopedAStatus::ok();
            });

    auto mq = std::make_unique<AidlMQ>(kMessageSizeBytes * kMessageCount);
    EXPECT_CALL(*mDataTunnelAgent,
                SubscribeToPublication(Eq(UnitIdentifier{
                                               .service_identity = services[0].identity,
                                               .unit_name = "GrpcServerImpl",
                                       }),
                                       _))
            .WillOnce([&](const UnitIdentifier&,
                          CommPublicationDescriptor* outPublicationDescriptor) {
                outPublicationDescriptor->publication_id = kPublicationId;
                outPublicationDescriptor->message_size = kMessageSizeBytes;
                outPublicationDescriptor->message_count = kMessageCount;
                outPublicationDescriptor->mq_desc = mq->dupeDesc();
                return ScopedAStatus::ok();
            });

    ASDVGateway_SubscribeToPublicationByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    ASDVGateway_PublicationMetadata_t publicationMetadata;
    ASDVGateway_Subscriber_Options_t options{
            .flags = 0,
            .minIntervalMs = 60,
    };
    const auto returnStatusCode =
            ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, &options,
                                                            SdvGatewayClientTest::
                                                                    SubscriptionNotification,
                                                            nullptr, &publicationMetadata,
                                                            &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_EQ(publicationMetadata.publicationId, kPublicationId);
    ASSERT_EQ(publicationMetadata.messageSizeBytes, kMessageSizeBytes);
    ASSERT_EQ(publicationMetadata.messageCount, kMessageCount);

    mCommChannel->SendMessage(CommChannel::Message::DataAvailableMessage(kPublicationId, 1));
    auto notifications = gSubscriptionNotifications.getWithin(30ms);
    ASSERT_EQ(notifications.size(), 1);
    mCommChannel->SendMessage(CommChannel::Message::DataAvailableMessage(kPublicationId, 1));
    notifications = gSubscriptionNotifications.getWithin(90ms);
    ASSERT_EQ(notifications.size(), 1);
}

TEST_F(SdvGatewayClientTest,
       SubscribeToPublicationByNameShouldInstantlyNotifyAfterMinIntervalExited) {
    std::vector<ServiceUnitDefinition> services{ServiceUnitDefinition{
            .identity =
                    ServiceIdentity{
                            .name =
                                    ServiceFqin{
                                            .sdvVmName = "vm1",
                                            .sdvPackageName = "test.package.impl.name",
                                            .serviceBundleName = "TestBundleImpl",
                                            .serviceInstanceName = "default",
                                    },
                    },
            .serviceUnitName = "GrpcServerImpl",
    }};

    EXPECT_CALL(*mServiceDiscoveryAgent,
                fetchServiceUnitsByName(Eq(UnitNameParameters{
                                                .sdvVmName = "vm1",
                                                .sdvPackageName = "test.package."
                                                                  "impl.name",
                                                .serviceBundleName = "TestBundleImp"
                                                                     "l",
                                                .unitName = "GrpcServerImp"
                                                            "l",
                                        }),
                                        _))
            .WillOnce([services](const UnitNameParameters&,
                                 const std::shared_ptr<IServiceUnitFetchListener>& listener) {
                listener->onServiceUnitFound(services);
                return ScopedAStatus::ok();
            });

    auto mq = std::make_unique<AidlMQ>(kMessageSizeBytes * kMessageCount);
    EXPECT_CALL(*mDataTunnelAgent,
                SubscribeToPublication(Eq(UnitIdentifier{
                                               .service_identity = services[0].identity,
                                               .unit_name = "GrpcServerImpl",
                                       }),
                                       _))
            .WillOnce([&](const UnitIdentifier&,
                          CommPublicationDescriptor* outPublicationDescriptor) {
                outPublicationDescriptor->publication_id = kPublicationId;
                outPublicationDescriptor->message_size = kMessageSizeBytes;
                outPublicationDescriptor->message_count = kMessageCount;
                outPublicationDescriptor->mq_desc = mq->dupeDesc();
                return ScopedAStatus::ok();
            });

    ASDVGateway_SubscribeToPublicationByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    ASDVGateway_PublicationMetadata_t publicationMetadata;
    ASDVGateway_Subscriber_Options_t options{
            .flags = 0,
            .minIntervalMs = 60,
    };
    const auto returnStatusCode =
            ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, &options,
                                                            SdvGatewayClientTest::
                                                                    SubscriptionNotification,
                                                            nullptr, &publicationMetadata,
                                                            &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_EQ(publicationMetadata.publicationId, kPublicationId);
    ASSERT_EQ(publicationMetadata.messageSizeBytes, kMessageSizeBytes);
    ASSERT_EQ(publicationMetadata.messageCount, kMessageCount);

    // At dt = 0ms:
    // - Notify kPublicationId (minIntervalMs=60, instant).
    // At dt = 0ms (timeout at max wait time of 30ms):
    // - Received notification for kPublicationId.
    // At dt = 90ms (timeout at max wait time of 30 + 90 = 120ms):
    // - No notification received.
    // - Notify kPublicationId (minIntervalMs=60). Delayed to dt=60.
    // At dt = 90ms (max wait time is 30 + 100 + 30 = 160ms):
    // - Received notification for kPublicationId.
    mCommChannel->SendMessage(CommChannel::Message::DataAvailableMessage(kPublicationId, 1));
    auto notifications = gSubscriptionNotifications.getWithin(30ms);
    ASSERT_EQ(notifications.size(), 1);
    notifications = gSubscriptionNotifications.getWithin(90ms);
    ASSERT_EQ(notifications.size(), 0);
    // After a long delay (dt=90) the notification should be instantly sent
    mCommChannel->SendMessage(CommChannel::Message::DataAvailableMessage(kPublicationId, 1));
    notifications = gSubscriptionNotifications.getWithin(30ms);
    ASSERT_EQ(notifications.size(), 1);
}

TEST_F(SdvGatewayClientTest,
       SubscribeToPublicationByNameShouldReceiveNotificationWithDelayIntervalOfMinIntervalOfEachSubscription) {
    std::vector<ServiceUnitDefinition> services{ServiceUnitDefinition{
            .identity =
                    ServiceIdentity{
                            .name =
                                    ServiceFqin{
                                            .sdvVmName = "vm1",
                                            .sdvPackageName = "test.package.impl.name",
                                            .serviceBundleName = "TestBundleImpl",
                                            .serviceInstanceName = "default",
                                    },
                    },
            .serviceUnitName = "GrpcServerImpl",
    }};

    EXPECT_CALL(*mServiceDiscoveryAgent,
                fetchServiceUnitsByName(Eq(UnitNameParameters{
                                                .sdvVmName = "vm1",
                                                .sdvPackageName = "test.package."
                                                                  "impl.name",
                                                .serviceBundleName = "TestBundleImp"
                                                                     "l",
                                                .unitName = "GrpcServerImp"
                                                            "l",
                                        }),
                                        _))
            .Times(2)
            .WillRepeatedly([services](const UnitNameParameters&,
                                       const std::shared_ptr<IServiceUnitFetchListener>& listener) {
                listener->onServiceUnitFound(services);
                return ScopedAStatus::ok();
            });

    auto mq1 = std::make_unique<AidlMQ>(kMessageSizeBytes * kMessageCount);
    auto mq2 = std::make_unique<AidlMQ>(kMessageSizeBytes * kMessageCount);
    bool firstCall = true;
    EXPECT_CALL(*mDataTunnelAgent,
                SubscribeToPublication(Eq(UnitIdentifier{
                                               .service_identity = services[0].identity,
                                               .unit_name = "GrpcServerImpl",
                                       }),
                                       _))
            .Times(2)
            .WillRepeatedly([&](const UnitIdentifier&,
                                CommPublicationDescriptor* outPublicationDescriptor) {
                if (firstCall) {
                    outPublicationDescriptor->publication_id = kPublicationId;
                    outPublicationDescriptor->mq_desc = mq1->dupeDesc();
                    firstCall = false;
                } else {
                    outPublicationDescriptor->publication_id = kPublicationTwoId;
                    outPublicationDescriptor->mq_desc = mq2->dupeDesc();
                }
                outPublicationDescriptor->message_size = kMessageSizeBytes;
                outPublicationDescriptor->message_count = kMessageCount;
                return ScopedAStatus::ok();
            });

    ASDVGateway_SubscribeToPublicationByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    ASDVGateway_PublicationMetadata_t publicationMetadata;
    ASDVGateway_Subscriber_Options_t options{
            .flags = 0,
            .minIntervalMs = 60,
    };
    auto returnStatusCode =
            ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, &options,
                                                            SdvGatewayClientTest::
                                                                    SubscriptionNotification,
                                                            nullptr, &publicationMetadata,
                                                            &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_EQ(publicationMetadata.publicationId, kPublicationId);
    ASSERT_EQ(publicationMetadata.messageSizeBytes, kMessageSizeBytes);
    ASSERT_EQ(publicationMetadata.messageCount, kMessageCount);

    options.minIntervalMs = 70;
    returnStatusCode =
            ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, &options,
                                                            SdvGatewayClientTest::
                                                                    SubscriptionNotification,
                                                            nullptr, &publicationMetadata,
                                                            &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_EQ(publicationMetadata.publicationId, kPublicationTwoId);
    ASSERT_EQ(publicationMetadata.messageSizeBytes, kMessageSizeBytes);
    ASSERT_EQ(publicationMetadata.messageCount, kMessageCount);

    // At dt = 0ms:
    // - Notify kPublicationTwoId (minIntervalMs=70, instant).
    // - Notify kPublicationId (minIntervalMs=60, instant).
    // At dt = 0ms (timeout at max wait time of 30ms):
    // - 2 notifications received for kPublicationId and kPublicationTwoId.
    // - Notify kPublicationTwoId (minIntervalMs=70).
    // At dt = 30ms (timeout at max wait time of 30 + 30 = 60ms):
    // - No notification received.
    // - Notify kPublicationId (minIntervalMs=60). Delayed to dt=60.
    // - Notify kPublicationTwoId (minIntervalMs=70). Delayed to dt=70.
    // At dt = 60ms (max wait time is 30 + 30 + 100 = 160ms):
    // - Received notification for kPublicationId.
    // At dt = 70ms (max wait time is 30 + 30 + 100 + 100 = 260ms):
    // - Received notification for kPublicationTwoId.
    mCommChannel->SendMessage(CommChannel::Message::DataAvailableMessage(kPublicationTwoId, 1));
    mCommChannel->SendMessage(CommChannel::Message::DataAvailableMessage(kPublicationId, 1));
    auto notifications = gSubscriptionNotifications.getWithin(30ms, 2);
    ASSERT_EQ(notifications.size(), 2);
    mCommChannel->SendMessage(CommChannel::Message::DataAvailableMessage(kPublicationTwoId, 1));
    notifications = gSubscriptionNotifications.getWithin(30ms);
    ASSERT_EQ(notifications.size(), 0);
    mCommChannel->SendMessage(CommChannel::Message::DataAvailableMessage(kPublicationId, 1));
    mCommChannel->SendMessage(CommChannel::Message::DataAvailableMessage(kPublicationTwoId, 1));
    notifications = gSubscriptionNotifications.getWithin(100ms);
    ASSERT_EQ(notifications.size(), 1);
    ASSERT_EQ(notifications[0].event.publication.publicationId, kPublicationId);
    notifications = gSubscriptionNotifications.getWithin(100ms);
    ASSERT_EQ(notifications.size(), 1);
    ASSERT_EQ(notifications[0].event.publication.publicationId, kPublicationTwoId);
}

TEST_F(SdvGatewayClientTest,
       SubscribeToPublicationByNameShouldReceiveBothInstantAndNotificationWithDelayIntervalOfMinInterval) {
    std::vector<ServiceUnitDefinition> services{ServiceUnitDefinition{
            .identity =
                    ServiceIdentity{
                            .name =
                                    ServiceFqin{
                                            .sdvVmName = "vm1",
                                            .sdvPackageName = "test.package.impl.name",
                                            .serviceBundleName = "TestBundleImpl",
                                            .serviceInstanceName = "default",
                                    },
                    },
            .serviceUnitName = "GrpcServerImpl",
    }};

    EXPECT_CALL(*mServiceDiscoveryAgent,
                fetchServiceUnitsByName(Eq(UnitNameParameters{
                                                .sdvVmName = "vm1",
                                                .sdvPackageName = "test.package."
                                                                  "impl.name",
                                                .serviceBundleName = "TestBundleImp"
                                                                     "l",
                                                .unitName = "GrpcServerImp"
                                                            "l",
                                        }),
                                        _))
            .Times(2)
            .WillRepeatedly([services](const UnitNameParameters&,
                                       const std::shared_ptr<IServiceUnitFetchListener>& listener) {
                listener->onServiceUnitFound(services);
                return ScopedAStatus::ok();
            });

    auto mq1 = std::make_unique<AidlMQ>(kMessageSizeBytes * kMessageCount);
    auto mq2 = std::make_unique<AidlMQ>(kMessageSizeBytes * kMessageCount);
    bool firstCall = true;
    EXPECT_CALL(*mDataTunnelAgent,
                SubscribeToPublication(Eq(UnitIdentifier{
                                               .service_identity = services[0].identity,
                                               .unit_name = "GrpcServerImpl",
                                       }),
                                       _))
            .Times(2)
            .WillRepeatedly([&](const UnitIdentifier&,
                                CommPublicationDescriptor* outPublicationDescriptor) {
                if (firstCall) {
                    outPublicationDescriptor->publication_id = kPublicationId;
                    outPublicationDescriptor->mq_desc = mq1->dupeDesc();
                    firstCall = false;
                } else {
                    outPublicationDescriptor->publication_id = kPublicationTwoId;
                    outPublicationDescriptor->mq_desc = mq2->dupeDesc();
                }
                outPublicationDescriptor->message_size = kMessageSizeBytes;
                outPublicationDescriptor->message_count = kMessageCount;
                return ScopedAStatus::ok();
            });

    ASDVGateway_SubscribeToPublicationByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    ASDVGateway_PublicationMetadata_t publicationMetadata;
    ASDVGateway_Subscriber_Options_t options{
            .flags = 0,
            .minIntervalMs = 0,
    };
    auto returnStatusCode =
            ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, &options,
                                                            SdvGatewayClientTest::
                                                                    SubscriptionNotification,
                                                            nullptr, &publicationMetadata,
                                                            &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_EQ(publicationMetadata.publicationId, kPublicationId);
    ASSERT_EQ(publicationMetadata.messageSizeBytes, kMessageSizeBytes);
    ASSERT_EQ(publicationMetadata.messageCount, kMessageCount);

    options.minIntervalMs = 60;
    returnStatusCode =
            ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, &options,
                                                            SdvGatewayClientTest::
                                                                    SubscriptionNotification,
                                                            nullptr, &publicationMetadata,
                                                            &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_EQ(publicationMetadata.publicationId, kPublicationTwoId);
    ASSERT_EQ(publicationMetadata.messageSizeBytes, kMessageSizeBytes);
    ASSERT_EQ(publicationMetadata.messageCount, kMessageCount);

    // At dt = 0ms:
    // - Notify kPublicationTwoId (minIntervalMs=60, instant).
    // At dt = 0ms (max wait time of 30ms):
    // - Received notification for kPublicationTwoId.
    // - Notify kPublicationId (instant).
    // - Notify kPublicationTwoId (minIntervalMs=60).
    // At dt = 0ms (max wait time of 30 + 30 = 60ms):
    // - Received notification for kPublicationId.
    // Af dt = 60ms (max wait time is 30 + 30 + 100 = 160ms):
    // - Received notification for kPublicationTwoId.
    mCommChannel->SendMessage(CommChannel::Message::DataAvailableMessage(kPublicationTwoId, 1));
    auto notifications = gSubscriptionNotifications.getWithin(30ms);
    ASSERT_EQ(notifications.size(), 1);
    ASSERT_EQ(notifications[0].event.publication.publicationId, kPublicationTwoId);
    mCommChannel->SendMessage(CommChannel::Message::DataAvailableMessage(kPublicationId, 1));
    mCommChannel->SendMessage(CommChannel::Message::DataAvailableMessage(kPublicationTwoId, 1));
    notifications = gSubscriptionNotifications.getWithin(30ms);
    ASSERT_EQ(notifications.size(), 1);
    ASSERT_EQ(notifications[0].event.publication.publicationId, kPublicationId);
    notifications = gSubscriptionNotifications.getWithin(100ms);
    ASSERT_EQ(notifications.size(), 1);
    ASSERT_EQ(notifications[0].event.publication.publicationId, kPublicationTwoId);
}

TEST_F(SdvGatewayClientTest, SubscribeToPublicationByNameShouldReturnErrorWhenParamsIsNull) {
    ASDVGateway_PublicationMetadata_t publicationMetadata;
    ASDVGateway_Subscriber_Options_t options{
            .flags = 0,
            .minIntervalMs = 15,
    };
    auto returnStatusCode =
            ASDVGateway_Client_subscribeToPublicationByName(mClient,
                                                            /*subscribeToPublicationByNameParams*/
                                                            nullptr, &options,
                                                            SdvGatewayClientTest::
                                                                    SubscriptionNotification,
                                                            nullptr, &publicationMetadata,
                                                            &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "subscribeToPublicationByNameParams is null");
}

TEST_F(SdvGatewayClientTest, SubscribeToPublicationByNameShouldReturnErrorWhenMetadataIsNull) {
    ASDVGateway_SubscribeToPublicationByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    ASDVGateway_Subscriber_Options_t options{
            .flags = 0,
            .minIntervalMs = 15,
    };
    auto returnStatusCode =
            ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, &options,
                                                            SdvGatewayClientTest::
                                                                    SubscriptionNotification,
                                                            nullptr,
                                                            /* outPublicationMetadata */ nullptr,
                                                            &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "outPublicationMetadata is null");
}
TEST_F(SdvGatewayClientTest, SubscribeToPublicationByNameShouldReturnErrorWhenUnderlyingCallFails) {
    EXPECT_CALL(*mServiceDiscoveryAgent, fetchServiceUnitsByName(_, _))
            .WillOnce(Return(ByMove(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                    ASDVGateway_StatusCode_UNAUTHENTICATED, "Mock error"))));

    ASDVGateway_SubscribeToPublicationByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    ASDVGateway_PublicationMetadata_t publicationMetadata;
    ASDVGateway_Subscriber_Options_t options{
            .flags = 0,
            .minIntervalMs = 0,
    };
    auto returnStatusCode =
            ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, &options,
                                                            SdvGatewayClientTest::
                                                                    SubscriptionNotification,
                                                            nullptr, &publicationMetadata,
                                                            &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_THAT(mStatus.errorMessage, HasSubstr("Mock error"));
}

TEST_F(SdvGatewayClientTest, UnsubscribeFromPublicationShouldFailWhenNotSubscribed) {
    const auto returnStatusCode =
            ASDVGateway_Client_unsubscribeFromPublication(mClient, kPublicationId, &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_NOT_FOUND);
}

TEST_F(SdvGatewayClientTest,
       UnsubscribeFromPublicationShouldPreventNotificationsAndCloseOrDestroyPublication) {
    std::vector<ServiceUnitDefinition> services{ServiceUnitDefinition{
            .identity =
                    ServiceIdentity{
                            .name =
                                    ServiceFqin{
                                            .sdvVmName = "vm1",
                                            .sdvPackageName = "test.package.impl.name",
                                            .serviceBundleName = "TestBundleImpl",
                                            .serviceInstanceName = "default",
                                    },
                    },
            .serviceUnitName = "GrpcServerImpl",
    }};

    EXPECT_CALL(*mServiceDiscoveryAgent,
                fetchServiceUnitsByName(Eq(UnitNameParameters{
                                                .sdvVmName = "vm1",
                                                .sdvPackageName = "test.package."
                                                                  "impl.name",
                                                .serviceBundleName = "TestBundleImp"
                                                                     "l",
                                                .unitName = "GrpcServerImp"
                                                            "l",
                                        }),
                                        _))
            .WillOnce([services](const UnitNameParameters&,
                                 const std::shared_ptr<IServiceUnitFetchListener>& listener) {
                listener->onServiceUnitFound(services);
                return ScopedAStatus::ok();
            });

    auto mq = std::make_unique<AidlMQ>(kMessageSizeBytes * kMessageCount);
    EXPECT_CALL(*mDataTunnelAgent,
                SubscribeToPublication(Eq(UnitIdentifier{
                                               .service_identity = services[0].identity,
                                               .unit_name = "GrpcServerImpl",
                                       }),
                                       _))
            .WillOnce([&](const UnitIdentifier&,
                          CommPublicationDescriptor* outPublicationDescriptor) {
                outPublicationDescriptor->publication_id = kPublicationId;
                outPublicationDescriptor->message_size = kMessageSizeBytes;
                outPublicationDescriptor->message_count = kMessageCount;
                outPublicationDescriptor->mq_desc = mq->dupeDesc();
                return ScopedAStatus::ok();
            });

    ASDVGateway_SubscribeToPublicationByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    ASDVGateway_PublicationMetadata_t publicationMetadata;
    auto returnStatusCode =
            ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, nullptr,
                                                            SdvGatewayClientTest::
                                                                    SubscriptionNotification,
                                                            nullptr, &publicationMetadata,
                                                            &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(publicationMetadata.publicationId, kPublicationId);

    EXPECT_CALL(*mDataTunnelAgent, UnsubscribeFromPublication(kPublicationId))
            .WillOnce(Return(ScopedAStatus::ok()));
    returnStatusCode =
            ASDVGateway_Client_unsubscribeFromPublication(mClient, kPublicationId, &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);

    mCommChannel->SendMessage(CommChannel::Message::DataAvailableMessage(kPublicationId, 1));
    ASSERT_TRUE(gSubscriptionNotifications.getWithin(4ms).empty());
    mCommChannel->SendMessage(CommChannel::Message::DataAvailableMessage(kPublicationId, 1));
    ASSERT_TRUE(gSubscriptionNotifications.getWithin(4ms).empty());
    mCommChannel->SendMessage(
            CommChannel::Message::ExceptionMessage(kPublicationId,
                                                   CommChannel::Message::ExceptionType::
                                                           Exception_TopicDestroyed));
    ASSERT_TRUE(gSubscriptionNotifications.getWithin(4ms).empty());
}

TEST_F(SdvGatewayClientTest, UnsubscribeFromPublicationShouldFailWhenCalledASecondTime) {
    std::vector<ServiceUnitDefinition> services{ServiceUnitDefinition{
            .identity =
                    ServiceIdentity{
                            .name =
                                    ServiceFqin{
                                            .sdvVmName = "vm1",
                                            .sdvPackageName = "test.package.impl.name",
                                            .serviceBundleName = "TestBundleImpl",
                                            .serviceInstanceName = "default",
                                    },
                    },
            .serviceUnitName = "GrpcServerImpl",
    }};

    EXPECT_CALL(*mServiceDiscoveryAgent,
                fetchServiceUnitsByName(Eq(UnitNameParameters{
                                                .sdvVmName = "vm1",
                                                .sdvPackageName = "test.package."
                                                                  "impl.name",
                                                .serviceBundleName = "TestBundleImp"
                                                                     "l",
                                                .unitName = "GrpcServerImp"
                                                            "l",
                                        }),
                                        _))
            .WillOnce([services](const UnitNameParameters&,
                                 const std::shared_ptr<IServiceUnitFetchListener>& listener) {
                listener->onServiceUnitFound(services);
                return ScopedAStatus::ok();
            });

    auto mq = std::make_unique<AidlMQ>(kMessageSizeBytes * kMessageCount);
    EXPECT_CALL(*mDataTunnelAgent,
                SubscribeToPublication(Eq(UnitIdentifier{
                                               .service_identity = services[0].identity,
                                               .unit_name = "GrpcServerImpl",
                                       }),
                                       _))
            .WillOnce([&](const UnitIdentifier&,
                          CommPublicationDescriptor* outPublicationDescriptor) {
                outPublicationDescriptor->publication_id = kPublicationId;
                outPublicationDescriptor->message_size = kMessageSizeBytes;
                outPublicationDescriptor->message_count = kMessageCount;
                outPublicationDescriptor->mq_desc = mq->dupeDesc();
                return ScopedAStatus::ok();
            });

    ASDVGateway_SubscribeToPublicationByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    ASDVGateway_PublicationMetadata_t publicationMetadata;
    auto returnStatusCode =
            ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, nullptr,
                                                            SdvGatewayClientTest::
                                                                    SubscriptionNotification,
                                                            nullptr, &publicationMetadata,
                                                            &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(publicationMetadata.publicationId, kPublicationId);

    EXPECT_CALL(*mDataTunnelAgent, UnsubscribeFromPublication(kPublicationId))
            .WillOnce(Return(ScopedAStatus::ok()));
    returnStatusCode =
            ASDVGateway_Client_unsubscribeFromPublication(mClient, kPublicationId, &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);

    returnStatusCode =
            ASDVGateway_Client_unsubscribeFromPublication(mClient, kPublicationId, &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_NOT_FOUND);
}

TEST_F(SdvGatewayClientTest, CreatePublicationShouldSuccessWhenCommStackSucceed) {
    RegistrationToken serviceToken;
    serviceToken.identity = mOwnServiceIdentity;
    EXPECT_CALL(*mServiceRegistrationAgent,
                registerServiceUnit(Eq("mirror-position-adjust-impl-1"), _, _, _, _))
            .WillOnce(DoAll(SetArgPointee<4>(serviceToken), Return(ScopedAStatus::ok())));
    constexpr int32_t kPublicationId = 123456;
    std::unique_ptr<AidlMQ> createdMq;
    EXPECT_CALL(*mDataTunnelAgent, RegisterPublication(Eq(serviceToken), _, _))
            .WillOnce([&createdMq](const RegistrationToken&, const AidlMQDescriptor& mqDescriptor,
                                   CommPublicationDescriptor* outPublicationDescriptor) {
                outPublicationDescriptor->publication_id = kPublicationId;
                createdMq = std::make_unique<AidlMQ>(mqDescriptor, /*resetPointers*/ false);
                return ScopedAStatus::ok();
            });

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
    auto returnStatus = ASDVGateway_Client_createPublication(mClient, &params, &metadata, nullptr);

    ASSERT_EQ(returnStatus, ASDVGateway_StatusCode_OK);
    ASSERT_NE(createdMq, nullptr);
    ASSERT_EQ(createdMq->getQuantumCount(), 1024 /* =64x16 */);
}

TEST_F(SdvGatewayClientTest, CreatePublicationShouldReturnErrorWhenParamsIsNull) {
    ASDVGateway_PublicationMetadata_t metadata;
    auto returnStatus = ASDVGateway_Client_createPublication(mClient, /* params */ nullptr,
                                                             &metadata, &mStatus);

    ASSERT_EQ(returnStatus, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "createPublicationParams is null");
}

TEST_F(SdvGatewayClientTest, CreatePublicationShouldReturnErrorWhenOutMetadataIsNull) {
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
    auto returnStatus = ASDVGateway_Client_createPublication(mClient, &params,
                                                             /* outMetadata */ nullptr, &mStatus);

    ASSERT_EQ(returnStatus, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "outPublicationMetadata is null");
}

TEST_F(SdvGatewayClientTest, CreatePublicationShouldReturnFailureWhenFailedToRegisterServiceUnit) {
    RegistrationToken serviceToken;
    serviceToken.identity = mOwnServiceIdentity;
    EXPECT_CALL(*mServiceRegistrationAgent,
                registerServiceUnit(Eq("mirror-position-adjust-impl-1"), _, _, _, _))
            .WillOnce(Return(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                    ASDVGateway_StatusCode_UNAUTHENTICATED, "Mock error")));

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
    auto returnStatus = ASDVGateway_Client_createPublication(mClient, &params, &metadata, &mStatus);

    ASSERT_EQ(returnStatus, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_THAT(mStatus.errorMessage, HasSubstr("Mock error"));
}

TEST_F(SdvGatewayClientTest, CreatePublicationShouldReturnErrorWhenFailedToRegisterPublication) {
    RegistrationToken serviceToken;
    serviceToken.identity = mOwnServiceIdentity;
    EXPECT_CALL(*mServiceRegistrationAgent,
                registerServiceUnit(Eq("mirror-position-adjust-impl-1"), _, _, _, _))
            .WillOnce(DoAll(SetArgPointee<4>(serviceToken), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mDataTunnelAgent, RegisterPublication(Eq(serviceToken), _, _))
            .WillOnce(Return(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                    ASDVGateway_StatusCode_UNAUTHENTICATED, "Mock error")));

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
    auto returnStatus = ASDVGateway_Client_createPublication(mClient, &params, &metadata, &mStatus);

    ASSERT_EQ(returnStatus, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_THAT(mStatus.errorMessage, HasSubstr("Mock error"));
}

TEST_F(SdvGatewayClientTest, DestroyPublicationShouldSuccessWhenCommStackSucceed) {
    RegistrationToken serviceToken;
    serviceToken.identity = mOwnServiceIdentity;
    EXPECT_CALL(*mServiceRegistrationAgent,
                registerServiceUnit(Eq("mirror-position-adjust-impl-1"), _, _, _, _))
            .WillOnce(DoAll(SetArgPointee<4>(serviceToken), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mServiceRegistrationAgent,
                unregisterServiceUnit(Eq("mirror-position-adjust-impl-1")))
            .WillOnce(Return(ScopedAStatus::ok()));
    constexpr int32_t kPublicationId = 123456;
    EXPECT_CALL(*mDataTunnelAgent, RegisterPublication(Eq(serviceToken), _, _))
            .WillOnce([](const RegistrationToken&, const AidlMQDescriptor&,
                         CommPublicationDescriptor* outPublicationDescriptor) {
                outPublicationDescriptor->publication_id = kPublicationId;
                return ScopedAStatus::ok();
            });
    EXPECT_CALL(*mDataTunnelAgent, DestroyPublication(kPublicationId))
            .WillOnce(Return(ScopedAStatus::ok()));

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
    auto createStatus = ASDVGateway_Client_createPublication(mClient, &params, &metadata, nullptr);
    auto destroyStatus = ASDVGateway_Client_destroyPublication(mClient, kPublicationId, nullptr);
    ASSERT_EQ(createStatus, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(destroyStatus, ASDVGateway_StatusCode_OK);
}

TEST_F(SdvGatewayClientTest, DestroyPublicationShouldIgnoreErrorWhenCommStackFails) {
    RegistrationToken serviceToken;
    serviceToken.identity = mOwnServiceIdentity;
    EXPECT_CALL(*mServiceRegistrationAgent,
                registerServiceUnit(Eq("mirror-position-adjust-impl-1"), _, _, _, _))
            .WillOnce(DoAll(SetArgPointee<4>(serviceToken), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mServiceRegistrationAgent,
                unregisterServiceUnit(Eq("mirror-position-adjust-impl-1")))
            .WillOnce(Return(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                    ASDVGateway_StatusCode_UNAUTHENTICATED, "Mock error")));
    constexpr int32_t kPublicationId = 123456;
    EXPECT_CALL(*mDataTunnelAgent, RegisterPublication(Eq(serviceToken), _, _))
            .WillOnce([](const RegistrationToken&, const AidlMQDescriptor&,
                         CommPublicationDescriptor* outPublicationDescriptor) {
                outPublicationDescriptor->publication_id = kPublicationId;
                return ScopedAStatus::ok();
            });
    EXPECT_CALL(*mDataTunnelAgent, DestroyPublication(kPublicationId))
            .WillOnce(Return(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                    ASDVGateway_StatusCode_UNAUTHENTICATED, "Mock error")));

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
    auto createStatus = ASDVGateway_Client_createPublication(mClient, &params, &metadata, nullptr);
    auto destroyStatus = ASDVGateway_Client_destroyPublication(mClient, kPublicationId, nullptr);
    ASSERT_EQ(createStatus, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(destroyStatus, ASDVGateway_StatusCode_OK);
}

TEST_F(SdvGatewayClientTest,
       DestroyPublicationShouldReturnNotFoundWhenNonExistPublicationIdPassed) {
    RegistrationToken serviceToken;
    serviceToken.identity = mOwnServiceIdentity;
    EXPECT_CALL(*mServiceRegistrationAgent,
                registerServiceUnit(Eq("mirror-position-adjust-impl-1"), _, _, _, _))
            .WillOnce(DoAll(SetArgPointee<4>(serviceToken), Return(ScopedAStatus::ok())));
    EXPECT_CALL(*mServiceRegistrationAgent,
                unregisterServiceUnit(Eq("mirror-position-adjust-impl-1")))
            .WillOnce(Return(ScopedAStatus::ok()));
    constexpr int32_t kPublicationId = 123456;
    EXPECT_CALL(*mDataTunnelAgent, RegisterPublication(Eq(serviceToken), _, _))
            .WillOnce([](const RegistrationToken&, const AidlMQDescriptor&,
                         CommPublicationDescriptor* outPublicationDescriptor) {
                outPublicationDescriptor->publication_id = kPublicationId;
                return ScopedAStatus::ok();
            });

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
    auto createStatus = ASDVGateway_Client_createPublication(mClient, &params, &metadata, nullptr);
    auto destroyStatus = ASDVGateway_Client_unsubscribeFromPublication(mClient, 998244353, nullptr);

    ASSERT_EQ(createStatus, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(destroyStatus, ASDVGateway_StatusCode_NOT_FOUND);
}

/**
 * Base class for tests that use a initialized client and secure RPC.
 */
class SdvGatewayClientSecureRpcTest : public SdvGatewayClientTest {
protected:
    void SetUp() override {
        SdvGatewayInitClientAndCommsTestBase::SetUp();

        // Ensure that the current test run does not contain notifications from the previous test
        // run.
        gSubscriptionNotifications.getWithin(0ms);
        gClientNotifications.getWithin(0ms);

        EXPECT_CALL(*mSessionService, initComms(_)).WillOnce(Return(ScopedAStatus::ok()));
        EXPECT_CALL(*mSessionService, serviceDiscoveryAgent(_))
                .WillOnce(DoAll(SetArgPointee<0>(mServiceDiscoveryAgent),
                                Return(ScopedAStatus::ok())));
        EXPECT_CALL(*mSessionService, authzService(_))
                .WillOnce(DoAll(SetArgPointee<0>(mAuthzService), Return(ScopedAStatus::ok())));
        EXPECT_CALL(*mSessionService, ownServiceIdentity(_))
                .WillOnce(
                        DoAll(SetArgPointee<0>(mOwnServiceIdentity), Return(ScopedAStatus::ok())));
        EXPECT_CALL(*mDataTunnelAgent, Connect(Eq(mOwnServiceIdentity.sid), _))
                .WillOnce([this](int64_t,
                                 aidl::google::sdv::data_tunnel::ClientDescriptor*
                                         outClientDescriptor) {
                    outClientDescriptor->client_id = kClientId;
                    outClientDescriptor->comm_pipe_handle.fds.emplace_back(mSrv2ClientPipeFds[0]);
                    outClientDescriptor->comm_pipe_handle.fds.emplace_back(mClient2SrvPipeFds[1]);
                    return ScopedAStatus::ok();
                });
        EXPECT_CALL(*mSessionService, rpcCredentialsConfig(_))
                .WillOnce([](RpcCredentialsConfigResult* outRpcCredentialsConfigResult) {
                    outRpcCredentialsConfigResult->useInsecureRpc = false;
                    outRpcCredentialsConfigResult->subjectAlternativeName = "notusedbycurrenttests";
                    return ScopedAStatus::ok();
                });
        EXPECT_CALL(*mSessionService, getRpcNetworkHandle(_))
                .WillOnce(DoAll(SetArgPointee<0>(kRpcNetworkHandle), Return(ScopedAStatus::ok())));
        EXPECT_CALL(*mSessionService, setListener(_)).WillOnce(Return(ScopedAStatus::ok()));
        EXPECT_CALL(*mSessionService, setAuthoritiesListener(_))
                .WillOnce([&](const std::shared_ptr<IAuthoritiesListener>& listener) {
                    mAuthoritiesListener = listener;
                    listener->onAuthoritiesChanged("");
                    return ScopedAStatus::ok();
                });

        {
            mMockCertificateAuthority = ndk::SharedRefBase::make<CertificateAuthority>();
            auto binder = mMockCertificateAuthority->asBinder();
            ASSERT_NE(binder, nullptr);
            auto addServiceStatus =
                    AServiceManager_addService(binder.get(),
                                               "google.sdv.ca.ICertificateAuthority/default");
            ASSERT_EQ(addServiceStatus, EX_NONE);
        }
        EXPECT_CALL(*mMockCertificateAuthority, requestCertification(_, _))
                .WillOnce(Return(ScopedAStatus::ok()));

        ASSERT_EQ(ASDVGateway_Client_new(&mClient, nullptr), ASDVGateway_StatusCode_OK);
        ASDVGateway_InitCommsParams_t params = kInitCommsParams;
        ASDVGateway_Client_initComms(mClient, &params, nullptr);
    }

    std::shared_ptr<CertificateAuthority> mMockCertificateAuthority;
    std::shared_ptr<IAuthoritiesListener> mAuthoritiesListener;
};

TEST_F(SdvGatewayClientSecureRpcTest, RpcCredentialsForRegisteringServerReturnsRpcCredentials) {
    ASDVGateway_RpcCredentials_t* rpcCredentials;

    const auto returnStatusCode =
            ASDVGateway_Client_rpcCredentials(mClient, &rpcCredentials, &mStatus);
    ASDVGateway_Client_deleteRpcCredentials(mClient, rpcCredentials);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_NE(rpcCredentials, nullptr);
}

TEST_F(SdvGatewayClientSecureRpcTest,
       RpcCredentialsForRegisteringServerReturnsErrorWhenOutRpcCredentialsConfigIsNull) {
    const auto returnStatusCode =
            ASDVGateway_Client_rpcCredentials(mClient, /* outRpcCredentialsConfig */ nullptr,
                                              &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "outRpcCredentialsConfig is null");
}

TEST_F(SdvGatewayClientSecureRpcTest,
       VerifyRpcClientAuthorizationSucceedsWhenInputIsValidAndClientAuthorized) {
    const std::string clientSubjectAlternativeName =
            "hflu85dvl68g1favfb62q3gdibp8ddiachk60nf523qj9o8v7vog";
    const std::string clientFqinHeader =
            "instance1:com.sdv.oem.user_preferences.UserPreferencesServiceBundle/default";
    const std::string serviceUnitName = "com-android-sdv-user-preferences-view-change-notifier";
    EXPECT_CALL(*mAuthzService,
                isAuthorized(Eq(ServiceFqin{
                                     .sdvVmName = "instance1",
                                     .sdvPackageName = "com.sdv.oem.user_preferences",
                                     .serviceBundleName = "UserPreferencesServiceBundle",
                                     .serviceInstanceName = "default",
                             }),
                             Eq(mOwnServiceIdentity.name), Eq(serviceUnitName), _))
            .WillOnce(DoAll(SetArgPointee<3>(true), Return(ScopedAStatus::ok())));

    const auto returnStatusCode =
            ASDVGateway_Client_verifyRpcClientAuthorization(mClient,
                                                            clientSubjectAlternativeName.data(),
                                                            clientSubjectAlternativeName.size(),
                                                            clientFqinHeader.data(),
                                                            clientFqinHeader.size(),
                                                            serviceUnitName.data(),
                                                            serviceUnitName.size(), &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
}

TEST_F(SdvGatewayClientSecureRpcTest, VerifyRpcClientAuthorizationReturnsErrorWhenClientSanIsNull) {
    const std::string clientFqinHeader =
            "instance1:com.sdv.oem.user_preferences.UserPreferencesServiceBundle/default";
    const std::string serviceUnitName = "com-android-sdv-user-preferences-view-change-notifier";

    const auto returnStatusCode =
            ASDVGateway_Client_verifyRpcClientAuthorization(mClient,
                                                            /* clientSubjectAlternativeName */
                                                            nullptr,
                                                            /* clientSubjectAlternativeNameSize */
                                                            0, clientFqinHeader.data(),
                                                            clientFqinHeader.size(),
                                                            serviceUnitName.data(),
                                                            serviceUnitName.size(), &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "clientSubjectAlternativeName is null");
}

TEST_F(SdvGatewayClientSecureRpcTest,
       VerifyRpcClientAuthorizationReturnsErrorWhenClientSanIsEmpty) {
    const std::string clientSubjectAlternativeName = "";
    const std::string clientFqinHeader =
            "instance1:com.sdv.oem.user_preferences.UserPreferencesServiceBundle/default";
    const std::string serviceUnitName = "com-android-sdv-user-preferences-view-change-notifier";

    const auto returnStatusCode =
            ASDVGateway_Client_verifyRpcClientAuthorization(mClient,
                                                            clientSubjectAlternativeName.data(),
                                                            clientSubjectAlternativeName.size(),
                                                            clientFqinHeader.data(),
                                                            clientFqinHeader.size(),
                                                            serviceUnitName.data(),
                                                            serviceUnitName.size(), &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "clientSubjectAlternativeNameSize is zero");
}

TEST_F(SdvGatewayClientSecureRpcTest,
       VerifyRpcClientAuthorizationReturnsErrorWhenClientFqinHeaderIsNull) {
    const std::string clientSubjectAlternativeName =
            "hflu85dvl68g1favfb62q3gdibp8ddiachk60nf523qj9o8v7vog";
    const std::string serviceUnitName = "com-android-sdv-user-preferences-view-change-notifier";

    const auto returnStatusCode =
            ASDVGateway_Client_verifyRpcClientAuthorization(mClient,
                                                            clientSubjectAlternativeName.data(),
                                                            clientSubjectAlternativeName.size(),
                                                            /* clientFqinHeader */ nullptr,
                                                            /* clientFqinHeaderSize */ 0,
                                                            serviceUnitName.data(),
                                                            serviceUnitName.size(), &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "clientFqinHeader is null");
}

TEST_F(SdvGatewayClientSecureRpcTest,
       VerifyRpcClientAuthorizationReturnsErrorWhenClientFqinHeaderIsEmpty) {
    const std::string clientSubjectAlternativeName =
            "hflu85dvl68g1favfb62q3gdibp8ddiachk60nf523qj9o8v7vog";
    const std::string clientFqinHeader = "";
    const std::string serviceUnitName = "com-android-sdv-user-preferences-view-change-notifier";

    const auto returnStatusCode =
            ASDVGateway_Client_verifyRpcClientAuthorization(mClient,
                                                            clientSubjectAlternativeName.data(),
                                                            clientSubjectAlternativeName.size(),
                                                            clientFqinHeader.data(),
                                                            clientFqinHeader.size(),
                                                            serviceUnitName.data(),
                                                            serviceUnitName.size(), &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage,
                 "clientFqinHeaderSize is zero or more than max size allowed");
}

TEST_F(SdvGatewayClientSecureRpcTest,
       VerifyRpcClientAuthorizationReturnsErrorWhenServiceUnitNameIsNull) {
    const std::string clientSubjectAlternativeName =
            "hflu85dvl68g1favfb62q3gdibp8ddiachk60nf523qj9o8v7vog";
    const std::string clientFqinHeader =
            "instance1:com.sdv.oem.user_preferences.UserPreferencesServiceBundle/default";

    const auto returnStatusCode =
            ASDVGateway_Client_verifyRpcClientAuthorization(mClient,
                                                            clientSubjectAlternativeName.data(),
                                                            clientSubjectAlternativeName.size(),
                                                            clientFqinHeader.data(),
                                                            clientFqinHeader.size(),
                                                            /* serviceUnitName */ nullptr,
                                                            /* serviceUnitNameSize */ 0, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "serviceUnitName is null");
}

TEST_F(SdvGatewayClientSecureRpcTest,
       VerifyRpcClientAuthorizationReturnsErrorWhenServiceUnitNameIsEmpty) {
    const std::string clientSubjectAlternativeName =
            "hflu85dvl68g1favfb62q3gdibp8ddiachk60nf523qj9o8v7vog";
    const std::string clientFqinHeader =
            "instance1:com.sdv.oem.user_preferences.UserPreferencesServiceBundle/default";
    const std::string serviceUnitName = "";

    const auto returnStatusCode =
            ASDVGateway_Client_verifyRpcClientAuthorization(mClient,
                                                            clientSubjectAlternativeName.data(),
                                                            clientSubjectAlternativeName.size(),
                                                            clientFqinHeader.data(),
                                                            clientFqinHeader.size(),
                                                            serviceUnitName.data(),
                                                            serviceUnitName.size(), &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "serviceUnitNameSize is zero or more than max size allowed");
}

TEST_F(SdvGatewayClientSecureRpcTest,
       VerifyRpcClientAuthorizationDeniesPermissionWhenInputIsValidAndClientNotAuthorized) {
    const std::string clientSubjectAlternativeName =
            "hflu85dvl68g1favfb62q3gdibp8ddiachk60nf523qj9o8v7vog";
    const std::string clientFqinHeader =
            "instance1:com.sdv.oem.user_preferences.UserPreferencesServiceBundle/default";
    const std::string serviceUnitName = "com-android-sdv-user-preferences-view-change-notifier";
    EXPECT_CALL(*mAuthzService,
                isAuthorized(Eq(ServiceFqin{
                                     .sdvVmName = "instance1",
                                     .sdvPackageName = "com.sdv.oem.user_preferences",
                                     .serviceBundleName = "UserPreferencesServiceBundle",
                                     .serviceInstanceName = "default",
                             }),
                             Eq(mOwnServiceIdentity.name), Eq(serviceUnitName), _))
            .WillOnce(DoAll(SetArgPointee<3>(false), Return(ScopedAStatus::ok())));

    const auto returnStatusCode =
            ASDVGateway_Client_verifyRpcClientAuthorization(mClient,
                                                            clientSubjectAlternativeName.data(),
                                                            clientSubjectAlternativeName.size(),
                                                            clientFqinHeader.data(),
                                                            clientFqinHeader.size(),
                                                            serviceUnitName.data(),
                                                            serviceUnitName.size(), &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_PERMISSION_DENIED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_PERMISSION_DENIED);
    ASSERT_STREQ(mStatus.errorMessage, "Not authorized");
}

TEST_F(SdvGatewayClientSecureRpcTest,
       VerifyRpcClientAuthorizationFailsBeforeAuthzCheckWhenFqinDoesNotMatchSan) {
    const std::string clientSubjectAlternativeName = "doesnotmatchthesanofthecert";
    const std::string clientFqinHeader =
            "instance1:com.sdv.oem.user_preferences.UserPreferencesServiceBundle/default";
    const std::string serviceUnitName = "com-android-sdv-user-preferences-view-change-notifier";
    EXPECT_CALL(*mAuthzService, isAuthorized(_, _, _, _)).Times(0);
    ;

    const auto returnStatusCode =
            ASDVGateway_Client_verifyRpcClientAuthorization(mClient,
                                                            clientSubjectAlternativeName.data(),
                                                            clientSubjectAlternativeName.size(),
                                                            clientFqinHeader.data(),
                                                            clientFqinHeader.size(),
                                                            serviceUnitName.data(),
                                                            serviceUnitName.size(), &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_PERMISSION_DENIED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_PERMISSION_DENIED);
    ASSERT_STREQ(mStatus.errorMessage, "hashed FQIN and SAN do not match");
}

/**
 * Base class for tests that use a initialized client and a Data Tunnel subscription.
 */
class SdvGatewayClientSubscriberReadTest : public SdvGatewayClientTest {
protected:
    void SetUp() override {
        SdvGatewayClientTest::SetUp();

        std::vector<ServiceUnitDefinition> services{ServiceUnitDefinition{
                .identity =
                        ServiceIdentity{
                                .name =
                                        ServiceFqin{
                                                .sdvVmName = "vm1",
                                                .sdvPackageName = "test.package.impl.name",
                                                .serviceBundleName = "TestBundleImpl",
                                                .serviceInstanceName = "default",
                                        },
                        },
                .serviceUnitName = "GrpcServerImpl",
        }};

        EXPECT_CALL(*mServiceDiscoveryAgent,
                    fetchServiceUnitsByName(Eq(UnitNameParameters{
                                                    .sdvVmName = "vm1",
                                                    .sdvPackageName = "test.package."
                                                                      "impl.name",
                                                    .serviceBundleName = "TestBundleImp"
                                                                         "l",
                                                    .unitName = "GrpcServerImp"
                                                                "l",
                                            }),
                                            _))
                .WillOnce([services](const UnitNameParameters&,
                                     const std::shared_ptr<IServiceUnitFetchListener>& listener) {
                    listener->onServiceUnitFound(services);
                    return ScopedAStatus::ok();
                });

        mMq = std::make_unique<AidlMQ>(kMessageSizeBytes * kMessageCount);
        EXPECT_CALL(*mDataTunnelAgent,
                    SubscribeToPublication(Eq(UnitIdentifier{
                                                   .service_identity = services[0].identity,
                                                   .unit_name = "GrpcServerImpl",
                                           }),
                                           _))
                .WillOnce([this](const UnitIdentifier&,
                                 CommPublicationDescriptor* outPublicationDescriptor) {
                    outPublicationDescriptor->publication_id = kPublicationId;
                    outPublicationDescriptor->message_size = kMessageSizeBytes;
                    outPublicationDescriptor->message_count = kMessageCount;
                    outPublicationDescriptor->mq_desc = mMq->dupeDesc();
                    return ScopedAStatus::ok();
                });

        ASDVGateway_SubscribeToPublicationByNameParams_t params{
                .sdvVmName = "vm1",
                .packageName = "test.package.impl.name",
                .serviceBundleName = "TestBundleImpl",
                .serviceUnitName = "GrpcServerImpl",
        };
        ASDVGateway_PublicationMetadata_t publicationMetadata;
        auto returnStatusCode =
                ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, nullptr,
                                                                /*notificationCallback*/ nullptr,
                                                                /*notificationCallbackUserData*/
                                                                nullptr, &publicationMetadata,
                                                                &mStatus);

        ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
        ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
        ASSERT_STREQ(mStatus.errorMessage, "");

        ASSERT_EQ(publicationMetadata.publicationId, kPublicationId);
        ASSERT_EQ(publicationMetadata.messageSizeBytes, kMessageSizeBytes);
        ASSERT_EQ(publicationMetadata.messageCount, kMessageCount);
    }

    // Writes a DT message as the peer (Data Tunnel publisher)
    void peerWriteMessage(std::array<int8_t, kMessageSizeBytes> messageBuffer) {
        ASSERT_TRUE(mMq->write(messageBuffer.data(), kMessageSizeBytes));
    }

    std::shared_ptr<AidlMQ> mMq;
};

TEST_F(SdvGatewayClientSubscriberReadTest,
       ReadMessagesReturnsUnavailableWhenNoMessagesAreAvailable) {
    std::array<uint8_t, kMessageSizeBytes * 2> actualMessageBuffer;
    uint32_t actualMessageCount = 42;
    auto returnStatusCode = ASDVGateway_Client_readAvailableMessages(mClient, kPublicationId,
                                                                     actualMessageBuffer.data(),
                                                                     actualMessageBuffer.size(),
                                                                     &actualMessageCount, &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_UNAVAILABLE);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_UNAVAILABLE);
    ASSERT_STREQ(mStatus.errorMessage, "no messages available for read");
    ASSERT_EQ(actualMessageCount, 0);
}

TEST_F(SdvGatewayClientSubscriberReadTest, ReadMessagesReturnsErrorWhenMessageBufferIsToSmall) {
    std::array<uint8_t, 1> actualMessageBuffer;
    uint32_t actualMessageCount = 42;
    auto returnStatusCode = ASDVGateway_Client_readAvailableMessages(mClient, kPublicationId,
                                                                     actualMessageBuffer.data(),
                                                                     actualMessageBuffer.size(),
                                                                     &actualMessageCount, &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "Destination buffer size too small to fit one message");
    ASSERT_EQ(actualMessageCount, 0);
}

TEST_F(SdvGatewayClientSubscriberReadTest,
       ReadLatestMessagesReturnsUnavailableWhenNoMessagesAreAvailable) {
    std::array<uint8_t, kMessageSizeBytes * 2> actualMessageBuffer;
    uint32_t actualMessageCount = 42;
    auto returnStatusCode =
            ASDVGateway_Client_readLatestAvailableMessages(mClient, kPublicationId,
                                                           actualMessageBuffer.data(),
                                                           actualMessageBuffer.size(),
                                                           &actualMessageCount, &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_UNAVAILABLE);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_UNAVAILABLE);
    ASSERT_STREQ(mStatus.errorMessage, "no messages available for read");
    ASSERT_EQ(actualMessageCount, 0);
}

TEST_F(SdvGatewayClientSubscriberReadTest, ReadMessagesSucceedsReadingAllAvailableMessages) {
    peerWriteMessage(std::array<int8_t, kMessageSizeBytes>{1, 1, 1});
    peerWriteMessage(std::array<int8_t, kMessageSizeBytes>{2, 2, 2});
    peerWriteMessage(std::array<int8_t, kMessageSizeBytes>{3, 3, 3});

    std::array<uint8_t, kMessageSizeBytes * 2> actualMessageBuffer;
    uint32_t actualMessageCount = 0;
    auto returnStatusCode = ASDVGateway_Client_readAvailableMessages(mClient, kPublicationId,
                                                                     actualMessageBuffer.data(),
                                                                     actualMessageBuffer.size(),
                                                                     &actualMessageCount, &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_EQ(actualMessageCount, 2);
    ASSERT_EQ(actualMessageBuffer[0], 1);
    ASSERT_EQ(actualMessageBuffer[1], 1);
    ASSERT_EQ(actualMessageBuffer[2], 1);
    ASSERT_EQ(actualMessageBuffer[kMessageSizeBytes + 0], 2);
    ASSERT_EQ(actualMessageBuffer[kMessageSizeBytes + 1], 2);
    ASSERT_EQ(actualMessageBuffer[kMessageSizeBytes + 2], 2);

    returnStatusCode = ASDVGateway_Client_readAvailableMessages(mClient, kPublicationId,
                                                                actualMessageBuffer.data(),
                                                                actualMessageBuffer.size(),
                                                                &actualMessageCount, &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_EQ(actualMessageCount, 1);
    ASSERT_EQ(actualMessageBuffer[0], 3);
    ASSERT_EQ(actualMessageBuffer[1], 3);
    ASSERT_EQ(actualMessageBuffer[2], 3);
}

TEST_F(SdvGatewayClientSubscriberReadTest,
       ReadMessagesReturnsErrorWhenNoActualMessageCountProvided) {
    std::array<uint8_t, kMessageSizeBytes * 2> actualMessageBuffer;

    auto returnStatusCode =
            ASDVGateway_Client_readAvailableMessages(mClient, kPublicationId,
                                                     actualMessageBuffer.data(),
                                                     actualMessageBuffer.size(),
                                                     /* outActualMessageCount */ nullptr, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "outActualMessageCount is null");
}

TEST_F(SdvGatewayClientSubscriberReadTest,
       ReadMessagesReturnsErrorWhenNoDestMessageBufferProvided) {
    std::array<uint8_t, kMessageSizeBytes * 2> actualMessageBuffer;
    uint32_t actualMessageCount = 0;

    auto returnStatusCode =
            ASDVGateway_Client_readAvailableMessages(mClient, kPublicationId, nullptr, 0,
                                                     &actualMessageCount, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "destMessagesBuffer is null");
}

TEST_F(SdvGatewayClientSubscriberReadTest,
       AvailableToReadFillsAvailableToReadWhenSubscriptionExists) {
    uint32_t availableToRead = 42;
    auto returnStatusCode =
            ASDVGateway_Client_availableToRead(mClient, kPublicationId, &availableToRead, &mStatus);

    ASSERT_EQ(availableToRead, 0);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
}

TEST_F(SdvGatewayClientSubscriberReadTest,
       AvailableToReadReturnsErrorWhenNoOutAvailableToReadProvided) {
    auto returnStatusCode =
            ASDVGateway_Client_availableToRead(mClient, kPublicationId, nullptr, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "outAvailableToRead is null");
}

TEST_F(SdvGatewayClientSubscriberReadTest, AvailableToReadReturnsErrorWhenSubscriptionNotFound) {
    uint32_t availableToRead = 0;
    auto returnStatusCode =
            ASDVGateway_Client_availableToRead(mClient, 654321, &availableToRead, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_NOT_FOUND);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_NOT_FOUND);
    ASSERT_STREQ(mStatus.errorMessage, "Publication not found");
}

TEST_F(SdvGatewayClientSubscriberReadTest,
       ReadLatestMessagesReturnsUnavailableWhenSubscriptionNotFound) {
    std::array<uint8_t, kMessageSizeBytes * 2> actualMessageBuffer;
    uint32_t actualMessageCount = 42;
    auto returnStatusCode =
            ASDVGateway_Client_readLatestAvailableMessages(mClient, 654321,
                                                           actualMessageBuffer.data(),
                                                           actualMessageBuffer.size(),
                                                           &actualMessageCount, &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_NOT_FOUND);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_NOT_FOUND);
    ASSERT_STREQ(mStatus.errorMessage, "Publication not found");
    ASSERT_EQ(actualMessageCount, 0);
}

TEST_F(SdvGatewayClientSubscriberReadTest,
       ReadLatestMessagesSucceedsReadingOneMessageWhenThreeAreAvailable) {
    peerWriteMessage(std::array<int8_t, kMessageSizeBytes>{1, 1, 1});
    peerWriteMessage(std::array<int8_t, kMessageSizeBytes>{2, 2, 2});
    peerWriteMessage(std::array<int8_t, kMessageSizeBytes>{3, 3, 3});

    std::array<uint8_t, kMessageSizeBytes> actualMessageBuffer;
    uint32_t actualMessageCount = 0;
    auto returnStatusCode =
            ASDVGateway_Client_readLatestAvailableMessages(mClient, kPublicationId,
                                                           actualMessageBuffer.data(),
                                                           actualMessageBuffer.size(),
                                                           &actualMessageCount, &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_EQ(actualMessageCount, 1);
    std::array<uint8_t, kMessageSizeBytes> expectedMessageBuffer{3, 3, 3};
    ASSERT_EQ(actualMessageBuffer, expectedMessageBuffer);
}

TEST_F(SdvGatewayClientSubscriberReadTest,
       ReadLatestMessagesReturnsDataLossWhenBufferOverflowHappens) {
    for (auto i = 0; i <= kMessageCount; i++) {
        peerWriteMessage(std::array<int8_t, kMessageSizeBytes>{1, 1, 1});
    }

    std::array<uint8_t, kMessageSizeBytes> actualMessageBuffer;
    uint32_t actualMessageCount = 0;
    auto returnStatusCode =
            ASDVGateway_Client_readLatestAvailableMessages(mClient, kPublicationId,
                                                           actualMessageBuffer.data(),
                                                           actualMessageBuffer.size(),
                                                           &actualMessageCount, &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_DATA_LOSS);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_DATA_LOSS);
    ASSERT_STREQ(mStatus.errorMessage, "fmq beginRead failed - buffer overflow!");
}

TEST_F(SdvGatewayClientSubscriberReadTest,
       ReadAvailableMessagesReturnsDataLossWhenBufferOverflowHappens) {
    for (auto i = 0; i <= kMessageCount; i++) {
        peerWriteMessage(std::array<int8_t, kMessageSizeBytes>{1, 1, 1});
    }

    std::array<uint8_t, kMessageSizeBytes> actualMessageBuffer;
    uint32_t actualMessageCount = 0;
    auto returnStatusCode = ASDVGateway_Client_readAvailableMessages(mClient, kPublicationId,
                                                                     actualMessageBuffer.data(),
                                                                     actualMessageBuffer.size(),
                                                                     &actualMessageCount, &mStatus);
    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_DATA_LOSS);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_DATA_LOSS);
    ASSERT_STREQ(mStatus.errorMessage, "fmq beginRead failed - buffer overflow!");
}

class SdvGatewayClientPublicationTest : public SdvGatewayClientTest {
protected:
    void SetUp() override {
        SdvGatewayClientTest::SetUp();

        RegistrationToken serviceToken;
        serviceToken.identity = mOwnServiceIdentity;
        EXPECT_CALL(*mServiceRegistrationAgent,
                    registerServiceUnit(Eq("mirror-position-adjust-impl-1"), _, _, _, _))
                .WillOnce(DoAll(SetArgPointee<4>(serviceToken), Return(ScopedAStatus::ok())));
        EXPECT_CALL(*mServiceRegistrationAgent,
                    unregisterServiceUnit(Eq("mirror-position-adjust-impl-1")))
                .WillOnce(Return(ScopedAStatus::ok()));
        EXPECT_CALL(*mDataTunnelAgent, RegisterPublication(Eq(serviceToken), _, _))
                .WillOnce([this](const RegistrationToken&, const AidlMQDescriptor& mqDesc,
                                 CommPublicationDescriptor* outPublicationDescriptor) {
                    outPublicationDescriptor->publication_id = kPublicationId;
                    outPublicationDescriptor->message_size = kMessageSizeBytes;
                    outPublicationDescriptor->message_count = kMessageCount;

                    mAidlMq = std::make_unique<AidlMQ>(mqDesc, /* resetPointers */ false);
                    return ScopedAStatus::ok();
                });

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
                                .messageSizeBytes = kMessageSizeBytes,
                                .messageCount = kMessageCount,
                        },
        };
        ASDVGateway_PublicationMetadata_t metadata;
        auto createStatus =
                ASDVGateway_Client_createPublication(mClient, &params, &metadata, nullptr);

        ASSERT_EQ(createStatus, ASDVGateway_StatusCode_OK);
    }

    static constexpr int32_t kPublicationId = 123456;
    static constexpr int32_t kMessageSizeBytes = 64;
    static constexpr int32_t kMessageCount = 16;

    std::unique_ptr<AidlMQ> mAidlMq;
};

TEST_F(SdvGatewayClientPublicationTest, PublishMessagesValidMessageShouldSuccess) {
    uint8_t buffer[192];

    auto statusCode = ASDVGateway_Client_publishMessages(mClient, buffer, sizeof(buffer),
                                                         kPublicationId, &mStatus);
    auto availableMessages = mAidlMq->availableToRead() / kMessageSizeBytes;

    ASSERT_EQ(statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_EQ(availableMessages, 3);
}

TEST_F(SdvGatewayClientPublicationTest, PublishMessagesForUnknownPublicationShouldReturnError) {
    uint8_t buffer[192];

    auto statusCode =
            ASDVGateway_Client_publishMessages(mClient, buffer, sizeof(buffer), 654321, &mStatus);

    ASSERT_EQ(statusCode, ASDVGateway_StatusCode_NOT_FOUND);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_NOT_FOUND);
    ASSERT_STREQ(mStatus.errorMessage, "Publication not found");
}

TEST_F(SdvGatewayClientPublicationTest, PublishMessagesWithTooSmallMessageShouldFail) {
    uint8_t buffer[kMessageSizeBytes - 1];

    auto statusCode = ASDVGateway_Client_publishMessages(mClient, buffer, sizeof(buffer),
                                                         kPublicationId, &mStatus);

    ASSERT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "src buffer too small for one message");
}

TEST_F(SdvGatewayClientPublicationTest, PublishMessagesWithNonMultipleMessageSizeShouldFail) {
    uint8_t buffer[kMessageSizeBytes + 1];

    auto statusCode = ASDVGateway_Client_publishMessages(mClient, buffer, sizeof(buffer),
                                                         kPublicationId, &mStatus);

    ASSERT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage,
                 "src buffer must be a multiple of the message size in bytes");
}

TEST_F(SdvGatewayClientPublicationTest, PublishMessagesWithTooLargeMessageSizeShouldFail) {
    uint8_t buffer[kMessageSizeBytes * (kMessageCount + 1)];

    auto statusCode = ASDVGateway_Client_publishMessages(mClient, buffer, sizeof(buffer),
                                                         kPublicationId, &mStatus);

    ASSERT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "cannot write more than the FMQ buffer at a time");
}

TEST_F(SdvGatewayClientPublicationTest,
       UnsubscribeFromPublicationReturnsErrorWhenAppliedToPublication) {
    uint8_t buffer[kMessageSizeBytes * (kMessageCount + 1)];

    auto statusCode =
            ASDVGateway_Client_unsubscribeFromPublication(mClient, kPublicationId, &mStatus);

    ASSERT_EQ(statusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_STREQ(mStatus.errorMessage, "Publication has a wrong purpose");
}

TEST_F(SdvGatewayClientPublicationTest, AvailableToReadReturnsErrorWhenAppliedToPublication) {
    uint32_t availableToRead = 0;

    auto statusCode =
            ASDVGateway_Client_availableToRead(mClient, kPublicationId, &availableToRead, &mStatus);

    ASSERT_EQ(statusCode, ASDVGateway_StatusCode_NOT_FOUND);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_NOT_FOUND);
    ASSERT_STREQ(mStatus.errorMessage, "Publication has a wrong purpose");
}

class SdvGatewayClientInitNegativeTest : public ::testing::Test {};

TEST_F(SdvGatewayClientInitNegativeTest, NewReturnsErrorWhenNoSdvGatewayServiceFound) {
    ASDVGateway_Client* client;
    StatusWithErrorMsg status;

    auto statusCode = ASDVGateway_Client_new(&client, &status);

    ASSERT_EQ(statusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_EQ(status.statusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_THAT(status.errorMessage, HasSubstr("not declared"));
}

}  // namespace test
}  // namespace android::sdv::gateway::client
