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
#include "libsdvgatewayclient.h"

#include <aidl/google/sdv/gateway/service_discovery/PublisherUnitMetadata.h>
#include <aidl/google/sdv/gateway/service_discovery/UnitType.h>
#include <aidl/google/sdv/service_discovery/discovery/ServiceUnitDefinition.h>
#include <android/binder_auto_utils.h>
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
using aidl::google::sdv::gateway::data_tunnel::ClientDescriptor;
using aidl::google::sdv::gateway::data_tunnel::PublicationDescriptor;
using aidl::google::sdv::gateway::service_discovery::PublisherUnitMetadata;
using aidl::google::sdv::gateway::service_discovery::ServerUnitMetadata;
using aidl::google::sdv::gateway::service_discovery::UnitType;
using aidl::google::sdv::identity::ServiceFqin;
using aidl::google::sdv::identity::ServiceIdentity;
using aidl::google::sdv::service_discovery::common::metadata::ApplicationMetadata;
using aidl::google::sdv::service_discovery::discovery::IServiceUnitChangeListener;
using aidl::google::sdv::service_discovery::discovery::IServiceUnitFetchListener;
using aidl::google::sdv::service_discovery::discovery::ServiceUnitDefinition;
using aidl::google::sdv::service_discovery::discovery::UnitNameParameters;
using android::sdv::dt::core::InvalidTopicId;
using ndk::ScopedAStatus;
using ndk::ScopedFileDescriptor;

using TypedMetadata =
        aidl::google::sdv::service_discovery::common::metadata::ApplicationMetadata::TypedMetadata;
using ServiceDiscoveryPublisherUnitMetadata =
        aidl::google::sdv::service_discovery::common::metadata::PublisherUnitMetadata;
using ServiceDiscoveryServerUnitMetadata =
        aidl::google::sdv::service_discovery::common::metadata::ServerUnitMetadata;

using ::testing::_;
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

MATCHER_P(EqASDVGateway_ServiceUnitDefinitionPtrContent, ExpectedVal,
          "->aidlServiceUnitDefinition is " + ExpectedVal.toString()) {
    *result_listener << (arg == nullptr ? std::string("got nullptr")
                                        : "got " + arg->aidlServiceUnitDefinition.toString());
    return arg != nullptr && arg->aidlServiceUnitDefinition == ExpectedVal;
}

}  // namespace

/**
 * Base class for tests that use a initialized client and insecure RPC.
 */
class SdvGatewayClientDiscoveryTest : public SdvGatewayInsecureRpcClientTestBase {
protected:
    void SetUp() override {
        SdvGatewayInsecureRpcClientTestBase::SetUp();

        auto serviceFqin = ServiceFqin{
                .sdvVmName = "instance1",
                .sdvPackageName = "com.sdv.oem.user_preferences",
                .serviceBundleName = "UserPreferencesServiceBundle",
                .serviceInstanceName = "default",
        };
        auto serviceIdentity = ServiceIdentity{.name = serviceFqin};
        mServiceUnitDefinition =
                ServiceUnitDefinition{.identity = serviceIdentity,
                                      .unitType = aidl::google::sdv::service_discovery::common::
                                              UnitType{
                                                      .sdvPackageName = "a.b.c",
                                                      .serviceBundleName = "BundleName",
                                                      .typeName = "TypeName",
                                              }};

        mUnitNameDiscoveryArgs =
                ASDVGateway_UnitNameDiscoveryArgs_t{.sdvVmName = "instance1",
                                                    .packageName = "com.sdv.oem.user_preferences",
                                                    .serviceBundleName =
                                                            "UserPreferencesServiceBundle",
                                                    .serviceUnitName = "default"};
        mUnitNameParams = UnitNameParameters{
                .sdvVmName = std::make_optional("instance1"),
                .sdvPackageName = "com.sdv.oem.user_preferences",
                .serviceBundleName = "UserPreferencesServiceBundle",
                .unitName = std::make_optional("default"),
        };
        mUnitTypeToBeDiscovered = ASDVGateway_UnitType_t{
                .sdvPackageName = "a.b.c",
                .serviceBundleName = "BundleName",
                .unitTypeName = "TypeName",
        };
        mUnitNameParams = UnitNameParameters{
                .sdvVmName = std::make_optional("instance1"),
                .sdvPackageName = "com.sdv.oem.user_preferences",
                .serviceBundleName = "UserPreferencesServiceBundle",
                .unitName = std::make_optional("default"),
        };
    }

    void TearDown() override {
        mFetchServiceUnitsCallback = nullptr;
        mServiceUnitChangeListenerCallback = nullptr;
        SdvGatewayInsecureRpcClientTestBase::TearDown();
    }

    static void FetchServiceUnitsCallback(
            const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition, void* userData) {
        auto cb = static_cast<typeof(SdvGatewayClientDiscoveryTest::mFetchServiceUnitsCallback)*>(
                userData);
        (*cb)(serviceUnitDefinition);
    }

    static void ServiceUnitChangeListenerCallback(
            const ASDVGateway_ServiceUnitChangeEventType eventType,
            const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition, void* userData) {
        auto cb = static_cast<
                typeof(SdvGatewayClientDiscoveryTest::mServiceUnitChangeListenerCallback)*>(
                userData);
        SCOPED_TRACE(serviceUnitDefinition->aidlServiceUnitDefinition.toString());
        (*cb)(eventType, serviceUnitDefinition);
    }

    std::function<void(const ASDVGateway_ServiceUnitDefinition*)> mFetchServiceUnitsCallback;
    std::function<void(const ASDVGateway_ServiceUnitChangeEventType,
                       const ASDVGateway_ServiceUnitDefinition*)>
            mServiceUnitChangeListenerCallback;

    ServiceUnitDefinition mServiceUnitDefinition;
    UnitNameParameters mUnitNameParams;
    ASDVGateway_UnitNameDiscoveryArgs_t mUnitNameDiscoveryArgs;
    ASDVGateway_UnitType_t mUnitTypeToBeDiscovered;
};

