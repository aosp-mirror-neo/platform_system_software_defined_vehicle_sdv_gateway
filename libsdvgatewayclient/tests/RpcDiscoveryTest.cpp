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

#include "NotificationExecutor.h"
#include "RpcCredentialsManager.h"
#include "RpcDiscovery.h"
#include "SdvGatewaySdkTestBase.h"
#include "StatusWithErrorMsg.h"
#include "libsdvgatewayclient.h"

#include <android/binder_process.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <memory>
#include <thread>
#include <vector>

#include <sdv/mock_sdv_comms.hpp>
#include <sdv/sdv_comms.hpp>

namespace android::sdv::gateway::client {
namespace test {

using ::testing::DoAll;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::SetArgPointee;

class RpcDiscoveryTest : public SdvGatewaySdkTestBase {
protected:
    void SetUp() override {
        SdvGatewaySdkTestBase::SetUp();

        EXPECT_CALL(*mCertificateAuthority, isEnabled(::testing::_))
                .WillRepeatedly([](bool* outIsEnabled) {
                    *outIsEnabled = true;
                    return ndk::ScopedAStatus::ok();
                });

        EXPECT_CALL(*mCertificateAuthority, addAuthoritiesListener(::testing::_))
                .WillRepeatedly(
                        [](const std::shared_ptr<aidl::google::sdv::ca::IAuthoritiesListener>&
                                   listener) {
                            std::thread([listener]() {
                                listener->onAuthoritiesChanged("certs-pem");
                            }).detach();
                            return ndk::ScopedAStatus::ok();
                        });

        EXPECT_CALL(*mCertificateAuthority, requestCertification(::testing::_, ::testing::_))
                .WillRepeatedly(
                        [](const std::string&, std::string*) { return ndk::ScopedAStatus::ok(); });

        StatusWithErrorMsg status;
        ASSERT_EQ(ASDVGateway_Client_initComms(mClient, &kSdkInitCommsParams, &status),
                  ASDVGateway_StatusCode_OK)
                << "Init comms failed: " << status.errorMessage;
    }

    using ScopedAStatus = ndk::ScopedAStatus;

    std::vector<sdv_comms::sd::ServiceUnitDefinition> createTestServiceUnits(
            const std::string& vmName = "vm1",
            const std::string& packageName = "test.package.impl.name",
            const std::string& bundleName = "TestBundleImpl",
            const std::string& unitName = "GrpcServerImpl", int64_t sid = 12345) {
        auto fqin = sdv_comms::id::ServiceFqin::Create(vmName, packageName, bundleName, "default")
                            .value();
        sdv_comms::id::ServicePublicKey pubKey;
        auto identity = sdv_comms::id::ServiceIdentity::Create(sid, fqin, pubKey).value();
        auto unitId = sdv_comms::id::UnitIdentifier::Create(identity, unitName).value();
        auto unitType = sdv_comms::sd::UnitType::Create(packageName, bundleName, unitName).value();

        sdv_comms::sd::ServiceUnitDefinition serviceDefinition{
                .unit_identifier = unitId,
                .unit_type = unitType,
        };
        return {serviceDefinition};
    }
};

TEST_F(RpcDiscoveryTest, FindRpcServerByNameShouldSucceed) {
    auto services = createTestServiceUnits();
    EXPECT_CALL(mMockSdvComms, ListUnitsByName(::testing::_)).WillOnce(Return(services));

    const std::string expectedAddress = "1.2.3.4:8080";
    EXPECT_CALL(*mRpcAgent, getAddressConnection(12345, "GrpcServerImpl", ::testing::_))
            .WillOnce(DoAll(SetArgPointee<2>(expectedAddress), Return(ScopedAStatus::ok())));

    ASDVGateway_FindRpcServerByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    ASDVGateway_SocketAddress_t socketAddress{};
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_findRpcServerByName(mClient, &params, &socketAddress,
                                                     &rpcCredentials, &status),
              ASDVGateway_StatusCode_OK);
    EXPECT_STREQ(status.errorMessage, "");
    EXPECT_STREQ(socketAddress.host, "1.2.3.4");
    EXPECT_EQ(socketAddress.port, 8080);
    ASSERT_NE(rpcCredentials, nullptr);
}

TEST_F(RpcDiscoveryTest, FindRpcServerByNameWithFdShouldSucceed) {
    auto services =
            createTestServiceUnits("vm1", "test.package.impl.name", "TestBundle", "GrpcServer");
    EXPECT_CALL(mMockSdvComms, ListUnitsByName(::testing::_)).WillOnce(Return(services));

    EXPECT_CALL(*mRpcAgent, getFdConnection(12345, "GrpcServer", ::testing::_))
            .WillOnce([](int64_t, const std::string&, ndk::ScopedFileDescriptor* out_fd) {
                *out_fd = ndk::ScopedFileDescriptor(dup(STDOUT_FILENO));
                return ScopedAStatus::ok();
            });

    ASDVGateway_FindRpcServerByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "GrpcServer",
    };
    int socketFileDescriptor = -1;
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_findRpcServerByNameWithFd(mClient, &params, &socketFileDescriptor,
                                                           &rpcCredentials, &status),
              ASDVGateway_StatusCode_OK);
    EXPECT_STREQ(status.errorMessage, "");
    EXPECT_NE(socketFileDescriptor, -1);
    ASSERT_NE(rpcCredentials, nullptr);

    close(socketFileDescriptor);
}

