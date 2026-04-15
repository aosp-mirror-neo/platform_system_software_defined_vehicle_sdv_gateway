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

#include "SdvGatewayClientUnitTestCommon.h"

#include "MockDataTunnelAgentService.h"
#include "MockServiceRegistrationAgent.h"
#include "SdvGatewayClientDiscoveryImpl.h"
#include "SdvGatewayClientImpl.h"

#include <aidl/google/sdv/gateway/InitCommsParams.h>
#include <aidl/google/sdv/gateway/PublicKey.h>
#include <aidl/google/sdv/gateway/service_discovery/PublisherUnitMetadata.h>
#include <aidl/google/sdv/gateway/service_discovery/UnitType.h>
#include <android/binder_interface_utils.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>
#include <binder/IInterface.h>
#include <binder/IServiceManager.h>
#include <fakeservicemanager/FakeServiceManager.h>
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
using aidl::google::sdv::gateway::PublicKey;
using aidl::google::sdv::gateway::RegisterRpcServerParams;
using aidl::google::sdv::gateway::RpcCredentialsConfigResult;
using aidl::google::sdv::gateway::SocketAddress;
using aidl::google::sdv::gateway::SubscribeToPublicationByNameParams;
using aidl::google::sdv::gateway::data_tunnel::ClientDescriptor;
using aidl::google::sdv::gateway::data_tunnel::PublicationDescriptor;
using aidl::google::sdv::gateway::service_discovery::PublisherUnitMetadata;
using aidl::google::sdv::gateway::service_discovery::ServerUnitMetadata;
using aidl::google::sdv::gateway::service_discovery::UnitType;
using aidl::google::sdv::identity::ServiceFqin;
using aidl::google::sdv::identity::ServiceIdentity;
using aidl::google::sdv::service_discovery::common::RegistrationToken;
using android::FakeServiceManager;
using android::sp;
using android::sdv::dt::core::CommChannel;
using android::sdv::dt::core::InvalidTopicId;
using android::sdv::gateway::test::MockDataTunnelAgentService;
using android::sdv::gateway::test::MockServiceRegistrationAgent;
using ndk::ScopedAStatus;
using ndk::ScopedFileDescriptor;

using ::testing::_;
using ::testing::DoAll;
using ::testing::Eq;
using ::testing::FieldsAre;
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

std::once_flag gSmOnce;
}  // namespace

sp<FakeServiceManager> gFakeServiceManager;

/**
 * Base class for tests that use a new client.
 */
