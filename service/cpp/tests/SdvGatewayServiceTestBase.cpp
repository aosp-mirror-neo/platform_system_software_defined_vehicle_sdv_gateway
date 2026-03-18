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

#include "SdvGatewayServiceTestBase.h"

#include "SdvGatewayService.h"

#include <aidl/google/sdv/gateway/ISdvGateway.h>
#include <aidl/google/sdv/privileged/gatewaynetworking/CarPowerState.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>
#include <fakeservicemanager/FakeServiceManager.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <json/json.h>

#include <CarPowerStateReportSupport.h>

#include <chrono>
#include <string>
#include <vector>

namespace android::sdv::gateway {
namespace test {

namespace {
using ::aidl::google::sdv::gateway::ISdvGateway;
using ::aidl::google::sdv::identity::ProcessIdentifier;
using ::aidl::google::sdv::identity::ServiceIdentity;
using ::aidl::google::sdv::privileged::gatewaynetworking::CarPowerState;
using ::aidl::google::sdv::privileged::gatewaynetworking::IPrivilegedGatewayNetworking;
using ::testing::_;
using ::testing::NotNull;

sp<FakeServiceManager> gFakeServiceManager;
std::once_flag gSmOnce;

void handleCarPowerStateChange(CarPowerState /*newPowerState*/) {
    // No Op: Not under test here
}
}  // namespace

/**
 * Base class for tests that use a new client.
 */
void SdvGatewayServiceTestBase::SetUp() {
    std::call_once(gSmOnce, [&]() {
        gFakeServiceManager = sp<FakeServiceManager>::make();
        android::setDefaultServiceManager(gFakeServiceManager);

        ABinderProcess_setThreadPoolMaxThreadCount(1);
        ABinderProcess_startThreadPool();
    });
    gFakeServiceManager->clear();

    // Create mock AIDL services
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

    ON_CALL(*mIdentityAgent, findIdentityByProcess(_, _))
            .WillByDefault([](const ProcessIdentifier& /* caller process id */,
                              std::optional<ServiceIdentity>* serviceIdentity) {
                *serviceIdentity = std::nullopt;
                return ndk::ScopedAStatus::ok();
            });
}

void SdvGatewayServiceTestBase::TearDown() {
    google::sdv::gateway::shutdownAllSdvGatewayServices(/* dtAgentShutdownFunc */ []() {});
}

std::string SdvGatewayServiceTestBase::createValidJsonConfigurationString() {
    Json::Value configJson;
    configJson["propagate_rpc_network_changes_to_data_tunnel"] = "false";
    configJson["propagate_rpc_network_changes_to_service_discovery"] = "false";
    // Test are run using the shell
    std::string shell_uid = "2000";
    configJson["allowed_native_packagename"][shell_uid][0] = "a.b";
    configJson["allowed_native_packagename"][shell_uid][1] = "com.android.sdv.gateway.test";
    configJson["allowed_native_packagename"]["99999"][0] = "x.y.z";
    configJson["allowed_native_packagename"][std::to_string(AIBinder_getCallingUid())][0] = "u.v.w";

    Json::StreamWriterBuilder jsonBuilder;
    return Json::writeString(jsonBuilder, configJson);
}

void SdvGatewayServiceTestBase::startAgentsExceptDt() {
    auto addAuthzServiceStatus =
            AServiceManager_addService(mAuthzService->asBinder().get(),
                                       "google.sdv.authz.IAuthzService/default");
    ASSERT_EQ(addAuthzServiceStatus, EX_NONE);

    auto addServiceRegistrationAgentStatus =
            AServiceManager_addService(mServiceRegistrationAgent->asBinder().get(),
                                       "google.sdv.service_discovery.discovery."
                                       "IServiceRegistrationAgent/default");
    ASSERT_EQ(addServiceRegistrationAgentStatus, EX_NONE);

    auto addServiceDiscoveryAgentStatus =
            AServiceManager_addService(mServiceDiscoveryAgent->asBinder().get(),
                                       "google.sdv.service_discovery.discovery."
                                       "IServiceDiscoveryAgent/default");
    ASSERT_EQ(addServiceDiscoveryAgentStatus, EX_NONE);

    auto addPrivilegedServiceDiscoveryAgentStatus =
            AServiceManager_addService(mPrivilegedServiceDiscoveryAgent->asBinder().get(),
                                       "google.sdv.privileged.service_discovery."
                                       "IPrivilegedServiceDiscoveryAgent/default");
    ASSERT_EQ(addPrivilegedServiceDiscoveryAgentStatus, EX_NONE);

    auto addIdentityAgentStatus =
            AServiceManager_addService(mIdentityAgent->asBinder().get(),
                                       "google.sdv.identity.IIdentityAgent/default");
    ASSERT_EQ(addIdentityAgentStatus, EX_NONE);

    auto addRpcAgentStatus = AServiceManager_addService(mRpcAgent->asBinder().get(),
                                                        "google.sdv.rpc.IRpcAgent/default");
    ASSERT_EQ(addRpcAgentStatus, EX_NONE);

    auto addPriviledIdentityAgentStatus =
            AServiceManager_addService(mPrivilegedIdentityAgent->asBinder().get(),
                                       "google.sdv.privileged.identity."
                                       "IPrivilegedIdentityAgent/"
                                       "default");
    ASSERT_EQ(addPriviledIdentityAgentStatus, EX_NONE);

    auto addPrivilegedServiceRegistrationAgentStatus =
            AServiceManager_addService(mPrivilegedServiceRegistrationAgent->asBinder().get(),
                                       "google.sdv.privileged.service_discovery."
                                       "IPrivilegedServiceRegistrationAgent/default");
    ASSERT_EQ(addPrivilegedServiceRegistrationAgentStatus, EX_NONE);

    auto addCertificateAuthorityStatus =
            AServiceManager_addService(mCertificateAuthority->asBinder().get(),
                                       "google.sdv.ca.ICertificateAuthority/default");
    ASSERT_EQ(addCertificateAuthorityStatus, EX_NONE);

    auto addPackageManagerProxyStatus =
            AServiceManager_addService(mPackageManagerProxy->asBinder().get(),
                                       "google.sdv.packagemanagerproxy.IPackageManagerProxy/"
                                       "default");
    ASSERT_EQ(addPackageManagerProxyStatus, EX_NONE);
}

void SdvGatewayServiceTestBase::dtAgentStartFunc() {
    auto addDataTunnelAgentStatus =
            AServiceManager_addService(mDataTunnelAgent->asBinder().get(),
                                       "google.sdv.data_tunnel.IAgentService/default");
    ASSERT_EQ(addDataTunnelAgentStatus, EX_NONE);
}

void SdvGatewayServiceTestBase::startAgentsAndGateway() {
    startAgentsExceptDt();
    std::string configText = createValidJsonConfigurationString();
    google::sdv::gateway::startAllSdvGatewayServices(
            handleCarPowerStateChange, configText, [this](in_addr) { dtAgentStartFunc(); },
            NETWORK_READY_PROP_TEST_NAME);
}

std::shared_ptr<ISdvGateway> SdvGatewayServiceTestBase::waitForSdvGateway() {
    ndk::SpAIBinder sdvGatewayService(
            AServiceManager_waitForService("google.sdv.gateway.ISdvGateway/default"));
    std::shared_ptr<ISdvGateway> sdvGateway = ISdvGateway::fromBinder(sdvGatewayService);
    EXPECT_THAT(sdvGateway, NotNull());
    return sdvGateway;
}

std::shared_ptr<IPrivilegedGatewayNetworking>
SdvGatewayServiceTestBase::waitForPrivilegedGatewayNetworking() {
    ndk::SpAIBinder networkingService(AServiceManager_waitForService(
            "google.sdv.privileged.gatewaynetworking.IPrivilegedGatewayNetworking/default"));
    std::shared_ptr<IPrivilegedGatewayNetworking> networking =
            IPrivilegedGatewayNetworking::fromBinder(networkingService);
    EXPECT_THAT(networking, NotNull());
    return networking;
}

}  // namespace test
}  // namespace android::sdv::gateway

namespace android::base {
bool SetProperty(const std::string& /*key*/, const std::string& /*value*/) {
    return true;
}
bool WaitForProperty(const std::string& /*key*/, const std::string& /*expected_value*/,
                     std::chrono::milliseconds) {
    return true;
}
}  // namespace android::base
