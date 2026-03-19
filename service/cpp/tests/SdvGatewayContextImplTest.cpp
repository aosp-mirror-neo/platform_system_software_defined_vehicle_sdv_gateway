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
#include "MockBinderDeathRecipient.h"
#include "MockCertificateAuthority.h"
#include "MockDataTunnelAgentService.h"
#include "MockIdentityAgent.h"
#include "MockNetworkStateListener.h"
#include "MockPackageManagerProxy.h"
#include "MockPrivilegedIdentityAgent.h"
#include "MockPrivilegedServiceDiscoveryAgent.h"
#include "MockPrivilegedServiceRegistrationAgent.h"
#include "MockRpcAgent.h"
#include "MockSdvGatewaySessionListener.h"
#include "MockServiceDiscoveryAgent.h"
#include "MockServiceRegistrationAgent.h"
#include "SdvGatewayConfig.h"
#include "SdvGatewayContextImpl.h"
#include "SdvGatewayResult.h"

#include <android/multinetwork.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <json/json.h>

#include <string>
#include <vector>

namespace android::sdv::gateway {
namespace test {

namespace {
using ::aidl::google::sdv::authz::IAuthzService;
using ::aidl::google::sdv::gateway::ISdvGatewaySessionListener;
using ::aidl::google::sdv::gateway::PublicKey;
using ::aidl::google::sdv::gateway::SdvGatewayStatusCode;
using ::aidl::google::sdv::identity::ProcessIdentifier;
using ::aidl::google::sdv::identity::ServiceFqin;
using ::aidl::google::sdv::identity::ServiceIdentity;
using ::aidl::google::sdv::service_discovery::common::RegistrationToken;
using ::aidl::google::sdv::service_discovery::common::metadata::ApplicationMetadata;
using ::aidl::google::sdv::service_discovery::common::metadata::PublisherUnitMetadata;
using ::aidl::google::sdv::service_discovery::discovery::IServiceDiscoveryAgent;
using ::aidl::google::sdv::service_discovery::discovery::IServiceRegistrationAgent;
using ::aidl::google::sdv::service_discovery::discovery::ServiceUnitDefinition;
using ::aidl::google::sdv::service_discovery::discovery::UnitNameParameters;
using ::android::sdv::gateway::SdvGatewayConfig;
using ::testing::_;
using ::testing::ByMove;
using ::testing::DoAll;
using ::testing::ElementsAre;
using ::testing::Eq;
using ::testing::HasSubstr;
using ::testing::InSequence;
using ::testing::IsEmpty;
using ::testing::Mock;
using ::testing::MockFunction;
using ::testing::NotNull;
using ::testing::Optional;
using ::testing::Return;
using ::testing::SaveArg;
using ::testing::SetArgPointee;
using ::testing::TestWithParam;

void* LinkToDeathBinderToken_onCreate(void* args) {
    return args;
}
void LinkToDeathBinderToken_onDestroy(void* /*userData*/) {}
binder_status_t LinkToDeathBinderToken_onTransact(AIBinder*, transaction_code_t, const AParcel*,
                                                  AParcel*) {
    return STATUS_UNKNOWN_ERROR;
}
const AIBinder_Class* kLinkToDeathBinderToken =
        AIBinder_Class_define("LinkToDeathBinderToken", LinkToDeathBinderToken_onCreate,
                              LinkToDeathBinderToken_onDestroy, LinkToDeathBinderToken_onTransact);
}  // namespace

class SdvGatewayContextImplTest : public ::testing::Test {
protected:
    void SetUp() override {
        mPrivilegedIdentityAgent = ndk::SharedRefBase::make<MockPrivilegedIdentityAgent>();
        mPrivilegedServiceDiscoveryAgent =
                ndk::SharedRefBase::make<MockPrivilegedServiceDiscoveryAgent>();
        mPrivilegedServiceRegistrationAgent =
                ndk::SharedRefBase::make<MockPrivilegedServiceRegistrationAgent>();
        mIdentityAgent = ndk::SharedRefBase::make<MockIdentityAgent>();
        mServiceRegistrationAgent = ndk::SharedRefBase::make<MockServiceRegistrationAgent>();
        mServiceDiscoveryAgent = ndk::SharedRefBase::make<MockServiceDiscoveryAgent>();
        mRpcAgent = ndk::SharedRefBase::make<MockRpcAgent>();
        mDataTunnelAgent = ndk::SharedRefBase::make<MockDataTunnelAgentService>();
        mPackageManagerProxy = ndk::SharedRefBase::make<MockPackageManagerProxy>();
        mCertificateAuthority = ndk::SharedRefBase::make<MockCertificateAuthority>();
        mAuthzService = ndk::SharedRefBase::make<MockAuthzService>();

        mCommStack.privilegedIdentityAgent = mPrivilegedIdentityAgent;
        mCommStack.privilegedServiceDiscoveryAgent = mPrivilegedServiceDiscoveryAgent;
        mCommStack.privilegedServiceRegistrationAgent = mPrivilegedServiceRegistrationAgent;
        mCommStack.identityAgent = mIdentityAgent;
        mCommStack.serviceRegistrationAgent = mServiceRegistrationAgent;
        mCommStack.serviceDiscoveryAgent = mServiceDiscoveryAgent;
        mCommStack.rpcAgent = mRpcAgent;
        mCommStack.dataTunnelAgent = mDataTunnelAgent;
        mCommStack.certificateAuthority = mCertificateAuthority;
        mCommStack.authzService = mAuthzService;

        ON_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
                .WillByDefault([](std::vector<int32_t> /* uids */,
                                  std::vector<std::string>* fetchedNames) {
                    *fetchedNames = {"com.google.sdv.gateway.networking"};
                    return ndk::ScopedAStatus::ok();
                });

        // Reference configuration
        {
            SdvGatewayResult result;
            Json::Value configJson;
            configJson["propagate_rpc_network_changes_to_data_tunnel"] = false;
            configJson["propagate_rpc_network_changes_to_service_discovery"] = false;
            configJson["allowed_native_packagename"]["-1"][0] = "a.b";
            configJson["allowed_native_packagename"]["-1"][1] = "c.d.*";
            configJson["allowed_native_packagename"]["-1"][2] = "com.android.sdv.gateway.test";
            configJson["allowed_native_packagename"]["99999"][0] = "x.y.z";
            configJson["allowed_native_packagename"][std::to_string(AIBinder_getCallingUid())][0] =
                    "u.v.w";
            Json::StreamWriterBuilder jsonBuilder;
            auto maybeConfig =
                    SdvGatewayConfig::createFromJson(Json::writeString(jsonBuilder, configJson),
                                                     &result);
            ASSERT_TRUE(maybeConfig.has_value());
            ASSERT_TRUE(result.isOk());
            mGatewayConfig = *maybeConfig;
        }
        // Single VLAN configuration
        {
            SdvGatewayResult result;
            Json::Value configJson;
            configJson["propagate_rpc_network_changes_to_data_tunnel"] = true;
            configJson["propagate_rpc_network_changes_to_service_discovery"] = true;
            configJson["allowed_native_packagename"]["-1"][0] = "a.b";
            configJson["allowed_native_packagename"]["-1"][1] = "c.d.*";
            configJson["allowed_native_packagename"]["-1"][2] = "com.android.sdv.gateway.test";
            configJson["allowed_native_packagename"]["99999"][0] = "x.y.z";
            configJson["allowed_native_packagename"][std::to_string(AIBinder_getCallingUid())][0] =
                    "u.v.w";
            Json::StreamWriterBuilder jsonBuilder;
            auto maybeConfig =
                    SdvGatewayConfig::createFromJson(Json::writeString(jsonBuilder, configJson),
                                                     &result);
            ASSERT_TRUE(maybeConfig.has_value());
            ASSERT_TRUE(result.isOk());
            mSingleVlanGatewayConfig = *maybeConfig;
        }
    }