void SdvGatewayInitClientAndCommsTestBase::SetUp() {
    // Ensure that the current test run does not contain notifications from the previous test
    // run.
    gSubscriptionNotifications.getWithin(std::chrono::milliseconds(0));
    gClientNotifications.getWithin(std::chrono::milliseconds(0));
    gCommChannelNotifications.getWithin(std::chrono::milliseconds(0));

    mOwnServiceIdentity = ServiceIdentity{
            .name =
                    ServiceFqin{
                            .sdvVmName = "vm1",
                            .sdvPackageName = "com.android.sdv.gateway.test",
                            .serviceBundleName = "BundleName",
                            .serviceInstanceName = "default",
                    },
    };
    ASSERT_NE(pipe(mClient2SrvPipeFds), -1);
    ASSERT_NE(pipe(mSrv2ClientPipeFds), -1);
    mCommChannel = CommChannel::FromPipeFds(mClient2SrvPipeFds[0], mSrv2ClientPipeFds[1],
                                            CommChannelReadCallback, this, kClientId);
    ASSERT_NE(mCommChannel, nullptr);

    mSessionService = ndk::SharedRefBase::make<MockSdvGatewaySession>();
    mServiceDiscoveryAgent = ndk::SharedRefBase::make<MockServiceDiscoveryAgent>();
    mAuthzService = ndk::SharedRefBase::make<MockAuthzService>();
    mDataTunnelAgent = ndk::SharedRefBase::make<MockDataTunnelAgentService>();
    mServiceRegistrationAgent = ndk::SharedRefBase::make<MockServiceRegistrationAgent>();

    ON_CALL(*mSessionService, close()).WillByDefault([]() { return ScopedAStatus::ok(); });
    ON_CALL(*mSessionService, dataTunnelAgent(_))
            .WillByDefault([this](std::shared_ptr<aidl::google::sdv::data_tunnel::IAgentService>*
                                          outResult) {
                *outResult = mDataTunnelAgent;
                return ScopedAStatus::ok();
            });
    // Called on clean up
    ON_CALL(*mDataTunnelAgent, DestroyPublication(_)).WillByDefault([](int32_t) {
        return ScopedAStatus::ok();
    });
    // Called on clean up
    ON_CALL(*mDataTunnelAgent, UnsubscribeFromPublication(_)).WillByDefault([](const int) {
        return ScopedAStatus::ok();
    });
    ON_CALL(*mSessionService, serviceRegistrationAgent(_))
            .WillByDefault([this](std::shared_ptr<aidl::google::sdv::service_discovery::discovery::
                                                          IServiceRegistrationAgent>* outResult) {
                *outResult = mServiceRegistrationAgent;
                return ScopedAStatus::ok();
            });
    // Called on clean up
    ON_CALL(*mServiceRegistrationAgent, unregisterServiceUnit(_))
            .WillByDefault([](const std::string&) { return ScopedAStatus::ok(); });

    // Replace the default service manager with a fake implementation that allows injecting services
    std::call_once(gSmOnce, [&]() {
        gFakeServiceManager = sp<FakeServiceManager>::make();
        android::setDefaultServiceManager(gFakeServiceManager);

        ABinderProcess_setThreadPoolMaxThreadCount(1);
        ABinderProcess_startThreadPool();
    });
    gFakeServiceManager->clear();

    mSdvGatewayService = ndk::SharedRefBase::make<FakeSdvGateway>();
    mSdvGatewayService->mSession = mSessionService;
    auto binder = mSdvGatewayService->asBinder();

    auto addServiceStatus =
            AServiceManager_addService(binder.get(), "google.sdv.gateway.ISdvGateway/default");
    ASSERT_EQ(addServiceStatus, EX_NONE);
}

void SdvGatewayInitClientAndCommsTestBase::TearDown() {
    // mClient.reset();
    if (mClient != nullptr) {
        ASDVGateway_Client_delete(mClient, nullptr);
        mClient = nullptr;
    }
    gFakeServiceManager->clear();

    // The SdvGatewayClient might not be owning the file descriptors. Happens if the test didn't
    // call initComms.
    close(mClient2SrvPipeFds[1]);
    close(mSrv2ClientPipeFds[0]);
}

void SdvGatewayInitClientAndCommsTestBase::ClientNotificationCallback(
        ASDVGateway_ClientNotificationType_t) {}

Notifications<CommChannel::Message> SdvGatewayInitClientAndCommsTestBase::gCommChannelNotifications;

Notifications<ASDVGateway_SubscriptionNotificationData_t>
        SdvGatewayInitClientAndCommsTestBase::gSubscriptionNotifications;
Notifications<ASDVGateway_ClientNotificationType_t>
        SdvGatewayInitClientAndCommsTestBase::gClientNotifications;

void SdvGatewayInitClientAndCommsTestBase::SubscriptionNotification(
        const ASDVGateway_SubscriptionNotificationData_t* notification, void* userData) {
    gSubscriptionNotifications.enqueue(*notification, userData);
}

void SdvGatewayInitClientAndCommsTestBase::ClientNotification(
        ASDVGateway_ClientNotificationType_t notificationType, void* userData) {
    gClientNotifications.enqueue(notificationType, userData);
}

void SdvGatewayInitClientAndCommsTestBase::CommChannelReadCallback(const CommChannel::Message& msg,
                                                                   void* userData, int32_t) {
    gCommChannelNotifications.enqueue(msg, userData);
}

void SdvGatewayInsecureRpcClientTestBase::SetUp() {
    SdvGatewayInitClientAndCommsTestBase::SetUp();

    EXPECT_CALL(*mSessionService, initComms(_)).WillOnce(Return(ScopedAStatus::ok()));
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

    ASSERT_EQ(ASDVGateway_Client_new(&mClient, &mStatus), ASDVGateway_StatusCode_OK);
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    ASSERT_EQ(ASDVGateway_Client_initComms(mClient, &params, nullptr), ASDVGateway_StatusCode_OK);
}

}  // namespace test
}  // namespace android::sdv::gateway::client