TEST_F(RpcDiscoveryTest, FindRpcServerByNameShouldFailWhenListUnitsByNameReturnsError) {
    EXPECT_CALL(mMockSdvComms, ListUnitsByName(::testing::_))
            .WillOnce(Return(android::base::unexpected(
                    ::sdv::SdvStatus(::sdv::SdvStatusCode::kInternal, "SDV comms lookup error"))));

    ASDVGateway_FindRpcServerByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    ASDVGateway_SocketAddress_t socketAddress{};
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_findRpcServerByName(mClient, &params, &socketAddress,
                                                     &rpcCredentials, &status),
              ASDVGateway_StatusCode_INTERNAL);
    EXPECT_STREQ(status.errorMessage, "SDV comms lookup error");
}

TEST_F(RpcDiscoveryTest, FindRpcServerByNameWithFdShouldFailWhenListUnitsByNameReturnsError) {
    EXPECT_CALL(mMockSdvComms, ListUnitsByName(::testing::_))
            .WillOnce(Return(android::base::unexpected(
                    ::sdv::SdvStatus(::sdv::SdvStatusCode::kInternal, "SDV comms lookup error"))));

    ASDVGateway_FindRpcServerByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "GrpcServer",
    };
    int socketFileDescriptor = -1;
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_findRpcServerByNameWithFd(mClient, &params, &socketFileDescriptor,
                                                           &rpcCredentials, &status),
              ASDVGateway_StatusCode_INTERNAL);
    EXPECT_STREQ(status.errorMessage, "SDV comms lookup error");
}

TEST_F(RpcDiscoveryTest, FindRpcServerByNameShouldFailWhenNoServicesFound) {
    EXPECT_CALL(mMockSdvComms, ListUnitsByName(::testing::_))
            .WillOnce(Return(std::vector<sdv_comms::sd::ServiceUnitDefinition>{}));

    ASDVGateway_FindRpcServerByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    ASDVGateway_SocketAddress_t socketAddress{};
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_findRpcServerByName(mClient, &params, &socketAddress,
                                                     &rpcCredentials, &status),
              ASDVGateway_StatusCode_NOT_FOUND);
    EXPECT_STREQ(status.errorMessage, "No services found");
}

TEST_F(RpcDiscoveryTest, FindRpcServerByNameWithFdShouldFailWhenNoServicesFound) {
    EXPECT_CALL(mMockSdvComms, ListUnitsByName(::testing::_))
            .WillOnce(Return(std::vector<sdv_comms::sd::ServiceUnitDefinition>{}));

    ASDVGateway_FindRpcServerByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "GrpcServer",
    };
    int socketFileDescriptor = -1;
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_findRpcServerByNameWithFd(mClient, &params, &socketFileDescriptor,
                                                           &rpcCredentials, &status),
              ASDVGateway_StatusCode_NOT_FOUND);
    EXPECT_STREQ(status.errorMessage, "No services found");
}

TEST_F(RpcDiscoveryTest, FindRpcServerByNameShouldFailWhenOutRpcCredentialsIsNull) {
    ASDVGateway_FindRpcServerByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    ASDVGateway_SocketAddress_t socketAddress{};
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_findRpcServerByName(mClient, &params, &socketAddress,
                                                     /* outRpcCredentials */ nullptr, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "outRpcCredentialsConfig is null");
}