    std::shared_ptr<MockPrivilegedIdentityAgent> mPrivilegedIdentityAgent;
    std::shared_ptr<MockPrivilegedServiceDiscoveryAgent> mPrivilegedServiceDiscoveryAgent;
    std::shared_ptr<MockPrivilegedServiceRegistrationAgent> mPrivilegedServiceRegistrationAgent;
    std::shared_ptr<MockIdentityAgent> mIdentityAgent;
    std::shared_ptr<MockServiceRegistrationAgent> mServiceRegistrationAgent;
    std::shared_ptr<MockServiceDiscoveryAgent> mServiceDiscoveryAgent;
    std::shared_ptr<MockRpcAgent> mRpcAgent;
    std::shared_ptr<MockDataTunnelAgentService> mDataTunnelAgent;
    std::shared_ptr<MockPackageManagerProxy> mPackageManagerProxy;
    std::shared_ptr<MockCertificateAuthority> mCertificateAuthority;
    std::shared_ptr<MockAuthzService> mAuthzService;

    CommStackForGateway mCommStack;

    SdvGatewayConfig mGatewayConfig;
    SdvGatewayConfig mSingleVlanGatewayConfig;
};

TEST_F(SdvGatewayContextImplTest, PmProxyServiceReturnsService) {
    auto gatewayContext = SdvGatewayContextImpl(mGatewayConfig, mCommStack, mPackageManagerProxy);

    EXPECT_EQ(gatewayContext.pmProxyService(), mPackageManagerProxy);
}

TEST_F(SdvGatewayContextImplTest, CommStackReturnsCommStackServices) {
    auto gatewayContext = SdvGatewayContextImpl(mGatewayConfig, mCommStack, mPackageManagerProxy);

    // Only pick one member to verify commStack is set.
    EXPECT_EQ(gatewayContext.commStack().serviceRegistrationAgent,
              mCommStack.serviceRegistrationAgent);
}

TEST_F(SdvGatewayContextImplTest, GetRpcNetworkInterfaceNameReturnsInterfaceNameOnSuccess) {
    std::string ifName = "test-if";
    EXPECT_CALL(*mRpcAgent, getNetworkInterfaceName(_))
            .WillOnce(DoAll(SetArgPointee<0>(ifName), Return(ByMove(ndk::ScopedAStatus::ok()))));
    auto gatewayContext = SdvGatewayContextImpl(mGatewayConfig, mCommStack, mPackageManagerProxy);

    std::string retIfName;
    auto status = gatewayContext.getRpcNetworkInterfaceName(&retIfName);

    EXPECT_EQ(status.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status.errorMessage, IsEmpty());
    EXPECT_EQ(retIfName, "test-if");
}

TEST_F(SdvGatewayContextImplTest,
       GetRpcNetworkInterfaceNameReturnsFailureDueToErrorInGetNetworkInterfaceName) {
    EXPECT_CALL(*mRpcAgent, getNetworkInterfaceName(_))
            .WillOnce(DoAll(Return(ByMove(ndk::ScopedAStatus::fromExceptionCode(-1)))));
    auto gatewayContext = SdvGatewayContextImpl(mGatewayConfig, mCommStack, mPackageManagerProxy);

    std::string retIfName;
    auto status = gatewayContext.getRpcNetworkInterfaceName(&retIfName);

    EXPECT_EQ(status.statusCode, SdvGatewayStatusCode::INTERNAL);
    EXPECT_THAT(status.errorMessage, "RPC Agent failed to return a valid network interface name");
}

TEST_F(SdvGatewayContextImplTest,
       GetRpcNetworkInterfaceNameReturnsFailureDueToErrorInGetNamesForUids) {
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::fromExceptionCode(-1))));

    auto gatewayContext = SdvGatewayContextImpl(mGatewayConfig, mCommStack, mPackageManagerProxy);

    std::string retIfName;
    auto status = gatewayContext.getRpcNetworkInterfaceName(&retIfName);

    EXPECT_EQ(status.statusCode, SdvGatewayStatusCode::INTERNAL);
    EXPECT_THAT(status.errorMessage, HasSubstr("Failed to getNamesForUids"));
}

