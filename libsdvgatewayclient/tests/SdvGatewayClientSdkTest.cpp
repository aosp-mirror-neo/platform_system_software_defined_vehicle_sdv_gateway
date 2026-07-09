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

#include "MockCertificateAuthority.h"
#include "SdvGatewayClientSdkImpl.h"
#include "SdvGatewaySdkTestBase.h"
#include "StatusWithErrorMsg.h"
#include "libsdvgatewayclient.h"

#include <android-base/expected.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <chrono>
#include <condition_variable>
#include <cstring>
#include <memory>
#include <mutex>
#include <vector>

#include <sdv/mock_sdv_comms.hpp>
#include <sdv/sdv_comms.hpp>

// Miscellaneous tests for the SDK-enabled libsdvgatewayclient

namespace android::sdv::gateway::client {

using GetSdvCommsFn = std::function<::sdv::SdvResult<std::reference_wrapper<sdv_comms::SdvComms>>(
        const sdv_comms::id::ServiceFqin&)>;
void OverrideGetSdvCommsFnForTesting(GetSdvCommsFn fn);

namespace test {

using ::testing::NiceMock;
using ::testing::Return;

class SdvGatewayClientSdkTest : public SdvGatewaySdkTestBase {
protected:
    void SetUp() override {
        SdvGatewaySdkTestBase::SetUp();

        ON_CALL(mMockGetSdvCommsFn, Call(::testing::_))
                .WillByDefault(Return(::sdv::SdvResult<std::reference_wrapper<sdv_comms::SdvComms>>(
                        mMockSdvComms)));

        OverrideGetSdvCommsFnForTesting([this](const sdv_comms::id::ServiceFqin& fqin) {
            return mMockGetSdvCommsFn.Call(fqin);
        });
    }

    void TearDown() override { SdvGatewaySdkTestBase::TearDown(); }