TEST_F(RpcDiscoveryTest, FindRpcServerByNameWithFdShouldFailWhenOutRpcCredentialsIsNull) {
    ASDVGateway_FindRpcServerByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "GrpcServer",
    };
    int socketFileDescriptor = -1;
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_findRpcServerByNameWithFd(mClient, &params, &socketFileDescriptor,
                                                           /* outRpcCredentials */ nullptr,
                                                           &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "outRpcCredentialsConfig is null");
}

TEST_F(RpcDiscoveryTest, FindRpcServerByNameShouldFailWhenRpcAgentCallFails) {
    auto services = createTestServiceUnits();
    EXPECT_CALL(mMockSdvComms, ListUnitsByName(::testing::_)).WillOnce(Return(services));

    EXPECT_CALL(*mRpcAgent, getAddressConnection(12345, "GrpcServerImpl", ::testing::_))
            .WillOnce(Return(
                    ScopedAStatus::
                            fromServiceSpecificErrorWithMessage(static_cast<int32_t>(
                                                                        ::sdv::SdvStatusCode::
                                                                                kInternal),
                                                                "RPC agent failed to get "
                                                                "address")));

    ASDVGateway_FindRpcServerByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    ASDVGateway_SocketAddress_t socketAddress{};
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_findRpcServerByName(mClient, &params, &socketAddress,
                                                     &rpcCredentials, &status),
              ASDVGateway_StatusCode_INTERNAL);
    EXPECT_THAT(status.errorMessage, ::testing::HasSubstr("RPC agent failed to get address"));
}

TEST_F(RpcDiscoveryTest, FindRpcServerByNameWithFdShouldFailWhenRpcAgentCallFails) {
    auto services =
            createTestServiceUnits("vm1", "test.package.impl.name", "TestBundle", "GrpcServer");
    EXPECT_CALL(mMockSdvComms, ListUnitsByName(::testing::_)).WillOnce(Return(services));

    EXPECT_CALL(*mRpcAgent, getFdConnection(12345, "GrpcServer", ::testing::_))
            .WillOnce(Return(
                    ScopedAStatus::
                            fromServiceSpecificErrorWithMessage(static_cast<int32_t>(
                                                                        ::sdv::SdvStatusCode::
                                                                                kInternal),
                                                                "RPC agent failed to get fd")));

    ASDVGateway_FindRpcServerByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "GrpcServer",
    };
    int socketFileDescriptor = -1;
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_findRpcServerByNameWithFd(mClient, &params, &socketFileDescriptor,
                                                           &rpcCredentials, &status),
              ASDVGateway_StatusCode_INTERNAL);
    EXPECT_THAT(status.errorMessage, ::testing::HasSubstr("RPC agent failed to get fd"));
}

TEST_F(RpcDiscoveryTest, FindRpcServerByNameShouldFailWhenHostAndPortParsingFails) {
    auto services = createTestServiceUnits();
    EXPECT_CALL(mMockSdvComms, ListUnitsByName(::testing::_)).WillOnce(Return(services));

    const std::string invalidAddress = "invalid_address_without_port";
    EXPECT_CALL(*mRpcAgent, getAddressConnection(12345, "GrpcServerImpl", ::testing::_))
            .WillOnce(DoAll(SetArgPointee<2>(invalidAddress), Return(ScopedAStatus::ok())));

    ASDVGateway_FindRpcServerByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    ASDVGateway_SocketAddress_t socketAddress{};
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_findRpcServerByName(mClient, &params, &socketAddress,
                                                     &rpcCredentials, &status),
              ASDVGateway_StatusCode_INTERNAL);
    EXPECT_THAT(status.errorMessage,
                ::testing::HasSubstr("Failed to parse host/port: invalid_address_without_port"));
}