TEST_F(SdvGatewayContextImplTest,
       GetRpcNetworkInterfaceNameReturnsFailureDueToIncorrectNumberOfNames) {
    std::vector<std::string> listOfPackageNames{"com.google.sdv.package1",
                                                "com.google.sdv.package2"};

    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(listOfPackageNames),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));

    auto gatewayContext = SdvGatewayContextImpl(mGatewayConfig, mCommStack, mPackageManagerProxy);

    std::string retIfName;
    auto status = gatewayContext.getRpcNetworkInterfaceName(&retIfName);

    EXPECT_EQ(status.statusCode, SdvGatewayStatusCode::INTERNAL);
    EXPECT_THAT(status.errorMessage,
                HasSubstr("Package manager fetched incorrect number of names"));
}

TEST_F(SdvGatewayContextImplTest,
       GetRpcNetworkInterfaceNameReturnsPermissionDeninedForUnauthorizedApp) {
    std::vector<std::string> unauthorizedApp = {"a.b.c"};
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(unauthorizedApp),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    auto gatewayContext = SdvGatewayContextImpl(mGatewayConfig, mCommStack, mPackageManagerProxy);

    std::string retIfName;
    auto status = gatewayContext.getRpcNetworkInterfaceName(&retIfName);

    EXPECT_EQ(status.statusCode, SdvGatewayStatusCode::PERMISSION_DENIED);
    EXPECT_THAT(status.errorMessage, "a.b.c is not authorized");
}

TEST_F(SdvGatewayContextImplTest, SetRpcNetworkHandleReturnsPermissionDeninedForUnauthorizedApp) {
    std::vector<std::string> unauthorizedApp = {"a.b.c"};
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(unauthorizedApp),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    auto gatewayContext = SdvGatewayContextImpl(mGatewayConfig, mCommStack, mPackageManagerProxy);

    auto status = gatewayContext.setRpcNetworkHandle(0xabcd1234ull);

    EXPECT_EQ(status.statusCode, SdvGatewayStatusCode::PERMISSION_DENIED);
    EXPECT_THAT(status.errorMessage, "a.b.c is not authorized");
}