    ::testing::MockFunction<::sdv::SdvResult<std::reference_wrapper<sdv_comms::SdvComms>>(
            const sdv_comms::id::ServiceFqin&)>
            mMockGetSdvCommsFn;
};

TEST_F(SdvGatewayClientSdkTest, InitCommsSucceeds) {
    StatusWithErrorMsg status;
    ASDVGateway_InitCommsParams_t initCommsParams = kSdkInitCommsParams;

    EXPECT_CALL(mMockGetSdvCommsFn, Call(::testing::_))
            .WillOnce([this](const sdv_comms::id::ServiceFqin& fqin) {
                EXPECT_EQ(fqin.sdv_package_name(), kSdkInitCommsParams.packageName);
                EXPECT_EQ(fqin.service_bundle_name(), kSdkInitCommsParams.serviceBundleName);
                EXPECT_EQ(fqin.service_instance_name(), kSdkInitCommsParams.serviceInstanceName);
                return ::sdv::SdvResult<std::reference_wrapper<sdv_comms::SdvComms>>(mMockSdvComms);
            });

    EXPECT_EQ(ASDVGateway_Client_initComms(mClient, &initCommsParams, &status),
              ASDVGateway_StatusCode_OK)
            << "Error message: " << status.errorMessage;

    EXPECT_TRUE(ASDVGateway_Client_isRpcAvailable(mClient));
    EXPECT_TRUE(ASDVGateway_Client_isProcessBoundToSdvRpcNetworkInterface(mClient));
    EXPECT_EQ(ASDVGateway_Client_bindProcessToSdvRpcNetworkInterface(mClient, &status),
              ASDVGateway_StatusCode_OK);
    EXPECT_EQ(ASDVGateway_Client_unbindProcessFromSdvRpcNetworkInterface(mClient, &status),
              ASDVGateway_StatusCode_OK);
}

TEST_F(SdvGatewayClientSdkTest, InitCommsFailsWhenParamsIsNull) {
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_initComms(mClient, nullptr, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "initCommsParams is null");
}

TEST_F(SdvGatewayClientSdkTest, InitCommsFailsWhenPackageNameTooLong) {
    StatusWithErrorMsg status;
    ASDVGateway_InitCommsParams_t params = kSdkInitCommsParams;
    // Fill package name with non-null characters to make it not null-terminated
    memset(params.packageName, 'a', sizeof(params.packageName));

    EXPECT_EQ(ASDVGateway_Client_initComms(mClient, &params, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "initCommsParams->packageName too long");
}

TEST_F(SdvGatewayClientSdkTest, InitCommsFailsWhenGetSdvCommsFails) {
    StatusWithErrorMsg status;
    ASDVGateway_InitCommsParams_t initCommsParams = kSdkInitCommsParams;

    // Set factory to return an error
    EXPECT_CALL(mMockGetSdvCommsFn, Call(::testing::_))
            .WillOnce(Return(android::base::unexpected<::sdv::SdvStatus>(
                    ::sdv::SdvStatus(::sdv::SdvStatusCode::kInternal, "Mock factory error"))));

    EXPECT_EQ(ASDVGateway_Client_initComms(mClient, &initCommsParams, &status),
              ASDVGateway_StatusCode_INTERNAL);
    EXPECT_STREQ(status.errorMessage, "Mock factory error");
}

TEST_F(SdvGatewayClientSdkTest, InitCommsFailsWhenAlreadyInitialized) {
    StatusWithErrorMsg status;
    ASDVGateway_InitCommsParams_t initCommsParams = kSdkInitCommsParams;

    ASSERT_EQ(ASDVGateway_Client_initComms(mClient, &initCommsParams, &status),
              ASDVGateway_StatusCode_OK);

    EXPECT_EQ(ASDVGateway_Client_initComms(mClient, &initCommsParams, &status),
              ASDVGateway_StatusCode_FAILED_PRECONDITION);
    EXPECT_STREQ(status.errorMessage, "client already initialized");
}

TEST_F(SdvGatewayClientSdkTest, GetOwnServiceFqinSucceeds) {
    StatusWithErrorMsg status;
    ASDVGateway_InitCommsParams_t initCommsParams = kSdkInitCommsParams;

    ASSERT_EQ(ASDVGateway_Client_initComms(mClient, &initCommsParams, &status),
              ASDVGateway_StatusCode_OK);

    auto fqin = sdv_comms::id::ServiceFqin::Create("myvm", kSdkInitCommsParams.packageName,
                                                   kSdkInitCommsParams.serviceBundleName,
                                                   kSdkInitCommsParams.serviceInstanceName)
                        .value();
    sdv_comms::id::ServicePublicKey pubKey;
    auto identity = sdv_comms::id::ServiceIdentity::Create(12345, fqin, pubKey).value();

    EXPECT_CALL(mMockSdvComms, GetSelfIdentity())
            .WillOnce(Return(::sdv::SdvResult<sdv_comms::id::ServiceIdentity>(identity)));

    ASDVGateway_ServiceFqin_t outFqin;
    EXPECT_EQ(ASDVGateway_Client_getOwnServiceFqin(mClient, &outFqin, &status),
              ASDVGateway_StatusCode_OK);

    EXPECT_STREQ(outFqin.sdvVmName, "myvm");
    EXPECT_STREQ(outFqin.packageName, kSdkInitCommsParams.packageName);
    EXPECT_STREQ(outFqin.serviceBundleName, kSdkInitCommsParams.serviceBundleName);
    EXPECT_STREQ(outFqin.serviceInstanceName, kSdkInitCommsParams.serviceInstanceName);
}

TEST_F(SdvGatewayClientSdkTest, GetOwnServiceFqinFailsWhenOutServiceFqinIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_InitCommsParams_t initCommsParams = kSdkInitCommsParams;

    ASSERT_EQ(ASDVGateway_Client_initComms(mClient, &initCommsParams, &status),
              ASDVGateway_StatusCode_OK);

    EXPECT_EQ(ASDVGateway_Client_getOwnServiceFqin(mClient, nullptr, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "outServiceFqin is null");
}

TEST_F(SdvGatewayClientSdkTest, GetOwnServiceFqinFailsWhenGetSelfIdentityFails) {
    StatusWithErrorMsg status;
    ASDVGateway_InitCommsParams_t initCommsParams = kSdkInitCommsParams;

    ASSERT_EQ(ASDVGateway_Client_initComms(mClient, &initCommsParams, &status),
              ASDVGateway_StatusCode_OK);

    EXPECT_CALL(mMockSdvComms, GetSelfIdentity())
            .WillOnce(Return(android::base::unexpected<::sdv::SdvStatus>(
                    ::sdv::SdvStatus(::sdv::SdvStatusCode::kUnavailable, "Mock identity error"))));

    ASDVGateway_ServiceFqin_t outFqin;
    EXPECT_EQ(ASDVGateway_Client_getOwnServiceFqin(mClient, &outFqin, &status),
              ASDVGateway_StatusCode_UNAVAILABLE);
    EXPECT_STREQ(status.errorMessage, "Mock identity error");
}

TEST_F(SdvGatewayClientSdkTest, GetOwnServiceFqinAsStringSucceeds) {
    StatusWithErrorMsg status;
    ASDVGateway_InitCommsParams_t initCommsParams = kSdkInitCommsParams;

    ASSERT_EQ(ASDVGateway_Client_initComms(mClient, &initCommsParams, &status),
              ASDVGateway_StatusCode_OK);

    auto fqin = sdv_comms::id::ServiceFqin::Create("myvm", kSdkInitCommsParams.packageName,
                                                   kSdkInitCommsParams.serviceBundleName,
                                                   kSdkInitCommsParams.serviceInstanceName)
                        .value();
    sdv_comms::id::ServicePublicKey pubKey;
    auto identity = sdv_comms::id::ServiceIdentity::Create(12345, fqin, pubKey).value();

    EXPECT_CALL(mMockSdvComms, GetSelfIdentity())
            .WillOnce(Return(::sdv::SdvResult<sdv_comms::id::ServiceIdentity>(identity)));

    char buffer[256];
    EXPECT_EQ(ASDVGateway_Client_getOwnServiceFqinAsString(mClient, sizeof(buffer), buffer,
                                                           &status),
              ASDVGateway_StatusCode_OK);

    EXPECT_STREQ(buffer, "myvm:test.package.name.TestBundle/default");
}

TEST_F(SdvGatewayClientSdkTest, GetOwnServiceFqinAsStringFailsWhenGetSelfIdentityFails) {
    StatusWithErrorMsg status;
    ASDVGateway_InitCommsParams_t initCommsParams = kSdkInitCommsParams;

    ASSERT_EQ(ASDVGateway_Client_initComms(mClient, &initCommsParams, &status),
              ASDVGateway_StatusCode_OK);

    EXPECT_CALL(mMockSdvComms, GetSelfIdentity())
            .WillOnce(Return(android::base::unexpected<::sdv::SdvStatus>(
                    ::sdv::SdvStatus(::sdv::SdvStatusCode::kUnavailable, "Mock identity error"))));

    char buffer[256];
    EXPECT_EQ(ASDVGateway_Client_getOwnServiceFqinAsString(mClient, sizeof(buffer), buffer,
                                                           &status),
              ASDVGateway_StatusCode_UNAVAILABLE);
    EXPECT_STREQ(status.errorMessage, "Mock identity error");
}

TEST_F(SdvGatewayClientSdkTest, GetOwnServiceFqinAsStringFailsWhenBufferTooSmall) {
    StatusWithErrorMsg status;
    ASDVGateway_InitCommsParams_t initCommsParams = kSdkInitCommsParams;

    ASSERT_EQ(ASDVGateway_Client_initComms(mClient, &initCommsParams, &status),
              ASDVGateway_StatusCode_OK);

    auto fqin = sdv_comms::id::ServiceFqin::Create("myvm", kSdkInitCommsParams.packageName,
                                                   kSdkInitCommsParams.serviceBundleName,
                                                   kSdkInitCommsParams.serviceInstanceName)
                        .value();
    sdv_comms::id::ServicePublicKey pubKey;
    auto identity = sdv_comms::id::ServiceIdentity::Create(12345, fqin, pubKey).value();

    EXPECT_CALL(mMockSdvComms, GetSelfIdentity())
            .WillOnce(Return(::sdv::SdvResult<sdv_comms::id::ServiceIdentity>(identity)));

    char buffer[256];
    // Passing a buffer size of 5 which is much smaller than the FQIN string length
    EXPECT_EQ(ASDVGateway_Client_getOwnServiceFqinAsString(mClient, 5, buffer, &status),
              ASDVGateway_StatusCode_INTERNAL);
    EXPECT_STREQ(status.errorMessage, "Destination buffer too small");
}

TEST_F(SdvGatewayClientSdkTest, CreateServiceFqinSucceeds) {
    StatusWithErrorMsg status;
    std::string fqinStr = "myvm:com.mypackage.sub.MyBundle/myinstance";
    ASDVGateway_ServiceFqin_t serviceFqin;

    EXPECT_EQ(ASDVGateway_Client_createServiceFqin(mClient, fqinStr.c_str(), fqinStr.size(),
                                                   &serviceFqin, &status),
              ASDVGateway_StatusCode_OK)
            << "Error message: " << status.errorMessage;
    EXPECT_STREQ(serviceFqin.sdvVmName, "myvm");
    EXPECT_STREQ(serviceFqin.packageName, "com.mypackage.sub");
    EXPECT_STREQ(serviceFqin.serviceBundleName, "MyBundle");
    EXPECT_STREQ(serviceFqin.serviceInstanceName, "myinstance");
}

TEST_F(SdvGatewayClientSdkTest, CreateServiceFqinFailsWhenParamsIsNull) {
    ASDVGateway_ServiceFqin_t serviceFqin;

    {
        StatusWithErrorMsg status;
        EXPECT_EQ(ASDVGateway_Client_createServiceFqin(mClient, nullptr, 0, &serviceFqin, &status),
                  ASDVGateway_StatusCode_INVALID_ARGUMENT);
        EXPECT_STREQ(status.errorMessage, "serviceFqin is null");
    }

    {
        StatusWithErrorMsg status;
        EXPECT_EQ(ASDVGateway_Client_createServiceFqin(mClient,
                                                       "myvm:com.mypackage.sub.MyBundle/myinstance",
                                                       42, nullptr, &status),
                  ASDVGateway_StatusCode_INVALID_ARGUMENT);
        EXPECT_STREQ(status.errorMessage, "outServiceFqin is null");
    }
}

TEST_F(SdvGatewayClientSdkTest, CreateServiceFqinFailsWhenFqinIsInvalid) {
    StatusWithErrorMsg status;
    ASDVGateway_ServiceFqin_t serviceFqin;
    std::string invalidFqin = "invalid_fqin_no_dots_or_slashes";

    EXPECT_EQ(ASDVGateway_Client_createServiceFqin(mClient, invalidFqin.c_str(), invalidFqin.size(),
                                                   &serviceFqin, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(SdvGatewayClientSdkTest, IsRpcAvailableReturnsFalseWhenClientIsNull) {
    EXPECT_FALSE(ASDVGateway_Client_isRpcAvailable(nullptr));
}

TEST_F(SdvGatewayClientSdkTest,
       IsProcessBoundToSdvRpcNetworkInterfaceReturnsFalseWhenClientIsNull) {
    EXPECT_FALSE(ASDVGateway_Client_isProcessBoundToSdvRpcNetworkInterface(nullptr));
}

TEST_F(SdvGatewayClientSdkTest, BindProcessToSdvRpcNetworkInterfaceFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_bindProcessToSdvRpcNetworkInterface(nullptr, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(SdvGatewayClientSdkTest, UnbindProcessFromSdvRpcNetworkInterfaceFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_unbindProcessFromSdvRpcNetworkInterface(nullptr, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(SdvGatewayClientSdkTest, AllOtherFunctionsReturnUnimplemented) {
    StatusWithErrorMsg status;

    // RPC support
    EXPECT_EQ(ASDVGateway_Client_verifyRpcClientAuthorization(mClient, nullptr, 0, nullptr, 0,
                                                              nullptr, 0, &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);
    EXPECT_EQ(ASDVGateway_Client_rpcCredentials(mClient, nullptr, &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);
    EXPECT_EQ(ASDVGateway_Client_registerRpcServer(mClient, nullptr, &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);
    EXPECT_EQ(ASDVGateway_Client_registerRpcServerWithFd(mClient, nullptr, nullptr, &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);
    EXPECT_EQ(ASDVGateway_Client_unregisterRpcServer(mClient, nullptr, &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);

    // This function returns void and doesn't take a status object.
    // It should early exit safely without crashing.
    ASDVGateway_Client_deleteRpcCredentials(mClient, nullptr);
}

class FillStatusIfFirstErrorSdvStatusTest : public ::testing::Test {
protected:
    void SetUp() override {
        status.statusCode = ASDVGateway_StatusCode_OK;
        status.errorMessage = errorMessageBuffer;
        status.maxErrorMessageSize = sizeof(errorMessageBuffer);
        memset(errorMessageBuffer, 0, sizeof(errorMessageBuffer));
    }

    ASDVGateway_Status_t status;
    char errorMessageBuffer[256];
};

TEST_F(FillStatusIfFirstErrorSdvStatusTest, DoNothingIfStatusIsOk) {
    ::sdv::SdvStatus sdvStatus(::sdv::SdvStatusCode::kOk);
    auto result = fillStatusIfFirstError(sdvStatus, &status);

    EXPECT_EQ(result, ASDVGateway_StatusCode_OK);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_OK);
    EXPECT_STREQ(status.errorMessage, "");
}

TEST_F(FillStatusIfFirstErrorSdvStatusTest, FillsStatusIfFirstError) {
    ::sdv::SdvStatus sdvStatus(::sdv::SdvStatusCode::kInvalidArgument, "invalid value");
    auto result = fillStatusIfFirstError(sdvStatus, &status);

    EXPECT_EQ(result, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "invalid value");
}

TEST_F(FillStatusIfFirstErrorSdvStatusTest, DoNothingIfNotTheFirstError) {
    char existingError[] = "existing error";
    status.statusCode = ASDVGateway_StatusCode_UNIMPLEMENTED;
    std::copy(std::begin(existingError), std::end(existingError), errorMessageBuffer);

    ::sdv::SdvStatus sdvStatus(::sdv::SdvStatusCode::kInvalidArgument, "invalid value");
    auto result = fillStatusIfFirstError(sdvStatus, &status);

    EXPECT_EQ(result, ASDVGateway_StatusCode_UNIMPLEMENTED);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_UNIMPLEMENTED);
    EXPECT_STREQ(status.errorMessage, "existing error");
}

TEST(ToSdvStatusTest, OkStatus) {
    auto binderStatus = ndk::ScopedAStatus::ok();
    auto sdvStatus = toSdvStatus(binderStatus);

    EXPECT_TRUE(sdvStatus.isOk());
    EXPECT_EQ(sdvStatus.getStatusCode(), ::sdv::SdvStatusCode::kOk);
}

TEST(ToSdvStatusTest, ServiceSpecificError) {
    auto binderStatus = ndk::ScopedAStatus::
            fromServiceSpecificErrorWithMessage(static_cast<int32_t>(
                                                        ::sdv::SdvStatusCode::kNotFound),
                                                "service specific error");
    auto sdvStatus = toSdvStatus(binderStatus);

    EXPECT_FALSE(sdvStatus.isOk());
    EXPECT_EQ(sdvStatus.getStatusCode(), ::sdv::SdvStatusCode::kNotFound);
    EXPECT_EQ(sdvStatus.getMessage(), "service specific error");
}

TEST(ToSdvStatusTest, StatusException) {
    auto binderStatus = ndk::ScopedAStatus::fromExceptionCodeWithMessage(EX_ILLEGAL_ARGUMENT,
                                                                         "illegal argument");
    auto sdvStatus = toSdvStatus(binderStatus);

    EXPECT_FALSE(sdvStatus.isOk());
    EXPECT_EQ(sdvStatus.getStatusCode(), ::sdv::SdvStatusCode::kInternal);
    EXPECT_FALSE(sdvStatus.getMessage().empty());
}

}  // namespace test
}  // namespace android::sdv::gateway::client
