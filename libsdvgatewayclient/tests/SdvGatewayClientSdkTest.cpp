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

#include "SdvGatewayClientSdkImpl.h"
#include "StatusWithErrorMsg.h"
#include "libsdvgatewayclient.h"

#include <android-base/expected.h>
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

constexpr ASDVGateway_InitCommsParams_t kInitCommsParams = {
        .packageName = "test.package.name",
        .serviceBundleName = "TestBundle",
        .serviceInstanceName = "default",
};

using ::testing::NiceMock;
using ::testing::Return;

class SdvGatewayClientSdkTest : public ::testing::Test {
protected:
    void SetUp() override {
        OverrideGetSdvCommsFnForTesting([this](const sdv_comms::id::ServiceFqin& fqin) {
            return mMockGetSdvCommsFn.Call(fqin);
        });

        ON_CALL(mMockGetSdvCommsFn, Call(::testing::_))
                .WillByDefault(Return(::sdv::SdvResult<std::reference_wrapper<sdv_comms::SdvComms>>(
                        mMockSdvComms)));

        StatusWithErrorMsg status;
        ASSERT_EQ(ASDVGateway_Client_new(&mClient, &status), ASDVGateway_StatusCode_OK);
        ASSERT_NE(mClient, nullptr);
    }

    void TearDown() override {
        if (mClient != nullptr) {
            StatusWithErrorMsg status;
            EXPECT_EQ(ASDVGateway_Client_delete(mClient, &status), ASDVGateway_StatusCode_OK);
            mClient = nullptr;
        }
        OverrideGetSdvCommsFnForTesting(nullptr);
    }

    NiceMock<sdv_comms::MockSdvComms> mMockSdvComms;
    ::testing::MockFunction<::sdv::SdvResult<std::reference_wrapper<sdv_comms::SdvComms>>(
            const sdv_comms::id::ServiceFqin&)>
            mMockGetSdvCommsFn;
    ASDVGateway_Client* mClient{nullptr};
};

TEST_F(SdvGatewayClientSdkTest, InitCommsSucceeds) {
    StatusWithErrorMsg status;
    ASDVGateway_InitCommsParams_t initCommsParams = kInitCommsParams;

    EXPECT_CALL(mMockGetSdvCommsFn, Call(::testing::_))
            .WillOnce([this](const sdv_comms::id::ServiceFqin& fqin) {
                EXPECT_EQ(fqin.sdv_package_name(), kInitCommsParams.packageName);
                EXPECT_EQ(fqin.service_bundle_name(), kInitCommsParams.serviceBundleName);
                EXPECT_EQ(fqin.service_instance_name(), kInitCommsParams.serviceInstanceName);
                return ::sdv::SdvResult<std::reference_wrapper<sdv_comms::SdvComms>>(mMockSdvComms);
            });

    EXPECT_EQ(ASDVGateway_Client_initComms(mClient, &initCommsParams, &status),
              ASDVGateway_StatusCode_OK)
            << "Error message: " << status.errorMessage;
}

TEST_F(SdvGatewayClientSdkTest, InitCommsFailsWhenParamsIsNull) {
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_initComms(mClient, nullptr, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "initCommsParams is null");
}