TEST_F(SdvGatewayContextImplTest, GetRpcNetworkHandleReturnsPreviouslySetValue) {
    auto gatewayContext = SdvGatewayContextImpl(mGatewayConfig, mCommStack, mPackageManagerProxy);

    int64_t netHandle;
    auto status1 = gatewayContext.setRpcNetworkHandle(0xabcdef123456ull);
    auto status2 = gatewayContext.getRpcNetworkHandle(&netHandle);

    EXPECT_EQ(status1.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status1.errorMessage, IsEmpty());
    EXPECT_EQ(status2.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status2.errorMessage, IsEmpty());
    EXPECT_EQ(netHandle, 0xabcdef123456);
}

TEST_F(SdvGatewayContextImplTest, GetRpcNetworkHandleFailedWhenNoHandle) {
    auto gatewayContext = SdvGatewayContextImpl(mGatewayConfig, mCommStack, mPackageManagerProxy);

    int64_t netHandle;
    auto status = gatewayContext.getRpcNetworkHandle(&netHandle);

    EXPECT_EQ(status.statusCode, SdvGatewayStatusCode::UNAVAILABLE);
    EXPECT_EQ(status.errorMessage, "RPC network handle not yet available");
}

TEST_F(SdvGatewayContextImplTest, AddRpcNetworkHandleListenerReceivesUpdateEvent) {
    std::shared_ptr<MockSdvGatewaySessionListener> mockSdvGatewaySessionListener =
            ndk::SharedRefBase::make<MockSdvGatewaySessionListener>();
    auto gatewayContext = SdvGatewayContextImpl(mGatewayConfig, mCommStack, mPackageManagerProxy);
    EXPECT_CALL(*mockSdvGatewaySessionListener,
                onEvent(ISdvGatewaySessionListener::EventType::RPC_NETWORK_HANDLE_CHANGED))
            .Times(2)
            .WillRepeatedly(
                    [](ISdvGatewaySessionListener::EventType) { return ndk::ScopedAStatus::ok(); });

    int64_t netHandle;
    gatewayContext.addRpcNetworkHandleListener(mockSdvGatewaySessionListener);
    auto status = gatewayContext.setRpcNetworkHandle(0xabcdef123456ull);
    gatewayContext.setRpcNetworkHandle(0x12346abcdefull);

    EXPECT_EQ(status.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status.errorMessage, IsEmpty());
}

TEST_F(SdvGatewayContextImplTest, RemoveRpcNetworkHandleListenerReceivesNoUpdateEvent) {
    std::shared_ptr<MockSdvGatewaySessionListener> mockSdvGatewaySessionListener =
            ndk::SharedRefBase::make<MockSdvGatewaySessionListener>();
    auto gatewayContext = SdvGatewayContextImpl(mGatewayConfig, mCommStack, mPackageManagerProxy);
    EXPECT_CALL(*mockSdvGatewaySessionListener,
                onEvent(ISdvGatewaySessionListener::EventType::RPC_NETWORK_HANDLE_CHANGED))
            .Times(1)
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));

    int64_t netHandle;
    gatewayContext.addRpcNetworkHandleListener(mockSdvGatewaySessionListener);
    auto status1 = gatewayContext.setRpcNetworkHandle(0xabcdef123456ull);
    gatewayContext.removeRpcNetworkHandleListener(mockSdvGatewaySessionListener);
    auto status2 = gatewayContext.setRpcNetworkHandle(0x123456abcdefull);

    EXPECT_EQ(status1.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status1.errorMessage, IsEmpty());
    EXPECT_EQ(status2.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status2.errorMessage, IsEmpty());
}

TEST_F(SdvGatewayContextImplTest, OnCarPowerStateChangedInvokesCallback) {
    MockFunction<void(aidl::google::sdv::privileged::gatewaynetworking::CarPowerState)>
            carPowerStateChangedCallback;
    auto gatewayContext = SdvGatewayContextImpl(mGatewayConfig, mCommStack, mPackageManagerProxy);
    EXPECT_CALL(carPowerStateChangedCallback,
                Call(aidl::google::sdv::privileged::gatewaynetworking::CarPowerState::ON));

    gatewayContext.setOnCarPowerStateChangedCallback(carPowerStateChangedCallback.AsStdFunction());
    gatewayContext.onCarPowerStateChanged(
            aidl::google::sdv::privileged::gatewaynetworking::CarPowerState::ON);
}