TEST_F(SdvGatewayClientDiscoveryTest, FetchServiceUnitsByNameReturnsServiceUnitOnSuccess) {
    EXPECT_CALL(*mServiceDiscoveryAgent, fetchServiceUnitsByName(mUnitNameParams, _))
            .WillOnce([=, this](const UnitNameParameters&,
                                const std::shared_ptr<IServiceUnitFetchListener>& listener) {
                std::vector<ServiceUnitDefinition> defs{mServiceUnitDefinition};
                listener->onServiceUnitFound(defs);
                return ScopedAStatus::ok();
            });
    ASDVGateway_ServiceUnitDefinition receivedDiscoveredService;
    MockFunction<void(const ASDVGateway_ServiceUnitDefinition*)> fetchServiceUnitsCallback;
    EXPECT_CALL(fetchServiceUnitsCallback,
                Call(EqASDVGateway_ServiceUnitDefinitionPtrContent(mServiceUnitDefinition)))
            .Times(1);
    mFetchServiceUnitsCallback = fetchServiceUnitsCallback.AsStdFunction();

    auto returnStatusCode =
            ASDVGateway_Client_fetchServiceUnitsByName(mClient, &mUnitNameDiscoveryArgs,
                                                       FetchServiceUnitsCallback,
                                                       &mFetchServiceUnitsCallback, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
}

TEST_F(SdvGatewayClientDiscoveryTest,
       FetchServiceUnitsByNameReturnsErrorWhenServiceDiscoveryAgentCallFails) {
    EXPECT_CALL(*mServiceDiscoveryAgent, fetchServiceUnitsByName(mUnitNameParams, _))
            .WillOnce(Return(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                    ASDVGateway_StatusCode_UNAUTHENTICATED, "Mock error")));
    ASDVGateway_ServiceUnitDefinition receivedDiscoveredService;
    MockFunction<void(const ASDVGateway_ServiceUnitDefinition*)> fetchServiceUnitsCallback;
    mFetchServiceUnitsCallback = fetchServiceUnitsCallback.AsStdFunction();

    auto returnStatusCode =
            ASDVGateway_Client_fetchServiceUnitsByName(mClient, &mUnitNameDiscoveryArgs,
                                                       FetchServiceUnitsCallback,
                                                       &mFetchServiceUnitsCallback, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_THAT(mStatus.errorMessage, HasSubstr("Mock error"));
}

TEST_F(SdvGatewayClientDiscoveryTest, FetchServiceUnitsByNameReturnsErrorWhenCallbackNotProvided) {
    auto returnStatusCode =
            ASDVGateway_Client_fetchServiceUnitsByName(mClient, &mUnitNameDiscoveryArgs,
                                                       /* callback */ nullptr,
                                                       /* userdata */ nullptr, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_THAT(mStatus.errorMessage, HasSubstr("callback is null"));
}

TEST_F(SdvGatewayClientDiscoveryTest,
       FetchServiceUnitsByNameReturnsErrorWhenUnitNameDiscoveryArgsNotProvided) {
    ASDVGateway_ServiceUnitDefinition receivedDiscoveredService;
    MockFunction<void(const ASDVGateway_ServiceUnitDefinition*)> fetchServiceUnitsCallback;
    mFetchServiceUnitsCallback = fetchServiceUnitsCallback.AsStdFunction();

    auto returnStatusCode =
            ASDVGateway_Client_fetchServiceUnitsByName(mClient, /*unitNameDiscoveryArgs*/ nullptr,
                                                       FetchServiceUnitsCallback,
                                                       &mFetchServiceUnitsCallback, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "unitNameDiscoveryArgs is null");
}

TEST_F(SdvGatewayClientDiscoveryTest, RegisterListenerForServiceUnitChangeByNameCanGetUpdate) {
    std::shared_ptr<IServiceUnitChangeListener> aidlListener;
    EXPECT_CALL(*mServiceDiscoveryAgent,
                registerServiceUnitChangeListenerByName(mUnitNameParams, _))
            .WillOnce([&, this](const UnitNameParameters&,
                                const std::shared_ptr<IServiceUnitChangeListener>& listener) {
                aidlListener = listener;
                return ScopedAStatus::ok();
            });
    MockFunction<void(const ASDVGateway_ServiceUnitChangeEventType,
                      const ASDVGateway_ServiceUnitDefinition*)>
            serviceUnitChangeListenerCallback;
    EXPECT_CALL(serviceUnitChangeListenerCallback,
                Call(Eq(ASDVGateway_ServiceUnitChangeEventType_REGISTERED),
                     EqASDVGateway_ServiceUnitDefinitionPtrContent(mServiceUnitDefinition)))
            .Times(2);
    EXPECT_CALL(serviceUnitChangeListenerCallback,
                Call(Eq(ASDVGateway_ServiceUnitChangeEventType_UNREGISTERED),
                     EqASDVGateway_ServiceUnitDefinitionPtrContent(mServiceUnitDefinition)))
            .Times(1);
    mServiceUnitChangeListenerCallback = serviceUnitChangeListenerCallback.AsStdFunction();

    ASDVGateway_ServiceUnitChangeByNameListenerHandle* listenerHandle = nullptr;
    auto returnStatusCode = ASDVGateway_Client_registerListenerForServiceUnitChangeByName(
            mClient, &mUnitNameDiscoveryArgs, ServiceUnitChangeListenerCallback,
            &mServiceUnitChangeListenerCallback, &listenerHandle, &mStatus);
    aidlListener->onServiceUnitRegistered(mServiceUnitDefinition);
    aidlListener->onServiceUnitUnregistered(mServiceUnitDefinition);
    aidlListener->onServiceUnitRegistered(mServiceUnitDefinition);
    // Dispatcher is running in a background thread, wait for the event being propagated.
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_NE(listenerHandle, nullptr);
}

TEST_F(SdvGatewayClientDiscoveryTest,
       RegisterListenerForServiceUnitChangeByNameReturnsErrorWhenNameDiscoveryArgsNotProvided) {
    ASDVGateway_ServiceUnitChangeByNameListenerHandle* listenerHandle = nullptr;
    auto returnStatusCode = ASDVGateway_Client_registerListenerForServiceUnitChangeByName(
            mClient, /* unitNameDiscoveryArgs */ nullptr, ServiceUnitChangeListenerCallback,
            /* userData */ nullptr, &listenerHandle, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "unitNameDiscoveryArgs is null");
}

TEST_F(SdvGatewayClientDiscoveryTest,
       RegisterListenerForServiceUnitChangeByNameReturnsErrorWhenListenerCallbackNotProvided) {
    ASDVGateway_ServiceUnitChangeByNameListenerHandle* listenerHandle = nullptr;
    auto returnStatusCode =
            ASDVGateway_Client_registerListenerForServiceUnitChangeByName(mClient,
                                                                          &mUnitNameDiscoveryArgs,
                                                                          /* listenerCallback */
                                                                          nullptr,
                                                                          /* userData */ nullptr,
                                                                          &listenerHandle,
                                                                          &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "listenerCallback is null");
}

TEST_F(SdvGatewayClientDiscoveryTest,
       RegisterListenerForServiceUnitChangeByNameWhenServiceDiscoveryCallFails) {
    std::shared_ptr<IServiceUnitChangeListener> aidlListener;
    EXPECT_CALL(*mServiceDiscoveryAgent,
                registerServiceUnitChangeListenerByName(mUnitNameParams, _))
            .WillOnce(Return(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                    ASDVGateway_StatusCode_UNAUTHENTICATED, "Mock error")));

    ASDVGateway_ServiceUnitChangeByNameListenerHandle* listenerHandle = nullptr;
    auto returnStatusCode = ASDVGateway_Client_registerListenerForServiceUnitChangeByName(
            mClient, &mUnitNameDiscoveryArgs, ServiceUnitChangeListenerCallback,
            &mServiceUnitChangeListenerCallback, &listenerHandle, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_THAT(mStatus.errorMessage, HasSubstr("Mock error"));
}

TEST_F(SdvGatewayClientDiscoveryTest,
       UnegisterListenerForServiceUnitChangeByNameGetNoFurtherUpdates) {
    std::shared_ptr<IServiceUnitChangeListener> aidlListener;
    EXPECT_CALL(*mServiceDiscoveryAgent,
                registerServiceUnitChangeListenerByName(mUnitNameParams, _))
            .WillOnce([&, this](const UnitNameParameters&,
                                const std::shared_ptr<IServiceUnitChangeListener>& listener) {
                aidlListener = listener;
                return ScopedAStatus::ok();
            });
    EXPECT_CALL(*mServiceDiscoveryAgent,
                unregisterServiceUnitChangeListenerByName(mUnitNameParams, _))
            .WillOnce([](const UnitNameParameters&,
                         const std::shared_ptr<IServiceUnitChangeListener>&) {
                return ScopedAStatus::ok();
            });
    MockFunction<void(const ASDVGateway_ServiceUnitChangeEventType,
                      const ASDVGateway_ServiceUnitDefinition*)>
            serviceUnitChangeListenerCallback;
    EXPECT_CALL(serviceUnitChangeListenerCallback,
                Call(Eq(ASDVGateway_ServiceUnitChangeEventType_REGISTERED),
                     EqASDVGateway_ServiceUnitDefinitionPtrContent(mServiceUnitDefinition)))
            .Times(1);
    EXPECT_CALL(serviceUnitChangeListenerCallback,
                Call(Eq(ASDVGateway_ServiceUnitChangeEventType_UNREGISTERED),
                     EqASDVGateway_ServiceUnitDefinitionPtrContent(mServiceUnitDefinition)))
            .Times(1);
    mServiceUnitChangeListenerCallback = serviceUnitChangeListenerCallback.AsStdFunction();

    ASDVGateway_ServiceUnitChangeByNameListenerHandle* listenerHandle = nullptr;
    auto returnStatusCode1 = ASDVGateway_Client_registerListenerForServiceUnitChangeByName(
            mClient, &mUnitNameDiscoveryArgs, ServiceUnitChangeListenerCallback,
            &mServiceUnitChangeListenerCallback, &listenerHandle, &mStatus);
    aidlListener->onServiceUnitRegistered(mServiceUnitDefinition);
    aidlListener->onServiceUnitUnregistered(mServiceUnitDefinition);
    // Dispatcher is running in a background thread, wait for the event being propagated.
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    auto returnStatusCode2 =
            ASDVGateway_Client_unregisterListenerForServiceUnitChangeByName(mClient, listenerHandle,
                                                                            &mStatus);
    aidlListener->onServiceUnitRegistered(mServiceUnitDefinition);
    // Dispatcher is running in a background thread, wait for the event being propagated.
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    ASSERT_EQ(returnStatusCode1, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(returnStatusCode2, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_NE(listenerHandle, nullptr);
}

TEST_F(SdvGatewayClientDiscoveryTest,
       UnegisterListenerForServiceUnitChangeByNameReturnsErrorWhenHandleNotProvided) {
    std::shared_ptr<IServiceUnitChangeListener> aidlListener;
    EXPECT_CALL(*mServiceDiscoveryAgent,
                registerServiceUnitChangeListenerByName(mUnitNameParams, _))
            .WillOnce([&, this](const UnitNameParameters&,
                                const std::shared_ptr<IServiceUnitChangeListener>& listener) {
                aidlListener = listener;
                return ScopedAStatus::ok();
            });
    MockFunction<void(const ASDVGateway_ServiceUnitChangeEventType,
                      const ASDVGateway_ServiceUnitDefinition*)>
            serviceUnitChangeListenerCallback;
    mServiceUnitChangeListenerCallback = serviceUnitChangeListenerCallback.AsStdFunction();

    ASDVGateway_ServiceUnitChangeByNameListenerHandle* listenerHandle = nullptr;
    auto returnStatusCode1 = ASDVGateway_Client_registerListenerForServiceUnitChangeByName(
            mClient, &mUnitNameDiscoveryArgs, ServiceUnitChangeListenerCallback,
            &mServiceUnitChangeListenerCallback, &listenerHandle, &mStatus);

    auto returnStatusCode2 =
            ASDVGateway_Client_unregisterListenerForServiceUnitChangeByName(mClient,
                                                                            /* listenerHandle */
                                                                            nullptr, &mStatus);

    ASSERT_EQ(returnStatusCode1, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(returnStatusCode2, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "listenerHandle is null");
}

TEST_F(SdvGatewayClientDiscoveryTest,
       UnegisterListenerForServiceUnitChangeByNameReturnsErrorWhenServiceDiscoveryAgentCallFails) {
    std::shared_ptr<IServiceUnitChangeListener> aidlListener;
    EXPECT_CALL(*mServiceDiscoveryAgent,
                registerServiceUnitChangeListenerByName(mUnitNameParams, _))
            .WillOnce([&, this](const UnitNameParameters&,
                                const std::shared_ptr<IServiceUnitChangeListener>& listener) {
                aidlListener = listener;
                return ScopedAStatus::ok();
            });
    EXPECT_CALL(*mServiceDiscoveryAgent,
                unregisterServiceUnitChangeListenerByName(mUnitNameParams, _))
            .WillOnce(Return(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                    ASDVGateway_StatusCode_UNAUTHENTICATED, "Mock error")));
    MockFunction<void(const ASDVGateway_ServiceUnitChangeEventType,
                      const ASDVGateway_ServiceUnitDefinition*)>
            serviceUnitChangeListenerCallback;
    mServiceUnitChangeListenerCallback = serviceUnitChangeListenerCallback.AsStdFunction();

    ASDVGateway_ServiceUnitChangeByNameListenerHandle* listenerHandle = nullptr;
    auto returnStatusCode1 = ASDVGateway_Client_registerListenerForServiceUnitChangeByName(
            mClient, &mUnitNameDiscoveryArgs, ServiceUnitChangeListenerCallback,
            &mServiceUnitChangeListenerCallback, &listenerHandle, &mStatus);

    auto returnStatusCode2 =
            ASDVGateway_Client_unregisterListenerForServiceUnitChangeByName(mClient, listenerHandle,
                                                                            &mStatus);

    ASSERT_EQ(returnStatusCode1, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(returnStatusCode2, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_THAT(mStatus.errorMessage, HasSubstr("Mock error"));
}

TEST_F(SdvGatewayClientDiscoveryTest, FetchServiceUnitsByTypeReturnsServiceUnitOnSuccess) {
    EXPECT_CALL(*mServiceDiscoveryAgent,
                fetchServiceUnitsByType(mServiceUnitDefinition.unitType, _))
            .WillOnce([=, this](const aidl::google::sdv::service_discovery::common::UnitType&,
                                const std::shared_ptr<IServiceUnitFetchListener>& listener) {
                std::vector<ServiceUnitDefinition> defs{mServiceUnitDefinition};
                listener->onServiceUnitFound(defs);
                return ScopedAStatus::ok();
            });
    ASDVGateway_ServiceUnitDefinition receivedDiscoveredService;
    MockFunction<void(const ASDVGateway_ServiceUnitDefinition*)> fetchServiceUnitsCallback;
    EXPECT_CALL(fetchServiceUnitsCallback,
                Call(EqASDVGateway_ServiceUnitDefinitionPtrContent(mServiceUnitDefinition)))
            .Times(1);
    mFetchServiceUnitsCallback = fetchServiceUnitsCallback.AsStdFunction();

    auto returnStatusCode =
            ASDVGateway_Client_fetchServiceUnitsByType(mClient, &mUnitTypeToBeDiscovered,
                                                       FetchServiceUnitsCallback,
                                                       &mFetchServiceUnitsCallback, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
}

TEST_F(SdvGatewayClientDiscoveryTest, FetchServiceUnitsByTypeReturnsErrorWhenUnitTypeNotProvided) {
    ASDVGateway_ServiceUnitDefinition receivedDiscoveredService;
    MockFunction<void(const ASDVGateway_ServiceUnitDefinition*)> fetchServiceUnitsCallback;
    mFetchServiceUnitsCallback = fetchServiceUnitsCallback.AsStdFunction();

    auto returnStatusCode =
            ASDVGateway_Client_fetchServiceUnitsByType(mClient, /* unitType */ nullptr,
                                                       FetchServiceUnitsCallback,
                                                       &mFetchServiceUnitsCallback, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "unitType is null");
}

TEST_F(SdvGatewayClientDiscoveryTest, FetchServiceUnitsByTypeReturnsErrorWhenCallBackNotProvided) {
    ASDVGateway_ServiceUnitDefinition receivedDiscoveredService;

    auto returnStatusCode =
            ASDVGateway_Client_fetchServiceUnitsByType(mClient, &mUnitTypeToBeDiscovered,
                                                       /* callback */ nullptr,
                                                       /* userData */ nullptr, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "callback is null");
}

TEST_F(SdvGatewayClientDiscoveryTest,
       FetchServiceUnitsByTypeReturnsErrorWhenServiceDiscoveryAgentCallFails) {
    EXPECT_CALL(*mServiceDiscoveryAgent,
                fetchServiceUnitsByType(mServiceUnitDefinition.unitType, _))
            .WillOnce(Return(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                    ASDVGateway_StatusCode_UNAUTHENTICATED, "Mock error")));
    ASDVGateway_ServiceUnitDefinition receivedDiscoveredService;
    MockFunction<void(const ASDVGateway_ServiceUnitDefinition*)> fetchServiceUnitsCallback;
    mFetchServiceUnitsCallback = fetchServiceUnitsCallback.AsStdFunction();

    auto returnStatusCode =
            ASDVGateway_Client_fetchServiceUnitsByType(mClient, &mUnitTypeToBeDiscovered,
                                                       FetchServiceUnitsCallback,
                                                       &mFetchServiceUnitsCallback, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_THAT(mStatus.errorMessage, HasSubstr("Mock error"));
}

TEST_F(SdvGatewayClientDiscoveryTest, RegisterListenerForServiceUnitChangeByTypeCanGetUpdate) {
    std::shared_ptr<IServiceUnitChangeListener> aidlListener;
    EXPECT_CALL(*mServiceDiscoveryAgent,
                registerServiceUnitChangeListenerByType(mServiceUnitDefinition.unitType, _))
            .WillOnce([&, this](const aidl::google::sdv::service_discovery::common::UnitType&,
                                const std::shared_ptr<IServiceUnitChangeListener>& listener) {
                aidlListener = listener;
                return ScopedAStatus::ok();
            });
    MockFunction<void(const ASDVGateway_ServiceUnitChangeEventType,
                      const ASDVGateway_ServiceUnitDefinition*)>
            serviceUnitChangeListenerCallback;
    EXPECT_CALL(serviceUnitChangeListenerCallback,
                Call(Eq(ASDVGateway_ServiceUnitChangeEventType_REGISTERED),
                     EqASDVGateway_ServiceUnitDefinitionPtrContent(mServiceUnitDefinition)))
            .Times(2);
    EXPECT_CALL(serviceUnitChangeListenerCallback,
                Call(Eq(ASDVGateway_ServiceUnitChangeEventType_UNREGISTERED),
                     EqASDVGateway_ServiceUnitDefinitionPtrContent(mServiceUnitDefinition)))
            .Times(1);
    mServiceUnitChangeListenerCallback = serviceUnitChangeListenerCallback.AsStdFunction();

    ASDVGateway_ServiceUnitChangeByTypeListenerHandle* listenerHandle = nullptr;
    auto returnStatusCode = ASDVGateway_Client_registerListenerForServiceUnitChangeByType(
            mClient, &mUnitTypeToBeDiscovered, ServiceUnitChangeListenerCallback,
            &mServiceUnitChangeListenerCallback, &listenerHandle, &mStatus);
    aidlListener->onServiceUnitRegistered(mServiceUnitDefinition);
    aidlListener->onServiceUnitUnregistered(mServiceUnitDefinition);
    aidlListener->onServiceUnitRegistered(mServiceUnitDefinition);
    // Dispatcher is running in a background thread, wait for the event being propagated.
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_NE(listenerHandle, nullptr);
}

TEST_F(SdvGatewayClientDiscoveryTest,
       RegisterListenerForServiceUnitChangeByTypeReturnsErrorWhenServiceDiscoveryAgentCallFails) {
    EXPECT_CALL(*mServiceDiscoveryAgent,
                registerServiceUnitChangeListenerByType(mServiceUnitDefinition.unitType, _))
            .WillOnce(Return(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                    ASDVGateway_StatusCode_UNAUTHENTICATED, "Mock error")));
    MockFunction<void(const ASDVGateway_ServiceUnitChangeEventType,
                      const ASDVGateway_ServiceUnitDefinition*)>
            serviceUnitChangeListenerCallback;
    mServiceUnitChangeListenerCallback = serviceUnitChangeListenerCallback.AsStdFunction();

    ASDVGateway_ServiceUnitChangeByTypeListenerHandle* listenerHandle = nullptr;
    auto returnStatusCode = ASDVGateway_Client_registerListenerForServiceUnitChangeByType(
            mClient, &mUnitTypeToBeDiscovered, ServiceUnitChangeListenerCallback,
            &mServiceUnitChangeListenerCallback, &listenerHandle, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_THAT(mStatus.errorMessage, HasSubstr("Mock error"));
}

TEST_F(SdvGatewayClientDiscoveryTest,
       RegisterListenerForServiceUnitChangeByTypeReturnsErrorWhenUnitTypeNotProvided) {
    MockFunction<void(const ASDVGateway_ServiceUnitChangeEventType,
                      const ASDVGateway_ServiceUnitDefinition*)>
            serviceUnitChangeListenerCallback;
    mServiceUnitChangeListenerCallback = serviceUnitChangeListenerCallback.AsStdFunction();

    ASDVGateway_ServiceUnitChangeByTypeListenerHandle* listenerHandle = nullptr;
    auto returnStatusCode = ASDVGateway_Client_registerListenerForServiceUnitChangeByType(
            mClient, /* unitType */ nullptr, ServiceUnitChangeListenerCallback,
            &mServiceUnitChangeListenerCallback, &listenerHandle, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "unitType is null");
}

TEST_F(SdvGatewayClientDiscoveryTest,
       RegisterListenerForServiceUnitChangeByTypeReturnsErrorWhenCallbackNotProvided) {
    ASDVGateway_ServiceUnitChangeByTypeListenerHandle* listenerHandle = nullptr;
    auto returnStatusCode =
            ASDVGateway_Client_registerListenerForServiceUnitChangeByType(mClient,
                                                                          &mUnitTypeToBeDiscovered,
                                                                          /* callback */ nullptr,
                                                                          /* userdata */ nullptr,
                                                                          &listenerHandle,
                                                                          &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "listenerCallback is null");
}

TEST_F(SdvGatewayClientDiscoveryTest,
       UnegisterListenerForServiceUnitChangeByTypeGetNoFurtherUpdates) {
    std::shared_ptr<IServiceUnitChangeListener> aidlListener;
    EXPECT_CALL(*mServiceDiscoveryAgent,
                registerServiceUnitChangeListenerByType(mServiceUnitDefinition.unitType, _))
            .WillOnce([&, this](const aidl::google::sdv::service_discovery::common::UnitType&,
                                const std::shared_ptr<IServiceUnitChangeListener>& listener) {
                aidlListener = listener;
                return ScopedAStatus::ok();
            });
    EXPECT_CALL(*mServiceDiscoveryAgent,
                unregisterServiceUnitChangeListenerByType(mServiceUnitDefinition.unitType, _))
            .WillOnce([](const aidl::google::sdv::service_discovery::common::UnitType&,
                         const std::shared_ptr<IServiceUnitChangeListener>&) {
                return ScopedAStatus::ok();
            });
    MockFunction<void(const ASDVGateway_ServiceUnitChangeEventType,
                      const ASDVGateway_ServiceUnitDefinition*)>
            serviceUnitChangeListenerCallback;
    EXPECT_CALL(serviceUnitChangeListenerCallback,
                Call(Eq(ASDVGateway_ServiceUnitChangeEventType_REGISTERED),
                     EqASDVGateway_ServiceUnitDefinitionPtrContent(mServiceUnitDefinition)))
            .Times(1);
    EXPECT_CALL(serviceUnitChangeListenerCallback,
                Call(Eq(ASDVGateway_ServiceUnitChangeEventType_UNREGISTERED),
                     EqASDVGateway_ServiceUnitDefinitionPtrContent(mServiceUnitDefinition)))
            .Times(1);
    mServiceUnitChangeListenerCallback = serviceUnitChangeListenerCallback.AsStdFunction();

    ASDVGateway_ServiceUnitChangeByTypeListenerHandle* listenerHandle = nullptr;
    auto returnStatusCode1 = ASDVGateway_Client_registerListenerForServiceUnitChangeByType(
            mClient, &mUnitTypeToBeDiscovered, ServiceUnitChangeListenerCallback,
            &mServiceUnitChangeListenerCallback, &listenerHandle, &mStatus);
    aidlListener->onServiceUnitRegistered(mServiceUnitDefinition);
    aidlListener->onServiceUnitUnregistered(mServiceUnitDefinition);
    // Dispatcher is running in a background thread, wait for the event being propagated.
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    auto returnStatusCode2 =
            ASDVGateway_Client_unregisterListenerForServiceUnitChangeByType(mClient, listenerHandle,
                                                                            &mStatus);
    aidlListener->onServiceUnitRegistered(mServiceUnitDefinition);
    // Dispatcher is running in a background thread, wait for the event being propagated.
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    ASSERT_EQ(returnStatusCode1, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(returnStatusCode2, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_NE(listenerHandle, nullptr);
}

TEST_F(SdvGatewayClientDiscoveryTest,
       UnegisterListenerForServiceUnitChangeByTypeReturnsErrorWhenServiceDiscoveryAgentFails) {
    std::shared_ptr<IServiceUnitChangeListener> aidlListener;
    EXPECT_CALL(*mServiceDiscoveryAgent,
                registerServiceUnitChangeListenerByType(mServiceUnitDefinition.unitType, _))
            .WillOnce([&, this](const aidl::google::sdv::service_discovery::common::UnitType&,
                                const std::shared_ptr<IServiceUnitChangeListener>& listener) {
                aidlListener = listener;
                return ScopedAStatus::ok();
            });
    EXPECT_CALL(*mServiceDiscoveryAgent,
                unregisterServiceUnitChangeListenerByType(mServiceUnitDefinition.unitType, _))
            .WillOnce(Return(ScopedAStatus::fromServiceSpecificErrorWithMessage(
                    ASDVGateway_StatusCode_UNAUTHENTICATED, "Mock error")));
    MockFunction<void(const ASDVGateway_ServiceUnitChangeEventType,
                      const ASDVGateway_ServiceUnitDefinition*)>
            serviceUnitChangeListenerCallback;
    mServiceUnitChangeListenerCallback = serviceUnitChangeListenerCallback.AsStdFunction();

    ASDVGateway_ServiceUnitChangeByTypeListenerHandle* listenerHandle = nullptr;
    ASDVGateway_Client_registerListenerForServiceUnitChangeByType(
            mClient, &mUnitTypeToBeDiscovered, ServiceUnitChangeListenerCallback,
            &mServiceUnitChangeListenerCallback, &listenerHandle, &mStatus);
    auto returnStatusCode =
            ASDVGateway_Client_unregisterListenerForServiceUnitChangeByType(mClient, listenerHandle,
                                                                            &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_UNAUTHENTICATED);
    ASSERT_THAT(mStatus.errorMessage, HasSubstr("Mock error"));
}

TEST_F(SdvGatewayClientDiscoveryTest,
       UnegisterListenerForServiceUnitChangeByTypeReturnsErrorWhenListenerHandleNotProvided) {
    std::shared_ptr<IServiceUnitChangeListener> aidlListener;
    EXPECT_CALL(*mServiceDiscoveryAgent,
                registerServiceUnitChangeListenerByType(mServiceUnitDefinition.unitType, _))
            .WillOnce([&, this](const aidl::google::sdv::service_discovery::common::UnitType&,
                                const std::shared_ptr<IServiceUnitChangeListener>& listener) {
                aidlListener = listener;
                return ScopedAStatus::ok();
            });
    MockFunction<void(const ASDVGateway_ServiceUnitChangeEventType,
                      const ASDVGateway_ServiceUnitDefinition*)>
            serviceUnitChangeListenerCallback;
    mServiceUnitChangeListenerCallback = serviceUnitChangeListenerCallback.AsStdFunction();

    ASDVGateway_ServiceUnitChangeByTypeListenerHandle* listenerHandle = nullptr;
    ASDVGateway_Client_registerListenerForServiceUnitChangeByType(
            mClient, &mUnitTypeToBeDiscovered, ServiceUnitChangeListenerCallback,
            &mServiceUnitChangeListenerCallback, &listenerHandle, &mStatus);
    auto returnStatusCode =
            ASDVGateway_Client_unregisterListenerForServiceUnitChangeByType(mClient,
                                                                            /* listenerHandle */
                                                                            nullptr, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "listenerHandle is null");
}

class SdvGatewayClientDiscoveryServiceUnitDefinitionTest : public SdvGatewayClientDiscoveryTest {
protected:
    void SetUp() override {
        SdvGatewayClientDiscoveryTest::SetUp();

        auto serviceFqin = ServiceFqin{
                .sdvVmName = "instance1",
                .sdvPackageName = "com.sdv.oem.user_preferences",
                .serviceBundleName = "UserPreferencesServiceBundle",
                .serviceInstanceName = "default",
        };
        auto serviceIdentity = ServiceIdentity{.name = serviceFqin};
        auto unitType = aidl::google::sdv::service_discovery::common::UnitType{
                .sdvPackageName = "a.b.c",
                .serviceBundleName = "BundleName",
                .typeName = "TypeName",
        };
        mServiceDefinition = {
                ServiceUnitDefinition{.identity = serviceIdentity,
                                      .unitType = unitType,
                                      .appMetadata = ApplicationMetadata{
                                              .valueHolder = {0x0, 0x42},
                                              .typedMetadata = TypedMetadata(
                                                      ServiceDiscoveryServerUnitMetadata{
                                                              .version = 1234}),
                                      }}};
        mPublisherDefinition = {
                ServiceUnitDefinition{.identity = serviceIdentity,
                                      .unitType = unitType,
                                      .appMetadata = ApplicationMetadata{
                                              .valueHolder = {0x0, 0x42},
                                              .typedMetadata = TypedMetadata(
                                                      ServiceDiscoveryPublisherUnitMetadata{
                                                              .version = 4321,
                                                              .message_size = 1122,
                                                              .message_count = 4242,
                                                              .topic_name = "i-love-topics",
                                                      }),
                                      }}};
    }

    ASDVGateway_ServiceUnitDefinition mServiceDefinition;
    ASDVGateway_ServiceUnitDefinition mPublisherDefinition;
};

// SdvGatewayClientDiscoveryImpl::getValueHolderSizeBytes

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       GetValueHolderSizeBytesFillsBufferSizeOnSuccess) {
    uint32_t responseValueHolderSize;

    auto returnStatusCode =
            ASDVGateway_ServiceUnitDefinition_getValueHolderSizeBytes(mClient, &mServiceDefinition,
                                                                      &responseValueHolderSize,
                                                                      &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_EQ(responseValueHolderSize, 2u);
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       GetValueHolderSizeBytesReturnsErrorForNullServiceUnitDefinition) {
    uint32_t responseValueHolderSize;

    auto returnStatusCode =
            ASDVGateway_ServiceUnitDefinition_getValueHolderSizeBytes(mClient, nullptr,
                                                                      &responseValueHolderSize,
                                                                      &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "serviceUnitDefinition is null");
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       GetValueHolderSizeBytesReturnsErrorForNullOutVariable) {
    auto returnStatusCode =
            ASDVGateway_ServiceUnitDefinition_getValueHolderSizeBytes(mClient, &mServiceDefinition,
                                                                      nullptr, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "outValueHolderSize is null");
}

// SdvGatewayClientDiscoveryImpl::getValueHolderBuffer

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       GetValueHolderBufferFillsBufferOnSuccess) {
    uint8_t buffer[2];

    auto returnStatusCode =
            ASDVGateway_ServiceUnitDefinition_getValueHolderBuffer(mClient, &mServiceDefinition,
                                                                   sizeof(buffer), buffer,
                                                                   &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_EQ(buffer[0], 0u);
    ASSERT_EQ(buffer[1], 0x42);
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       GetValueHolderBufferReturnsErrorForNullServiceUnitDefinition) {
    uint8_t buffer[2];

    auto returnStatusCode =
            ASDVGateway_ServiceUnitDefinition_getValueHolderBuffer(mClient, nullptr, sizeof(buffer),
                                                                   buffer, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "serviceUnitDefinition is null");
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       GetValueHolderBufferReturnsErrorForNullOutVariable) {
    auto returnStatusCode =
            ASDVGateway_ServiceUnitDefinition_getValueHolderBuffer(mClient, &mServiceDefinition, 0,
                                                                   nullptr, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "outValueHolder is null");
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       GetValueHolderBufferReturnsErrorForSmallBuffer) {
    uint8_t buffer[1];

    auto returnStatusCode =
            ASDVGateway_ServiceUnitDefinition_getValueHolderBuffer(mClient, &mServiceDefinition,
                                                                   sizeof(buffer), buffer,
                                                                   &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "size of valueHolder buffer is less than size of metadata");
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       GetServiceUnitIdentifierReturnsServiceIdentifier) {
    ASDVGateway_ServiceUnitIdentifier_t outGatewayServiceUnitIdentifier;

    auto returnStatusCode = ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(
            mClient, &mServiceDefinition, &outGatewayServiceUnitIdentifier, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_STREQ(outGatewayServiceUnitIdentifier.serviceFqin.sdvVmName, "instance1");
    ASSERT_STREQ(outGatewayServiceUnitIdentifier.serviceFqin.packageName,
                 "com.sdv.oem.user_preferences");
    ASSERT_STREQ(outGatewayServiceUnitIdentifier.serviceFqin.serviceBundleName,
                 "UserPreferencesServiceBundle");
    ASSERT_STREQ(outGatewayServiceUnitIdentifier.serviceFqin.serviceInstanceName, "default");
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       GetServiceUnitIdentifierReturnsErrorForNullServiceDefinition) {
    ASDVGateway_ServiceUnitIdentifier_t outGatewayServiceUnitIdentifier;

    auto returnStatusCode = ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(
            mClient, nullptr, &outGatewayServiceUnitIdentifier, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "serviceUnitDefinition is null");
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       GetServiceUnitIdentifierReturnsErrorForNullOutServiceUnitIdentifier) {
    auto returnStatusCode =
            ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(mClient, &mServiceDefinition,
                                                                       nullptr, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "outServiceUnitIdentifier is null");
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest, GetServiceUnitTypeReturnsUnitType) {
    ASDVGateway_UnitType_t outUnitType;

    auto returnStatusCode =
            ASDVGateway_ServiceUnitDefinition_getUnitType(mClient, &mServiceDefinition,
                                                          &outUnitType, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_STREQ(outUnitType.sdvPackageName, "a.b.c");
    ASSERT_STREQ(outUnitType.serviceBundleName, "BundleName");
    ASSERT_STREQ(outUnitType.unitTypeName, "TypeName");
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       GetServiceUnitTypeReturnsErrorForNullServiceDefinition) {
    ASDVGateway_UnitType_t outUnitType;

    auto returnStatusCode =
            ASDVGateway_ServiceUnitDefinition_getUnitType(mClient, nullptr, &outUnitType, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "serviceUnitDefinition is null");
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       GetServiceUnitTypeReturnsErrorForNullOutUnitType) {
    auto returnStatusCode =
            ASDVGateway_ServiceUnitDefinition_getUnitType(mClient, &mServiceDefinition, nullptr,
                                                          &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "outUnitType is null");
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       GetServiceUnitMetadataReturnsServiceMetadata) {
    ASDVGateway_ServerUnitMetadata_t outGatewayServerUnitMetadata;

    auto returnStatusCode =
            ASDVGateway_ServiceUnitDefinition_getServerUnitMetadata(mClient, &mServiceDefinition,
                                                                    &outGatewayServerUnitMetadata,
                                                                    &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_EQ(outGatewayServerUnitMetadata.version, 1234u);
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       GetServiceUnitMetadataReturnsErrorForPublisherDefinition) {
    ASDVGateway_ServerUnitMetadata_t outGatewayServerUnitMetadata;

    auto returnStatusCode =
            ASDVGateway_ServiceUnitDefinition_getServerUnitMetadata(mClient, &mPublisherDefinition,
                                                                    &outGatewayServerUnitMetadata,
                                                                    &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_STREQ(mStatus.errorMessage, "Not an RPC server unit");
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       GetServiceUnitMetadataReturnsErrorForNullServerDefinition) {
    ASDVGateway_ServerUnitMetadata_t outGatewayServerUnitMetadata;

    auto returnStatusCode =
            ASDVGateway_ServiceUnitDefinition_getServerUnitMetadata(mClient, nullptr,
                                                                    &outGatewayServerUnitMetadata,
                                                                    &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "serviceUnitDefinition is null");
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       GetServiceUnitMetadataReturnsErrorForNullOutGatewayServerUnitMetadata) {
    auto returnStatusCode =
            ASDVGateway_ServiceUnitDefinition_getServerUnitMetadata(mClient, &mPublisherDefinition,
                                                                    nullptr, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "outServerUnitMetadata is null");
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       HasServerUnitMetadataReturnsTrueForServerUnitMetadata) {
    ASSERT_TRUE(
            ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata(mClient, &mServiceDefinition));
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       HasServerUnitMetadataReturnsFalseForPublisherUnitMetadata) {
    ASSERT_FALSE(ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata(mClient,
                                                                         &mPublisherDefinition));
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       HasServerUnitMetadataReturnsFalseForNullptr) {
    ASSERT_FALSE(ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata(mClient, nullptr));
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       GetPublisherUnitMetadataReturnsPublisherMetadata) {
    ASDVGateway_PublisherUnitMetadata_t outGatewayPublisherUnitMetadata;

    auto returnStatusCode = ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadata(
            mClient, &mPublisherDefinition, &outGatewayPublisherUnitMetadata, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_EQ(outGatewayPublisherUnitMetadata.version, 4321u);
    ASSERT_EQ(outGatewayPublisherUnitMetadata.messageSizeBytes, 1122u);
    ASSERT_EQ(outGatewayPublisherUnitMetadata.messageCount, 4242u);
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       GetPublisherUnitMetadataReturnsErrorForServerDefinition) {
    ASDVGateway_PublisherUnitMetadata_t outGatewayPublisherUnitMetadata;

    auto returnStatusCode = ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadata(
            mClient, &mServiceDefinition, &outGatewayPublisherUnitMetadata, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_FAILED_PRECONDITION);
    ASSERT_STREQ(mStatus.errorMessage, "Not a Publisher unit");
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       GetPublisherUnitMetadataReturnsErrorForNullServerDefinition) {
    ASDVGateway_PublisherUnitMetadata_t outGatewayPublisherUnitMetadata;

    auto returnStatusCode = ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadata(
            mClient, nullptr, &outGatewayPublisherUnitMetadata, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "serviceUnitDefinition is null");
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       GetPublisherUnitMetadataReturnsErrorForNullOutGatewayPublisherUnitMetadata) {
    auto returnStatusCode =
            ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadata(mClient,
                                                                       &mPublisherDefinition,
                                                                       nullptr, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(mStatus.errorMessage, "outPublisherUnitMetadata is null");
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       GetPublisherUnitMetadataV2ReturnsPublisherMetadata) {
    ASDVGateway_PublisherUnitMetadataV2_t outGatewayPublisherUnitMetadata;

    auto returnStatusCode = ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadataV2(
            mClient, &mPublisherDefinition, &outGatewayPublisherUnitMetadata, &mStatus);

    ASSERT_EQ(returnStatusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(mStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(mStatus.errorMessage, "");
    ASSERT_EQ(outGatewayPublisherUnitMetadata.version, 4321u);
    ASSERT_EQ(outGatewayPublisherUnitMetadata.messageSizeBytes, 1122u);
    ASSERT_EQ(outGatewayPublisherUnitMetadata.messageCount, 4242u);
    ASSERT_STREQ(outGatewayPublisherUnitMetadata.topicName, "i-love-topics");
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       HasPublisherUnitMetadataReturnsTrueForPublisherUnitMetadata) {
    ASSERT_TRUE(ASDVGateway_ServiceUnitDefinition_hasPublisherUnitMetadata(mClient,
                                                                           &mPublisherDefinition));
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       HasPublisherUnitMetadataReturnsFalseForServerUnitMetadata) {
    ASSERT_FALSE(ASDVGateway_ServiceUnitDefinition_hasPublisherUnitMetadata(mClient,
                                                                            &mServiceDefinition));
}

TEST_F(SdvGatewayClientDiscoveryServiceUnitDefinitionTest,
       HasPublisherUnitMetadataReturnsFalseForNullptr) {
    ASSERT_FALSE(ASDVGateway_ServiceUnitDefinition_hasPublisherUnitMetadata(mClient, nullptr));
}

}  // namespace test
}  // namespace android::sdv::gateway::client