TEST_F(SdvGatewayClientSdkTest, InitCommsFailsWhenPackageNameTooLong) {
    StatusWithErrorMsg status;
    ASDVGateway_InitCommsParams_t params = kInitCommsParams;
    // Fill package name with non-null characters to make it not null-terminated
    memset(params.packageName, 'a', sizeof(params.packageName));

    EXPECT_EQ(ASDVGateway_Client_initComms(mClient, &params, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "initCommsParams->packageName too long");
}

TEST_F(SdvGatewayClientSdkTest, InitCommsFailsWhenGetSdvCommsFails) {
    StatusWithErrorMsg status;
    ASDVGateway_InitCommsParams_t initCommsParams = kInitCommsParams;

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
    ASDVGateway_InitCommsParams_t initCommsParams = kInitCommsParams;

    ASSERT_EQ(ASDVGateway_Client_initComms(mClient, &initCommsParams, &status),
              ASDVGateway_StatusCode_OK);

    EXPECT_EQ(ASDVGateway_Client_initComms(mClient, &initCommsParams, &status),
              ASDVGateway_StatusCode_FAILED_PRECONDITION);
    EXPECT_STREQ(status.errorMessage, "client already initialized");
}

TEST_F(SdvGatewayClientSdkTest, GetOwnServiceFqinSucceeds) {
    StatusWithErrorMsg status;
    ASDVGateway_InitCommsParams_t initCommsParams = kInitCommsParams;

    ASSERT_EQ(ASDVGateway_Client_initComms(mClient, &initCommsParams, &status),
              ASDVGateway_StatusCode_OK);

    auto fqin = sdv_comms::id::ServiceFqin::Create("myvm", kInitCommsParams.packageName,
                                                   kInitCommsParams.serviceBundleName,
                                                   kInitCommsParams.serviceInstanceName)
                        .value();
    sdv_comms::id::ServicePublicKey pubKey;
    auto identity = sdv_comms::id::ServiceIdentity::Create(12345, fqin, pubKey).value();

    EXPECT_CALL(mMockSdvComms, GetSelfIdentity())
            .WillOnce(Return(::sdv::SdvResult<sdv_comms::id::ServiceIdentity>(identity)));

    ASDVGateway_ServiceFqin_t outFqin;
    EXPECT_EQ(ASDVGateway_Client_getOwnServiceFqin(mClient, &outFqin, &status),
              ASDVGateway_StatusCode_OK);

    EXPECT_STREQ(outFqin.sdvVmName, "myvm");
    EXPECT_STREQ(outFqin.packageName, kInitCommsParams.packageName);
    EXPECT_STREQ(outFqin.serviceBundleName, kInitCommsParams.serviceBundleName);
    EXPECT_STREQ(outFqin.serviceInstanceName, kInitCommsParams.serviceInstanceName);
}

TEST_F(SdvGatewayClientSdkTest, GetOwnServiceFqinFailsWhenOutServiceFqinIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_InitCommsParams_t initCommsParams = kInitCommsParams;

    ASSERT_EQ(ASDVGateway_Client_initComms(mClient, &initCommsParams, &status),
              ASDVGateway_StatusCode_OK);

    EXPECT_EQ(ASDVGateway_Client_getOwnServiceFqin(mClient, nullptr, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "outServiceFqin is null");
}

TEST_F(SdvGatewayClientSdkTest, GetOwnServiceFqinFailsWhenGetSelfIdentityFails) {
    StatusWithErrorMsg status;
    ASDVGateway_InitCommsParams_t initCommsParams = kInitCommsParams;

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
    ASDVGateway_InitCommsParams_t initCommsParams = kInitCommsParams;

    ASSERT_EQ(ASDVGateway_Client_initComms(mClient, &initCommsParams, &status),
              ASDVGateway_StatusCode_OK);

    auto fqin = sdv_comms::id::ServiceFqin::Create("myvm", kInitCommsParams.packageName,
                                                   kInitCommsParams.serviceBundleName,
                                                   kInitCommsParams.serviceInstanceName)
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
    ASDVGateway_InitCommsParams_t initCommsParams = kInitCommsParams;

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
    ASDVGateway_InitCommsParams_t initCommsParams = kInitCommsParams;

    ASSERT_EQ(ASDVGateway_Client_initComms(mClient, &initCommsParams, &status),
              ASDVGateway_StatusCode_OK);

    auto fqin = sdv_comms::id::ServiceFqin::Create("myvm", kInitCommsParams.packageName,
                                                   kInitCommsParams.serviceBundleName,
                                                   kInitCommsParams.serviceInstanceName)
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

TEST_F(SdvGatewayClientSdkTest, AllOtherFunctionsReturnUnimplemented) {
    StatusWithErrorMsg status;

    // 1. Service Discovery Functions
    EXPECT_EQ(ASDVGateway_Client_fetchServiceUnitsByType(mClient, nullptr, nullptr, nullptr,
                                                         &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);
    EXPECT_EQ(ASDVGateway_Client_fetchServiceUnitsByName(mClient, nullptr, nullptr, nullptr,
                                                         &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);
    EXPECT_EQ(ASDVGateway_Client_registerListenerForServiceUnitChangeByName(mClient, nullptr,
                                                                            nullptr, nullptr,
                                                                            nullptr, &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);
    EXPECT_EQ(ASDVGateway_Client_unregisterListenerForServiceUnitChangeByName(mClient, nullptr,
                                                                              &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);
    EXPECT_EQ(ASDVGateway_Client_registerListenerForServiceUnitChangeByType(mClient, nullptr,
                                                                            nullptr, nullptr,
                                                                            nullptr, &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);
    EXPECT_EQ(ASDVGateway_Client_unregisterListenerForServiceUnitChangeByType(mClient, nullptr,
                                                                              &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);

    // 2. Publisher / Subscriber Functions
    ASDVGateway_CreatePublicationParams_t createPublicationParams = {};
    EXPECT_EQ(ASDVGateway_Client_createPublication(mClient, &createPublicationParams, nullptr,
                                                   &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);
    EXPECT_EQ(ASDVGateway_Client_createPublicationV2(mClient, nullptr, nullptr, &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);
    EXPECT_EQ(ASDVGateway_Client_destroyPublication(mClient, 0, &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);
    EXPECT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, nullptr, nullptr, nullptr,
                                                              nullptr, nullptr, &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);
    EXPECT_EQ(ASDVGateway_Client_setNotificationCallbackForPublicationId(mClient, 0, nullptr,
                                                                         nullptr, &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);
    EXPECT_EQ(ASDVGateway_Client_unsubscribeFromPublication(mClient, 0, &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);
    EXPECT_EQ(ASDVGateway_Client_availableToRead(mClient, 0, nullptr, &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);
    EXPECT_EQ(ASDVGateway_Client_readAvailableMessages(mClient, 0, nullptr, 0, nullptr, &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);
    EXPECT_EQ(ASDVGateway_Client_readLatestAvailableMessages(mClient, 0, nullptr, 0, nullptr,
                                                             &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);
    EXPECT_EQ(ASDVGateway_Client_publishMessages(mClient, nullptr, 0, 0, &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);

    // 3. RPC support
    EXPECT_EQ(ASDVGateway_Client_isRpcAvailable(mClient), false);
    EXPECT_EQ(ASDVGateway_Client_isProcessBoundToSdvRpcNetworkInterface(mClient), false);
    EXPECT_EQ(ASDVGateway_Client_bindProcessToSdvRpcNetworkInterface(mClient, &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);
    EXPECT_EQ(ASDVGateway_Client_unbindProcessFromSdvRpcNetworkInterface(mClient, &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);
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
    EXPECT_EQ(ASDVGateway_Client_findRpcServerByName(mClient, nullptr, nullptr, nullptr, &status),
              ASDVGateway_StatusCode_UNIMPLEMENTED);
    EXPECT_EQ(ASDVGateway_Client_findRpcServerByNameWithFd(mClient, nullptr, nullptr, nullptr,
                                                           &status),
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

}  // namespace test
}  // namespace android::sdv::gateway::client