TEST_F(SdvGatewayContextImplTest,
       RegisterNetworkStateListenerInvokesNetworkHandleAndCarPowerStateChangedForSingleVlan) {
    std::shared_ptr<MockNetworkStateListener> mockNetworkStateListener =
            ndk::SharedRefBase::make<MockNetworkStateListener>();
    InSequence callsExpectedInSpecificOrder;
    EXPECT_CALL(*mockNetworkStateListener, onSdvNetworkHandleChanged(NETWORK_UNSPECIFIED))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));
    EXPECT_CALL(*mockNetworkStateListener,
                onCarPowerStateChanged(
                        aidl::google::sdv::privileged::gatewaynetworking::CarPowerState::ON))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));
    EXPECT_CALL(*mockNetworkStateListener, onSdvNetworkHandleChanged(0xabcd1234ull))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));

    auto gatewayContext =
            SdvGatewayContextImpl(mSingleVlanGatewayConfig, mCommStack, mPackageManagerProxy);

    auto status1 = gatewayContext.registerNetworkStateListener(mockNetworkStateListener);
    auto status2 = gatewayContext.onCarPowerStateChanged(
            aidl::google::sdv::privileged::gatewaynetworking::CarPowerState::ON);
    auto status3 = gatewayContext.setRpcNetworkHandle(0xabcd1234ull);

    EXPECT_EQ(status1.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status1.errorMessage, IsEmpty());
    EXPECT_EQ(status2.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status2.errorMessage, IsEmpty());
    EXPECT_EQ(status3.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status3.errorMessage, IsEmpty());
}

TEST_F(SdvGatewayContextImplTest, RegisterNetworkStateListenerOnlyInvokesOnCarPowerStateChanged) {
    std::shared_ptr<MockNetworkStateListener> mockNetworkStateListener =
            ndk::SharedRefBase::make<MockNetworkStateListener>();
    EXPECT_CALL(*mockNetworkStateListener, onSdvNetworkHandleChanged(_)).Times(0);
    EXPECT_CALL(*mockNetworkStateListener,
                onCarPowerStateChanged(
                        aidl::google::sdv::privileged::gatewaynetworking::CarPowerState::ON))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));

    auto gatewayContext = SdvGatewayContextImpl(mGatewayConfig, mCommStack, mPackageManagerProxy);

    auto status1 = gatewayContext.registerNetworkStateListener(mockNetworkStateListener);
    auto status2 = gatewayContext.onCarPowerStateChanged(
            aidl::google::sdv::privileged::gatewaynetworking::CarPowerState::ON);
    auto status3 = gatewayContext.setRpcNetworkHandle(0xabcd1234ull);

    EXPECT_EQ(status1.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status1.errorMessage, IsEmpty());
    EXPECT_EQ(status2.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status2.errorMessage, IsEmpty());
    EXPECT_EQ(status3.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status3.errorMessage, IsEmpty());
}

class SdvGatewayContextNetworkServiceWatcherTest : public SdvGatewayContextImplTest {
protected:
    void SetUp() override {
        SdvGatewayContextImplTest::SetUp();
        mMockBinderDeathRecipient = std::make_shared<MockBinderDeathRecipient>();
        MockBinderDeathRecipient::setWeakInstance(mMockBinderDeathRecipient);
        mFakeDeathRecipient = reinterpret_cast<AIBinder_DeathRecipient*>(1234567);
        mOnDeathCallback = nullptr;
        mOnUnlinkedCallback = nullptr;

        EXPECT_CALL(*mMockBinderDeathRecipient, AIBinder_DeathRecipient_new(_))
                .WillOnce(DoAll(SaveArg<0>(&mOnDeathCallback), Return(mFakeDeathRecipient)));
        EXPECT_CALL(*mMockBinderDeathRecipient,
                    AIBinder_DeathRecipient_setOnUnlinked(mFakeDeathRecipient, _))
                .WillOnce(SaveArg<1>(&mOnUnlinkedCallback));
        EXPECT_CALL(*mMockBinderDeathRecipient,
                    AIBinder_DeathRecipient_delete(mFakeDeathRecipient));
    }

    std::shared_ptr<MockBinderDeathRecipient> mMockBinderDeathRecipient;
    AIBinder_DeathRecipient* mFakeDeathRecipient;
    AIBinder_DeathRecipient_onBinderDied mOnDeathCallback;
    AIBinder_DeathRecipient_onBinderUnlinked mOnUnlinkedCallback;
};

