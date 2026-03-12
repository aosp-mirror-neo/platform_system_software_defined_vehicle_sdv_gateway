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

        // Test are run using the shell
        std::string shell_uid = "2000";

        // Reference configuration
        {
            SdvGatewayResult result;
            Json::Value configJson;
            configJson["propagate_rpc_network_changes_to_data_tunnel"] = false;
            configJson["propagate_rpc_network_changes_to_service_discovery"] = false;
            configJson["allowed_native_packagename"][shell_uid][0] = "a.b";
            configJson["allowed_native_packagename"][shell_uid][1] = "com.android.sdv.gateway.test";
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
            configJson["allowed_native_packagename"][shell_uid][0] = "a.b";
            configJson["allowed_native_packagename"][shell_uid][1] = "com.android.sdv.gateway.test";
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

TEST_F(SdvGatewayContextImplTest, GetRpcNetworkInterfaceNameReturnsNotSupported) {
    auto gatewayContext = SdvGatewayContextImpl(mGatewayConfig, mCommStack, mPackageManagerProxy);

    std::string retIfName;
    auto status = gatewayContext.getRpcNetworkInterfaceName(&retIfName);

    EXPECT_EQ(status.statusCode, SdvGatewayStatusCode::UNIMPLEMENTED);
    EXPECT_THAT(status.errorMessage, HasSubstr("Not supported"));
}

TEST_F(SdvGatewayContextImplTest, SetRpcNetworkHandleReturnsNotSupported) {
    auto gatewayContext = SdvGatewayContextImpl(mGatewayConfig, mCommStack, mPackageManagerProxy);

    auto status = gatewayContext.setRpcNetworkHandle(0xabcd1234ull);

    EXPECT_EQ(status.statusCode, SdvGatewayStatusCode::UNIMPLEMENTED);
    EXPECT_THAT(status.errorMessage, HasSubstr("Not supported"));
}

TEST_F(SdvGatewayContextImplTest, SetNetworkServiceWatcherReturnsNotSupported) {
    auto gatewayContext = SdvGatewayContextImpl(mGatewayConfig, mCommStack, mPackageManagerProxy);
    ndk::SpAIBinder linkToDeathToken(AIBinder_new(kLinkToDeathBinderToken, nullptr));

    auto status = gatewayContext.setNetworkServiceWatcher(linkToDeathToken);

    EXPECT_EQ(status.statusCode, SdvGatewayStatusCode::UNIMPLEMENTED);
    EXPECT_THAT(status.errorMessage, HasSubstr("Not supported"));
}

TEST_F(SdvGatewayContextImplTest, AddRpcNetworkHandleListenerReceivesUpdateEvent) {
    std::shared_ptr<MockSdvGatewaySessionListener> mockSdvGatewaySessionListener =
            ndk::SharedRefBase::make<MockSdvGatewaySessionListener>();
    auto gatewayContext = SdvGatewayContextImpl(mGatewayConfig, mCommStack, mPackageManagerProxy);
    EXPECT_CALL(*mockSdvGatewaySessionListener,
                onEvent(ISdvGatewaySessionListener::EventType::RPC_NETWORK_HANDLE_CHANGED))
            .Times(0);

    gatewayContext.addRpcNetworkHandleListener(mockSdvGatewaySessionListener);
    gatewayContext.setRpcNetworkHandle(0xabcdef123456ull);
    gatewayContext.setRpcNetworkHandle(0x12346abcdefull);
}

TEST_F(SdvGatewayContextImplTest, RemoveRpcNetworkHandleListenerReceivesNoUpdateEvent) {
    std::shared_ptr<MockSdvGatewaySessionListener> mockSdvGatewaySessionListener =
            ndk::SharedRefBase::make<MockSdvGatewaySessionListener>();
    auto gatewayContext = SdvGatewayContextImpl(mGatewayConfig, mCommStack, mPackageManagerProxy);
    EXPECT_CALL(*mockSdvGatewaySessionListener,
                onEvent(ISdvGatewaySessionListener::EventType::RPC_NETWORK_HANDLE_CHANGED))
            .Times(0);

    gatewayContext.addRpcNetworkHandleListener(mockSdvGatewaySessionListener);
    gatewayContext.setRpcNetworkHandle(0xabcdef123456ull);
    gatewayContext.removeRpcNetworkHandleListener(mockSdvGatewaySessionListener);
    gatewayContext.setRpcNetworkHandle(0x123456abcdefull);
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
       RegisterNetworkStateListenerInvokesCarPowerStateChangedForSingleVlan) {
    std::shared_ptr<MockNetworkStateListener> mockNetworkStateListener =
            ndk::SharedRefBase::make<MockNetworkStateListener>();
    InSequence callsExpectedInSpecificOrder;
    EXPECT_CALL(*mockNetworkStateListener, onSdvNetworkHandleChanged(_)).Times(0);
    EXPECT_CALL(*mockNetworkStateListener,
                onCarPowerStateChanged(
                        aidl::google::sdv::privileged::gatewaynetworking::CarPowerState::ON))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));

    auto gatewayContext =
            SdvGatewayContextImpl(mSingleVlanGatewayConfig, mCommStack, mPackageManagerProxy);

    auto status1 = gatewayContext.registerNetworkStateListener(mockNetworkStateListener);
    auto status2 = gatewayContext.onCarPowerStateChanged(
            aidl::google::sdv::privileged::gatewaynetworking::CarPowerState::ON);
    gatewayContext.setRpcNetworkHandle(0xabcd1234ull);

    EXPECT_EQ(status1.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status1.errorMessage, IsEmpty());
    EXPECT_EQ(status2.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status2.errorMessage, IsEmpty());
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
    gatewayContext.setRpcNetworkHandle(0xabcd1234ull);

    EXPECT_EQ(status1.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status1.errorMessage, IsEmpty());
    EXPECT_EQ(status2.statusCode, SdvGatewayStatusCode::OK);
    EXPECT_THAT(status2.errorMessage, IsEmpty());
}

}  // namespace test
}  // namespace android::sdv::gateway
