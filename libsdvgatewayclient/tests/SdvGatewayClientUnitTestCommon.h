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

#include "FakeSdvGateway.h"
#include "MockAuthzService.h"
#include "MockDataTunnelAgentService.h"
#include "MockDataTunnelPublication.h"
#include "MockSdvGatewaySession.h"
#include "MockServiceDiscoveryAgent.h"
#include "MockServiceRegistrationAgent.h"
#include "SdvGatewayClientDiscoveryImpl.h"
#include "SdvGatewayClientImpl.h"
#include "StatusWithErrorMsg.h"

#include <aidl/google/sdv/gateway/InitCommsParams.h>
#include <aidl/google/sdv/gateway/PublicKey.h>
#include <aidl/google/sdv/gateway/service_discovery/PublisherUnitMetadata.h>
#include <aidl/google/sdv/gateway/service_discovery/UnitType.h>
#include <android/binder_auto_utils.h>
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

extern android::sp<FakeServiceManager> gFakeServiceManager;

namespace {
constexpr int32_t kClientId = 123;
constexpr int32_t kPublicationId = 3;
constexpr int32_t kPublicationTwoId = 4;
constexpr int32_t kMessageSizeBytes = 64;
constexpr int32_t kMessageCount = 16;
// Default network. Can't be a random number because otherwise android_setprocnetwork will fail.
constexpr int64_t kRpcNetworkHandle = 0;
//
#define kServerValueHolder \
    {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 1, 2}

constexpr ASDVGateway_InitCommsParams_t kInitCommsParams = {
        .packageName = "test.package.name",
        .serviceBundleName = "TestBundle",
        .serviceInstanceName = "default",
};

// Custom matcher that does not check the value of the "linkToDeath" binder.
MATCHER(EqInitCommsParams, "") {
    return arg.sdvPackageName == kInitCommsParams.packageName &&
            arg.serviceBundleName == kInitCommsParams.serviceBundleName &&
            arg.serviceInstanceName == kInitCommsParams.serviceInstanceName;
}
}  // namespace

/**
 * Helper class for receiving and inspecting notifications from the C API's callback functions in a
 * thread safe way.
 */
template <typename T>
class Notifications {
public:
    struct Notification {
        T event;
        void* userData;
    };

    void enqueue(T event, void* userData) {
        std::lock_guard guard(mNotificationsMutex);
        mNotifications.push_back(Notification{.event = event, .userData = userData});
        mNotificationsCondition.notify_all();
    }

    std::vector<Notification> getWithin(std::chrono::milliseconds timeout,
                                        size_t minNotificationsCount = 1) {
        std::vector<Notification> result;
        std::unique_lock guard(mNotificationsMutex);
        mNotificationsCondition.wait_for(guard, timeout, [this, minNotificationsCount]() {
            return mNotifications.size() >= minNotificationsCount;
        });
        std::swap(result, mNotifications);
        return result;
    }

private:
    std::vector<Notification> mNotifications;
    std::mutex mNotificationsMutex;
    std::condition_variable mNotificationsCondition;
};

/**
 * Base class for tests that use a new client.
 */
class SdvGatewayInitClientAndCommsTestBase : public ::testing::Test {
protected:
    void SetUp() override;
    void TearDown() override;

    static void ClientNotificationCallback(ASDVGateway_ClientNotificationType_t);
    static void CommChannelReadCallback(const dt::core::CommChannel::Message& msg, void*, int32_t);

    StatusWithErrorMsg mStatus;

    aidl::google::sdv::identity::ServiceIdentity mOwnServiceIdentity;
    int mClient2SrvPipeFds[2];
    int mSrv2ClientPipeFds[2];

    std::unique_ptr<dt::core::CommChannel> mCommChannel;
    std::shared_ptr<FakeSdvGateway> mSdvGatewayService;
    std::shared_ptr<MockSdvGatewaySession> mSessionService;
    std::shared_ptr<MockServiceDiscoveryAgent> mServiceDiscoveryAgent;
    std::shared_ptr<MockAuthzService> mAuthzService;
    std::shared_ptr<::android::sdv::gateway::test::MockDataTunnelAgentService> mDataTunnelAgent;
    std::shared_ptr<::android::sdv::gateway::test::MockServiceRegistrationAgent>
            mServiceRegistrationAgent;

    // std::unique_ptr<SdvGatewayClientImpl> mClient;
    ASDVGateway_Client* mClient{nullptr};

    static Notifications<dt::core::CommChannel::Message> gCommChannelNotifications;
    static Notifications<ASDVGateway_SubscriptionNotificationData_t> gSubscriptionNotifications;
    static Notifications<ASDVGateway_ClientNotificationType_t> gClientNotifications;

    static void SubscriptionNotification(
            const ASDVGateway_SubscriptionNotificationData_t* notification, void* userData);
    static void ClientNotification(ASDVGateway_ClientNotificationType_t notificationType,
                                   void* userData);
};

/**
 * Base class for tests that use a initialized client and insecure RPC.
 */
class SdvGatewayInsecureRpcClientTestBase : public SdvGatewayInitClientAndCommsTestBase {
protected:
    void SetUp() override;

    aidl::google::sdv::gateway::RpcCredentialsConfigResult mRpcCredentialsConfigResult{
            .useInsecureRpc = true};
};

}  // namespace test
}  // namespace android::sdv::gateway::client