TEST_F(SdvGatewayContextNetworkServiceWatcherTest, BinderDiedAndUnlinkedAreSet) {
    ASSERT_EQ(mOnDeathCallback, nullptr);
    ASSERT_EQ(mOnUnlinkedCallback, nullptr);
    auto unused = SdvGatewayContextImpl(mSingleVlanGatewayConfig, mCommStack, mPackageManagerProxy);
    ASSERT_NE(mOnDeathCallback, nullptr);
    ASSERT_NE(mOnUnlinkedCallback, nullptr);
}

TEST_F(SdvGatewayContextNetworkServiceWatcherTest, InvalidBinderOnDeathAndUnlinkedCallsAreIgnored) {
    auto gatewayContext = std::make_unique<SdvGatewayContextImpl>(mSingleVlanGatewayConfig,
                                                                  mCommStack, mPackageManagerProxy);

    // unexpected binder callbacks are ignored.
    mOnDeathCallback(nullptr);
    mOnUnlinkedCallback(nullptr);
    mOnDeathCallback((void*)1);
    mOnUnlinkedCallback((void*)1);

    gatewayContext.reset();

    // All binder callbacks triggered after the context is deleted must be ignored.
    mOnDeathCallback(nullptr);
    mOnUnlinkedCallback(nullptr);
    mOnDeathCallback((void*)1);
    mOnUnlinkedCallback((void*)1);
}

TEST_F(SdvGatewayContextNetworkServiceWatcherTest,
       NetworkStateListenerCalledWhenSettingNetworkServiceWatcher) {
    ndk::SpAIBinder linkToDeathToken(AIBinder_new(kLinkToDeathBinderToken, nullptr));
    std::shared_ptr<MockNetworkStateListener> mockNetworkStateListener =
            ndk::SharedRefBase::make<MockNetworkStateListener>();
    void* cookie = nullptr;

    EXPECT_CALL(*mMockBinderDeathRecipient, AIBinder_linkToDeath(_, mFakeDeathRecipient, _))
            .WillOnce(DoAll(SaveArg<2>(&cookie), Return(STATUS_OK)));
    EXPECT_CALL(*mMockBinderDeathRecipient, AIBinder_unlinkToDeath(_, mFakeDeathRecipient, _))
            .WillOnce(Return(STATUS_OK));
    EXPECT_CALL(*mockNetworkStateListener, onSdvNetworkHandleChanged(NETWORK_UNSPECIFIED))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));

    auto gatewayContext = std::make_unique<SdvGatewayContextImpl>(mSingleVlanGatewayConfig,
                                                                  mCommStack, mPackageManagerProxy);

    auto status1 = gatewayContext->registerNetworkStateListener(mockNetworkStateListener);
    auto status2 = gatewayContext->setNetworkServiceWatcher(linkToDeathToken);

    EXPECT_EQ(status1.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status1.errorMessage, IsEmpty());
    EXPECT_EQ(status2.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status2.errorMessage, IsEmpty());
}

TEST_F(SdvGatewayContextNetworkServiceWatcherTest,
       NetworkStateListenerNotifiesOfNetworkDisconnectWhenNetworkingServiceBinderDies) {
    ndk::SpAIBinder linkToDeathToken(AIBinder_new(kLinkToDeathBinderToken, nullptr));
    std::shared_ptr<MockNetworkStateListener> mockNetworkStateListener =
            ndk::SharedRefBase::make<MockNetworkStateListener>();
    void* cookie = nullptr;

    EXPECT_CALL(*mMockBinderDeathRecipient, AIBinder_linkToDeath(_, mFakeDeathRecipient, _))
            .WillOnce(DoAll(SaveArg<2>(&cookie), Return(STATUS_OK)));
    EXPECT_CALL(*mMockBinderDeathRecipient, AIBinder_unlinkToDeath(_, mFakeDeathRecipient, _))
            .WillOnce(Return(STATUS_DEAD_OBJECT));
    EXPECT_CALL(*mockNetworkStateListener, onSdvNetworkHandleChanged(0xabcd1234ull))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));

    auto gatewayContext = std::make_unique<SdvGatewayContextImpl>(mSingleVlanGatewayConfig,
                                                                  mCommStack, mPackageManagerProxy);
    auto status1 = gatewayContext->setRpcNetworkHandle(0xabcd1234ull);
    auto status2 = gatewayContext->registerNetworkStateListener(mockNetworkStateListener);
    auto status3 = gatewayContext->setNetworkServiceWatcher(linkToDeathToken);

    EXPECT_EQ(status1.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status1.errorMessage, IsEmpty());
    EXPECT_EQ(status2.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status2.errorMessage, IsEmpty());
    EXPECT_EQ(status3.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status3.errorMessage, IsEmpty());

    Mock::VerifyAndClearExpectations(mockNetworkStateListener.get());
    EXPECT_CALL(*mockNetworkStateListener, onSdvNetworkHandleChanged(NETWORK_UNSPECIFIED))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));
    mOnDeathCallback(cookie);
}