TEST_F(RpcDiscoveryTest, FindRpcServerByNameShouldFailWhenClientIsNull) {
    ASDVGateway_FindRpcServerByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    ASDVGateway_SocketAddress_t socketAddress{};
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_findRpcServerByName(nullptr, &params, &socketAddress,
                                                     &rpcCredentials, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(RpcDiscoveryTest, FindRpcServerByNameWithFdShouldFailWhenClientIsNull) {
    ASDVGateway_FindRpcServerByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "GrpcServer",
    };
    int socketFileDescriptor = -1;
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_findRpcServerByNameWithFd(nullptr, &params, &socketFileDescriptor,
                                                           &rpcCredentials, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(RpcDiscoveryTest, FindRpcServerByNameShouldFailWhenClientIsUninitialized) {
    StatusWithErrorMsg status;
    ASSERT_EQ(ASDVGateway_Client_delete(mClient, &status), ASDVGateway_StatusCode_OK);
    mClient = nullptr;

    ASDVGateway_Client* uninitClient = nullptr;
    ASSERT_EQ(ASDVGateway_Client_new(&uninitClient, &status), ASDVGateway_StatusCode_OK);

    ASDVGateway_FindRpcServerByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    ASDVGateway_SocketAddress_t socketAddress{};
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    EXPECT_EQ(ASDVGateway_Client_findRpcServerByName(uninitClient, &params, &socketAddress,
                                                     &rpcCredentials, &status),
              ASDVGateway_StatusCode_FAILED_PRECONDITION);
    EXPECT_STREQ(status.errorMessage, "Comms is not initialized");

    EXPECT_EQ(ASDVGateway_Client_delete(uninitClient, &status), ASDVGateway_StatusCode_OK);
}

TEST_F(RpcDiscoveryTest, FindRpcServerByNameWithFdShouldFailWhenClientIsUninitialized) {
    StatusWithErrorMsg status;
    ASSERT_EQ(ASDVGateway_Client_delete(mClient, &status), ASDVGateway_StatusCode_OK);
    mClient = nullptr;

    ASDVGateway_Client* uninitClient = nullptr;
    ASSERT_EQ(ASDVGateway_Client_new(&uninitClient, &status), ASDVGateway_StatusCode_OK);

    ASDVGateway_FindRpcServerByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "GrpcServer",
    };
    int socketFileDescriptor = -1;
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    EXPECT_EQ(ASDVGateway_Client_findRpcServerByNameWithFd(uninitClient, &params,
                                                           &socketFileDescriptor, &rpcCredentials,
                                                           &status),
              ASDVGateway_StatusCode_FAILED_PRECONDITION);
    EXPECT_STREQ(status.errorMessage, "Comms is not initialized");

    EXPECT_EQ(ASDVGateway_Client_delete(uninitClient, &status), ASDVGateway_StatusCode_OK);
}

TEST_F(RpcDiscoveryTest, FindRpcServerByNameShouldFailWhenParamsIsNull) {
    ASDVGateway_SocketAddress_t socketAddress{};
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_findRpcServerByName(mClient, nullptr, &socketAddress,
                                                     &rpcCredentials, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "findRpcServerByNameParams is null");
}

TEST_F(RpcDiscoveryTest, FindRpcServerByNameWithFdShouldFailWhenParamsIsNull) {
    int socketFileDescriptor = -1;
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_findRpcServerByNameWithFd(mClient, nullptr, &socketFileDescriptor,
                                                           &rpcCredentials, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "findRpcServerByNameParams is null");
}

TEST_F(RpcDiscoveryTest, FindRpcServerByNameShouldFailWhenOutSocketAddressIsNull) {
    ASDVGateway_FindRpcServerByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_findRpcServerByName(mClient, &params, nullptr, &rpcCredentials,
                                                     &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "outSocketAddress is null");
}

TEST_F(RpcDiscoveryTest, FindRpcServerByNameWithFdShouldFailWhenOutSocketFileDescriptorIsNull) {
    ASDVGateway_FindRpcServerByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "GrpcServer",
    };
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_findRpcServerByNameWithFd(mClient, &params, nullptr,
                                                           &rpcCredentials, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "outSocketFileDescriptor is null");
}

TEST_F(RpcDiscoveryTest, CreateFailsWhenRpcAgentIsNull) {
    auto notificationExecutor = std::make_shared<NotificationExecutor>();
    auto credentialsManagerResult =
            RpcCredentialsManager::Create(notificationExecutor, mMockSdvComms);
    ASSERT_TRUE(credentialsManagerResult.has_value());
    auto discoveryResult =
            RpcDiscovery::Create(*credentialsManagerResult.value(), mMockSdvComms, nullptr);
    ASSERT_FALSE(discoveryResult.has_value());
    EXPECT_EQ(discoveryResult.error().getStatusCode(), ::sdv::SdvStatusCode::kInvalidArgument);
    EXPECT_EQ(discoveryResult.error().getMessage(), "rpcAgent cannot be null");
}

}  // namespace test
}  // namespace android::sdv::gateway::client