TEST_F(SdvGatewayContextNetworkServiceWatcherTest,
       NetworkStateListenerDoesNotNotifyWhenWatcherIsCleared) {
    ndk::SpAIBinder linkToDeathToken(AIBinder_new(kLinkToDeathBinderToken, nullptr));
    std::shared_ptr<MockNetworkStateListener> mockNetworkStateListener =
            ndk::SharedRefBase::make<MockNetworkStateListener>();
    void* cookie = nullptr;

    EXPECT_CALL(*mMockBinderDeathRecipient, AIBinder_linkToDeath(_, mFakeDeathRecipient, _))
            .WillOnce(DoAll(SaveArg<2>(&cookie), Return(STATUS_OK)));
    EXPECT_CALL(*mMockBinderDeathRecipient, AIBinder_unlinkToDeath(_, mFakeDeathRecipient, _))
            .WillOnce(Return(STATUS_OK));
    EXPECT_CALL(*mockNetworkStateListener, onSdvNetworkHandleChanged(0xabcd1234ull))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));

    auto gatewayContext = std::make_unique<SdvGatewayContextImpl>(mSingleVlanGatewayConfig,
                                                                  mCommStack, mPackageManagerProxy);
    auto status1 = gatewayContext->setRpcNetworkHandle(0xabcd1234ull);
    auto status2 = gatewayContext->registerNetworkStateListener(mockNetworkStateListener);
    auto status3 = gatewayContext->setNetworkServiceWatcher(linkToDeathToken);
    // Clear the binder
    auto status4 = gatewayContext->setNetworkServiceWatcher(ndk::SpAIBinder{});

    EXPECT_EQ(status1.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status1.errorMessage, IsEmpty());
    EXPECT_EQ(status2.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status2.errorMessage, IsEmpty());
    EXPECT_EQ(status3.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status3.errorMessage, IsEmpty());
    EXPECT_EQ(status4.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status4.errorMessage, IsEmpty());

    Mock::VerifyAndClearExpectations(mockNetworkStateListener.get());
    EXPECT_CALL(*mockNetworkStateListener, onSdvNetworkHandleChanged(_)).Times(0);
    mOnDeathCallback(cookie);
}

TEST_F(SdvGatewayContextNetworkServiceWatcherTest,
       NetworkStateListenerDoesNotNotifyWhenWatcherIsClearedAndNetworkServiceDies) {
    ndk::SpAIBinder linkToDeathToken(AIBinder_new(kLinkToDeathBinderToken, nullptr));
    std::shared_ptr<MockNetworkStateListener> mockNetworkStateListener =
            ndk::SharedRefBase::make<MockNetworkStateListener>();
    void* cookie = nullptr;

    EXPECT_CALL(*mMockBinderDeathRecipient, AIBinder_linkToDeath(_, mFakeDeathRecipient, _))
            .WillOnce(DoAll(SaveArg<2>(&cookie), Return(STATUS_OK)));
    EXPECT_CALL(*mMockBinderDeathRecipient, AIBinder_unlinkToDeath(_, mFakeDeathRecipient, _))
            .WillOnce(Return(STATUS_DEAD_OBJECT));
    EXPECT_CALL(*mockNetworkStateListener, onSdvNetworkHandleChanged(0xabcd1234ull))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));

    auto gatewayContext = std::make_unique<SdvGatewayContextImpl>(mSingleVlanGatewayConfig,
                                                                  mCommStack, mPackageManagerProxy);
    auto status1 = gatewayContext->setRpcNetworkHandle(0xabcd1234ull);
    auto status2 = gatewayContext->registerNetworkStateListener(mockNetworkStateListener);
    auto status3 = gatewayContext->setNetworkServiceWatcher(linkToDeathToken);
    // Clear the Binder for watching the network service death.
    auto status4 = gatewayContext->setNetworkServiceWatcher(ndk::SpAIBinder{});

    EXPECT_EQ(status1.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status1.errorMessage, IsEmpty());
    EXPECT_EQ(status2.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status2.errorMessage, IsEmpty());
    EXPECT_EQ(status3.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status3.errorMessage, IsEmpty());
    EXPECT_EQ(status4.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status4.errorMessage, IsEmpty());

    Mock::VerifyAndClearExpectations(mockNetworkStateListener.get());
    EXPECT_CALL(*mockNetworkStateListener, onSdvNetworkHandleChanged(_)).Times(0);
    // Simulate a notification for the old binder that was cleared. The Binder notifications are
    // asynchronous and could arrive during/after an AIBinder_unlinkToDeath call.
    mOnDeathCallback(cookie);
}

TEST_F(SdvGatewayContextNetworkServiceWatcherTest,
       NetworkStateListenerNotifiesOfNetworkDisconnectWhenTheNetworkingServiceBinderDies) {
    ndk::SpAIBinder linkToDeathToken(AIBinder_new(kLinkToDeathBinderToken, nullptr));
    std::shared_ptr<MockNetworkStateListener> mockNetworkStateListener =
            ndk::SharedRefBase::make<MockNetworkStateListener>();
    void* cookie = nullptr;

    EXPECT_CALL(*mMockBinderDeathRecipient, AIBinder_linkToDeath(_, mFakeDeathRecipient, _))
            .WillOnce(DoAll(SaveArg<2>(&cookie), Return(STATUS_OK)));
    EXPECT_CALL(*mMockBinderDeathRecipient, AIBinder_unlinkToDeath(_, mFakeDeathRecipient, _))
            .WillOnce(Return(STATUS_DEAD_OBJECT));
    EXPECT_CALL(*mockNetworkStateListener, onSdvNetworkHandleChanged(0xabcd1234ull))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));

    auto gatewayContext = std::make_unique<SdvGatewayContextImpl>(mSingleVlanGatewayConfig,
                                                                  mCommStack, mPackageManagerProxy);
    auto status1 = gatewayContext->setRpcNetworkHandle(0xabcd1234ull);
    auto status2 = gatewayContext->registerNetworkStateListener(mockNetworkStateListener);
    auto status3 = gatewayContext->setNetworkServiceWatcher(linkToDeathToken);

    EXPECT_EQ(status1.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status1.errorMessage, IsEmpty());
    EXPECT_EQ(status2.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status2.errorMessage, IsEmpty());
    EXPECT_EQ(status3.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status3.errorMessage, IsEmpty());

    Mock::VerifyAndClearExpectations(mockNetworkStateListener.get());
    EXPECT_CALL(*mockNetworkStateListener, onSdvNetworkHandleChanged(NETWORK_UNSPECIFIED))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));
    mOnDeathCallback(cookie);
}

TEST_F(SdvGatewayContextNetworkServiceWatcherTest,
       NetworkStateListenerNotifiesOfNetworkDisconnectWhenTheLastNetworkingServiceBinderDies) {
    ndk::SpAIBinder linkToDeathTokenFirst(AIBinder_new(kLinkToDeathBinderToken, nullptr));
    ndk::SpAIBinder linkToDeathTokenLast(AIBinder_new(kLinkToDeathBinderToken, nullptr));
    std::shared_ptr<MockNetworkStateListener> mockNetworkStateListener =
            ndk::SharedRefBase::make<MockNetworkStateListener>();
    void* cookie = nullptr;

    // When setting a second watcher, the first binder is unlinked.
    EXPECT_CALL(*mMockBinderDeathRecipient, AIBinder_linkToDeath(_, mFakeDeathRecipient, _))
            .Times(2)
            .WillRepeatedly(DoAll(SaveArg<2>(&cookie), Return(STATUS_OK)));
    EXPECT_CALL(*mMockBinderDeathRecipient, AIBinder_unlinkToDeath(_, mFakeDeathRecipient, _))
            .Times(2)
            .WillRepeatedly(Return(STATUS_OK));
    EXPECT_CALL(*mockNetworkStateListener, onSdvNetworkHandleChanged(0xabcd1234ull))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));

    auto gatewayContext = std::make_unique<SdvGatewayContextImpl>(mSingleVlanGatewayConfig,
                                                                  mCommStack, mPackageManagerProxy);
    auto status1 = gatewayContext->setRpcNetworkHandle(0xabcd1234ull);
    auto status2 = gatewayContext->registerNetworkStateListener(mockNetworkStateListener);
    auto status3 = gatewayContext->setNetworkServiceWatcher(linkToDeathTokenFirst);

    EXPECT_EQ(status1.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status1.errorMessage, IsEmpty());
    EXPECT_EQ(status2.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status2.errorMessage, IsEmpty());
    EXPECT_EQ(status3.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status3.errorMessage, IsEmpty());

    Mock::VerifyAndClearExpectations(mockNetworkStateListener.get());
    EXPECT_CALL(*mockNetworkStateListener, onSdvNetworkHandleChanged(NETWORK_UNSPECIFIED))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));

    auto status4 = gatewayContext->setNetworkServiceWatcher(linkToDeathTokenLast);
    EXPECT_EQ(status4.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status4.errorMessage, IsEmpty());
    mOnDeathCallback(cookie);
}

}  // namespace test
}  // namespace android::sdv::gateway
