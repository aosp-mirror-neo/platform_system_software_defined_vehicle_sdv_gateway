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
#include "SubscriptionManager.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <chrono>
#include <future>
#include <thread>
#include <vector>

#include <sdv/mock_sdv_comms.hpp>
#include <sdv/sdv_comms.hpp>

namespace android::sdv::gateway::client {
namespace test {

using ::testing::_;
using ::testing::DoAll;
using ::testing::Eq;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::SaveArg;

class SubscriptionManagerTest : public ::testing::Test {
protected:
    void SetUp() override {
        OverrideGetSdvCommsFnForTesting([this](const sdv_comms::id::ServiceFqin&) {
            return ::sdv::SdvResult<std::reference_wrapper<sdv_comms::SdvComms>>(mMockSdvComms);
        });

        StatusWithErrorMsg status;
        ASSERT_EQ(ASDVGateway_Client_new(&mClient, &status), ASDVGateway_StatusCode_OK);
        ASSERT_NE(mClient, nullptr);

        constexpr ASDVGateway_InitCommsParams_t kLocalInitCommsParams = {
                .packageName = "test.package.name",
                .serviceBundleName = "TestBundle",
                .serviceInstanceName = "default",
        };
        ASSERT_EQ(ASDVGateway_Client_initComms(mClient, &kLocalInitCommsParams, &status),
                  ASDVGateway_StatusCode_OK);
    }

    void TearDown() override {
        if (mClient != nullptr) {
            StatusWithErrorMsg status;
            EXPECT_EQ(ASDVGateway_Client_delete(mClient, &status), ASDVGateway_StatusCode_OK);
            mClient = nullptr;
        }
        OverrideGetSdvCommsFnForTesting(nullptr);
    }

    sdv_comms::dt::MockSubscriber* createAndStubMockSubscriber(
            const std::string& publisherUnitName = "my-publisher",
            const std::string& vmName = "my-vm",
            const std::string& packageName = "test.package.name",
            const std::string& bundleName = "TestBundle", int32_t messageSize = kMessageSizeBytes,
            int32_t messageCount = kMessageCount) {
        auto mockSubscriber = std::make_unique<sdv_comms::dt::MockSubscriber>();
        auto* mockSubscriberPtr = mockSubscriber.get();

        auto pubMetadataResult = sdv_comms::sd::PublisherUnitMetadata::Create();
        EXPECT_TRUE(pubMetadataResult.IsValid());
        EXPECT_TRUE(pubMetadataResult.SetMessageSize(messageSize).isOk());
        EXPECT_TRUE(pubMetadataResult.SetMessageCount(messageCount).isOk());

        EXPECT_CALL(*mockSubscriberPtr, GetMetadata()).WillRepeatedly(Return(pubMetadataResult));

        auto serviceFqin =
                sdv_comms::id::ServiceFqin::Create(vmName, packageName, bundleName, "default")
                        .value();
        auto serviceId = sdv_comms::id::ServiceIdentity::Create(42, serviceFqin, {}).value();
        auto unitId = sdv_comms::id::UnitIdentifier::Create(serviceId, publisherUnitName).value();

        std::vector<sdv_comms::sd::ServiceUnitDefinition> units = {
                {
                        .unit_identifier = unitId,
                        .unit_type =
                                sdv_comms::sd::UnitType::Create(packageName, bundleName, "MyType")
                                        .value(),
                        .location = sdv_comms::sd::ServiceUnitDefinition::RelativeLocation::
                                LocalSdvInstance,
                },
        };

        EXPECT_CALL(mMockSdvComms, ListUnitsByName(_)).WillOnce(Return(units));
        EXPECT_CALL(mMockSdvComms, CreateSubscriber(Eq(unitId), _))
                .WillOnce([sub = std::move(mockSubscriber)](const sdv_comms::id::UnitIdentifier&,
                                                            sdv_comms::dt::Subscriber::
                                                                    CreateOptions) mutable {
                    return ::sdv::SdvResult<std::unique_ptr<sdv_comms::dt::Subscriber>>(
                            std::move(sub));
                });

        return mockSubscriberPtr;
    }

    struct SubscriptionSetup {
        sdv_comms::dt::MockSubscriber* mockSubscriberPtr = nullptr;
        int32_t publicationId = 0;
    };

    SubscriptionSetup subscribeTestHelper(
            ASDVGateway_SubscriptionNotificationCallback notificationCallback = nullptr,
            void* userData = nullptr, const ASDVGateway_Subscriber_Options_t* options = nullptr) {
        auto* mockSubscriberPtr = createAndStubMockSubscriber();
        ASDVGateway_SubscribeToPublicationByNameParams_t subscribeParams = {
                .sdvVmName = "my-vm",
                .packageName = "test.package.name",
                .serviceBundleName = "TestBundle",
                .serviceUnitName = "my-publisher",
        };
        ASDVGateway_PublicationMetadata_t outMetadata{};
        StatusWithErrorMsg status;
        EXPECT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, &subscribeParams,
                                                                  options, notificationCallback,
                                                                  userData, &outMetadata, &status),
                  ASDVGateway_StatusCode_OK);
        return {mockSubscriberPtr, outMetadata.publicationId};
    }

    NiceMock<sdv_comms::MockSdvComms> mMockSdvComms;
    ASDVGateway_Client* mClient{nullptr};

    static constexpr int32_t kMessageSizeBytes = 64;
    static constexpr int32_t kMessageCount = 16;
};

TEST_F(SubscriptionManagerTest, SubscribeToPublicationByNameSucceeds) {
    StatusWithErrorMsg status;

    auto mockSubscriber = std::make_unique<sdv_comms::dt::MockSubscriber>();
    auto* mockSubscriberPtr = mockSubscriber.get();

    auto pubMetadataResult = sdv_comms::sd::PublisherUnitMetadata::Create();
    ASSERT_TRUE(pubMetadataResult.IsValid());
    ASSERT_TRUE(pubMetadataResult.SetMessageSize(kMessageSizeBytes).isOk());
    ASSERT_TRUE(pubMetadataResult.SetMessageCount(kMessageCount).isOk());

    EXPECT_CALL(*mockSubscriberPtr, GetMetadata()).WillRepeatedly(Return(pubMetadataResult));

    // Stub discovery call
    auto serviceFqin = sdv_comms::id::ServiceFqin::Create("my-vm", "test.package.name",
                                                          "TestBundle", "default")
                               .value();
    auto serviceId = sdv_comms::id::ServiceIdentity::Create(42, serviceFqin, {}).value();
    auto unitId = sdv_comms::id::UnitIdentifier::Create(serviceId, "my-publisher").value();

    std::vector<sdv_comms::sd::ServiceUnitDefinition> units = {
            {
                    .unit_identifier = unitId,
                    .unit_type = sdv_comms::sd::UnitType::Create("test.package.name", "TestBundle",
                                                                 "MyType")
                                         .value(),
                    .location = sdv_comms::sd::ServiceUnitDefinition::RelativeLocation::
                            LocalSdvInstance,
            },
    };

    EXPECT_CALL(mMockSdvComms, ListUnitsByName(_)).WillOnce(Return(units));

    EXPECT_CALL(mMockSdvComms, CreateSubscriber(Eq(unitId), _))
            .WillOnce([&](const sdv_comms::id::UnitIdentifier&,
                          sdv_comms::dt::Subscriber::CreateOptions options) {
                EXPECT_FALSE(options.fetch_last_message);
                return ::sdv::SdvResult<std::unique_ptr<sdv_comms::dt::Subscriber>>(
                        std::move(mockSubscriber));
            });

    ASDVGateway_SubscribeToPublicationByNameParams_t subscribeParams = {
            .sdvVmName = "my-vm",
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "my-publisher",
    };

    ASDVGateway_PublicationMetadata_t outMetadata;
    EXPECT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, &subscribeParams, nullptr,
                                                              nullptr, nullptr, &outMetadata,
                                                              &status),
              ASDVGateway_StatusCode_OK)
            << "Error message: " << status.errorMessage;

    EXPECT_EQ(outMetadata.messageSizeBytes, kMessageSizeBytes);
    EXPECT_EQ(outMetadata.messageCount, kMessageCount);
    EXPECT_GT(outMetadata.publicationId, 0);

    EXPECT_CALL(*mockSubscriberPtr, Die()).Times(1);
}

TEST_F(SubscriptionManagerTest, SubscribeToPublicationByNameWithCallbackSucceeds) {
    StatusWithErrorMsg status;

    auto mockSubscriber = std::make_unique<sdv_comms::dt::MockSubscriber>();
    auto* mockSubscriberPtr = mockSubscriber.get();

    auto pubMetadataResult = sdv_comms::sd::PublisherUnitMetadata::Create();
    ASSERT_TRUE(pubMetadataResult.IsValid());
    ASSERT_TRUE(pubMetadataResult.SetMessageSize(kMessageSizeBytes).isOk());
    ASSERT_TRUE(pubMetadataResult.SetMessageCount(kMessageCount).isOk());

    EXPECT_CALL(*mockSubscriberPtr, GetMetadata()).WillRepeatedly(Return(pubMetadataResult));

    // Stub discovery call
    auto serviceFqin = sdv_comms::id::ServiceFqin::Create("my-vm", "test.package.name",
                                                          "TestBundle", "default")
                               .value();
    auto serviceId = sdv_comms::id::ServiceIdentity::Create(42, serviceFqin, {}).value();
    auto unitId = sdv_comms::id::UnitIdentifier::Create(serviceId, "my-publisher").value();

    std::vector<sdv_comms::sd::ServiceUnitDefinition> units = {
            {
                    .unit_identifier = unitId,
                    .unit_type = sdv_comms::sd::UnitType::Create("test.package.name", "TestBundle",
                                                                 "MyType")
                                         .value(),
                    .location = sdv_comms::sd::ServiceUnitDefinition::RelativeLocation::
                            LocalSdvInstance,
            },
    };

    EXPECT_CALL(mMockSdvComms, ListUnitsByName(_)).WillOnce(Return(units));

    sdv_comms::dt::Subscriber::NotificationCallback capturedCallback;
    EXPECT_CALL(*mockSubscriberPtr, SetNotificationHandler(_, Eq(100u)))
            .WillOnce(DoAll(SaveArg<0>(&capturedCallback),
                            Return(::sdv::SdvStatus(::sdv::SdvStatusCode::kOk))));

    EXPECT_CALL(mMockSdvComms, CreateSubscriber(Eq(unitId), _))
            .WillOnce([&](const sdv_comms::id::UnitIdentifier&,
                          sdv_comms::dt::Subscriber::CreateOptions) {
                return ::sdv::SdvResult<std::unique_ptr<sdv_comms::dt::Subscriber>>(
                        std::move(mockSubscriber));
            });

    ASDVGateway_SubscribeToPublicationByNameParams_t subscribeParams = {
            .sdvVmName = "my-vm",
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "my-publisher",
    };

    ASDVGateway_Subscriber_Options_t options = {
            .flags = ASDVGATEWAY_SUBSCRIBER_OPTIONS_FLAG_NONE,
            .minIntervalMs = 100,
    };

    struct CallbackData {
        std::mutex mutex;
        std::condition_variable cv;
        bool triggered = false;
        int32_t publicationId = 0;
    } callbackData;

    auto notificationCallback = [](const ASDVGateway_SubscriptionNotificationData_t* event,
                                   void* userData) {
        auto* data = static_cast<CallbackData*>(userData);
        std::lock_guard<std::mutex> lock(data->mutex);
        data->triggered = true;
        data->publicationId = event->publication.publicationId;
        data->cv.notify_one();
    };

    ASDVGateway_PublicationMetadata_t outMetadata;
    EXPECT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, &subscribeParams, &options,
                                                              notificationCallback, &callbackData,
                                                              &outMetadata, &status),
              ASDVGateway_StatusCode_OK)
            << "Error message: " << status.errorMessage;

    ASSERT_TRUE(capturedCallback);
    capturedCallback(sdv_comms::dt::Subscriber::NotificationType::DataAvailable);

    {
        std::unique_lock<std::mutex> lock(callbackData.mutex);
        callbackData.cv.wait(lock, [&]() { return callbackData.triggered; });
    }

    EXPECT_TRUE(callbackData.triggered);
    EXPECT_EQ(callbackData.publicationId, outMetadata.publicationId);

    EXPECT_CALL(*mockSubscriberPtr, Die()).Times(1);
}

TEST_F(SubscriptionManagerTest, AvailableToReadSucceeds) {
    StatusWithErrorMsg status;
    auto [mockSubscriberPtr, publicationId] = subscribeTestHelper();

    EXPECT_CALL(*mockSubscriberPtr, AvailableToRead()).WillOnce(Return(5u));

    uint32_t outAvailable = 0;
    EXPECT_EQ(ASDVGateway_Client_availableToRead(mClient, publicationId, &outAvailable, &status),
              ASDVGateway_StatusCode_OK);
    EXPECT_EQ(outAvailable, 5u);

    EXPECT_CALL(*mockSubscriberPtr, Die()).Times(1);
}

TEST_F(SubscriptionManagerTest, ReadAvailableMessagesReadsUpToCapacity) {
    StatusWithErrorMsg status;
    auto [mockSubscriberPtr, publicationId] = subscribeTestHelper();

    // Available messages: 5
    // Buffer capacity: fits 2 messages (2 * kMessageSizeBytes)
    EXPECT_CALL(*mockSubscriberPtr, AvailableToRead()).WillOnce(Return(5u));
    EXPECT_CALL(*mockSubscriberPtr, ReadMessages(_, Eq(2 * kMessageSizeBytes)))
            .WillOnce(Return(2u));

    std::vector<uint8_t> buffer(2 * kMessageSizeBytes);
    uint32_t outActualMessageCount = 0;
    EXPECT_EQ(ASDVGateway_Client_readAvailableMessages(mClient, publicationId, buffer.data(),
                                                       buffer.size(), &outActualMessageCount,
                                                       &status),
              ASDVGateway_StatusCode_OK);
    EXPECT_EQ(outActualMessageCount, 2u);

    EXPECT_CALL(*mockSubscriberPtr, Die()).Times(1);
}

TEST_F(SubscriptionManagerTest, ReadLatestAvailableMessagesSkipsOldest) {
    StatusWithErrorMsg status;

    auto mockSubscriber = std::make_unique<sdv_comms::dt::MockSubscriber>();
    auto* mockSubscriberPtr = mockSubscriber.get();

    auto pubMetadataResult = sdv_comms::sd::PublisherUnitMetadata::Create();
    ASSERT_TRUE(pubMetadataResult.IsValid());
    ASSERT_TRUE(pubMetadataResult.SetMessageSize(kMessageSizeBytes).isOk());
    ASSERT_TRUE(pubMetadataResult.SetMessageCount(kMessageCount).isOk());

    EXPECT_CALL(*mockSubscriberPtr, GetMetadata()).WillRepeatedly(Return(pubMetadataResult));

    // Stub discovery call
    auto serviceFqin = sdv_comms::id::ServiceFqin::Create("my-vm", "test.package.name",
                                                          "TestBundle", "default")
                               .value();
    auto serviceId = sdv_comms::id::ServiceIdentity::Create(42, serviceFqin, {}).value();
    auto unitId = sdv_comms::id::UnitIdentifier::Create(serviceId, "my-publisher").value();

    std::vector<sdv_comms::sd::ServiceUnitDefinition> units = {
            {
                    .unit_identifier = unitId,
                    .unit_type = sdv_comms::sd::UnitType::Create("test.package.name", "TestBundle",
                                                                 "MyType")
                                         .value(),
                    .location = sdv_comms::sd::ServiceUnitDefinition::RelativeLocation::
                            LocalSdvInstance,
            },
    };

    EXPECT_CALL(mMockSdvComms, ListUnitsByName(_)).WillOnce(Return(units));
    EXPECT_CALL(mMockSdvComms, CreateSubscriber(_, _))
            .WillOnce([&](const sdv_comms::id::UnitIdentifier&,
                          sdv_comms::dt::Subscriber::CreateOptions) {
                return ::sdv::SdvResult<std::unique_ptr<sdv_comms::dt::Subscriber>>(
                        std::move(mockSubscriber));
            });

    ASDVGateway_SubscribeToPublicationByNameParams_t subscribeParams = {
            .sdvVmName = "my-vm",
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "my-publisher",
    };

    ASDVGateway_PublicationMetadata_t outMetadata;
    ASSERT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, &subscribeParams, nullptr,
                                                              nullptr, nullptr, &outMetadata,
                                                              &status),
              ASDVGateway_StatusCode_OK);

    // Available messages: 5
    // Buffer capacity: fits 2 messages (2 * kMessageSizeBytes)
    // We expect a reads of size (5 - 2) * kMessageSizeBytes = 3 * kMessageSizeBytes to skip oldest
    // and then a read of size 2 * kMessageSizeBytes to read latest.
    EXPECT_CALL(*mockSubscriberPtr, AvailableToRead()).WillOnce(Return(5u));
    {
        ::testing::InSequence seq;
        // Read 2 and then 1 message to skip 3 total.
        EXPECT_CALL(*mockSubscriberPtr, ReadMessages(_, Eq(2 * kMessageSizeBytes)))
                .WillOnce(Return(2u));
        EXPECT_CALL(*mockSubscriberPtr, ReadMessages(_, Eq(kMessageSizeBytes)))
                .WillOnce(Return(1u));
        // Then a final read for the actually-wanted data.
        EXPECT_CALL(*mockSubscriberPtr, ReadMessages(_, Eq(2 * kMessageSizeBytes)))
                .WillOnce(Return(2u));
    }

    std::vector<uint8_t> buffer(2 * kMessageSizeBytes);
    uint32_t outActualMessageCount = 0;
    EXPECT_EQ(ASDVGateway_Client_readLatestAvailableMessages(mClient, outMetadata.publicationId,
                                                             buffer.data(), buffer.size(),
                                                             &outActualMessageCount, &status),
              ASDVGateway_StatusCode_OK);
    EXPECT_EQ(outActualMessageCount, 2u);

    EXPECT_CALL(*mockSubscriberPtr, Die()).Times(1);
}

TEST_F(SubscriptionManagerTest, SubscribeToPublicationByNameFailsWhenParamsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_PublicationMetadata_t outMetadata;
    EXPECT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, nullptr, nullptr, nullptr,
                                                              nullptr, &outMetadata, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(SubscriptionManagerTest, SubscribeToPublicationByNameFailsWhenSdvVmNameNotNullTerminated) {
    StatusWithErrorMsg status;
    ASDVGateway_PublicationMetadata_t outMetadata;

    ASDVGateway_SubscribeToPublicationByNameParams_t params = {
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "my-publisher",
    };
    std::memset(params.sdvVmName, 'a', sizeof(params.sdvVmName));

    EXPECT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, nullptr, nullptr,
                                                              nullptr, &outMetadata, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(SubscriptionManagerTest, SubscribeToPublicationByNameFailsWhenPackageNameNotNullTerminated) {
    StatusWithErrorMsg status;
    ASDVGateway_PublicationMetadata_t outMetadata;

    ASDVGateway_SubscribeToPublicationByNameParams_t params = {
            .sdvVmName = "my-vm",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "my-publisher",
    };
    std::memset(params.packageName, 'a', sizeof(params.packageName));

    EXPECT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, nullptr, nullptr,
                                                              nullptr, &outMetadata, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(SubscriptionManagerTest,
       SubscribeToPublicationByNameFailsWhenServiceBundleNameNotNullTerminated) {
    StatusWithErrorMsg status;
    ASDVGateway_PublicationMetadata_t outMetadata;

    ASDVGateway_SubscribeToPublicationByNameParams_t params = {
            .sdvVmName = "my-vm",
            .packageName = "test.package.name",
            .serviceUnitName = "my-publisher",
    };
    std::memset(params.serviceBundleName, 'a', sizeof(params.serviceBundleName));

    EXPECT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, nullptr, nullptr,
                                                              nullptr, &outMetadata, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(SubscriptionManagerTest,
       SubscribeToPublicationByNameFailsWhenServiceUnitNameNotNullTerminated) {
    StatusWithErrorMsg status;
    ASDVGateway_PublicationMetadata_t outMetadata;

    ASDVGateway_SubscribeToPublicationByNameParams_t params = {
            .sdvVmName = "my-vm",
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
    };
    std::memset(params.serviceUnitName, 'a', sizeof(params.serviceUnitName));

    EXPECT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, nullptr, nullptr,
                                                              nullptr, &outMetadata, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(SubscriptionManagerTest, SubscribeToPublicationByNameFailsWhenOutMetadataNull) {
    StatusWithErrorMsg status;
    ASDVGateway_SubscribeToPublicationByNameParams_t params = {
            .sdvVmName = "my-vm",
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "my-publisher",
    };
    EXPECT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, nullptr, nullptr,
                                                              nullptr, nullptr, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(SubscriptionManagerTest, SubscribeToPublicationByNameFailsWhenDiscoveryFails) {
    StatusWithErrorMsg status;
    ASDVGateway_PublicationMetadata_t outMetadata;

    // Mock SdvComms returns error on ListUnitsByName
    EXPECT_CALL(mMockSdvComms, ListUnitsByName(_))
            .WillOnce(Return(android::base::unexpected<::sdv::SdvStatus>(
                    ::sdv::SdvStatus(::sdv::SdvStatusCode::kInternal, "Discovery mock error"))));

    ASDVGateway_SubscribeToPublicationByNameParams_t params = {
            .sdvVmName = "my-vm",
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "my-publisher",
    };

    EXPECT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, nullptr, nullptr,
                                                              nullptr, &outMetadata, &status),
              ASDVGateway_StatusCode_INTERNAL);
}

TEST_F(SubscriptionManagerTest, SubscribeToPublicationByNameFailsWhenUnitNotFound) {
    StatusWithErrorMsg status;
    ASDVGateway_PublicationMetadata_t outMetadata;

    // ListUnitsByName returns empty list
    std::vector<sdv_comms::sd::ServiceUnitDefinition> emptyUnits;
    EXPECT_CALL(mMockSdvComms, ListUnitsByName(_)).WillOnce(Return(emptyUnits));

    ASDVGateway_SubscribeToPublicationByNameParams_t params = {
            .sdvVmName = "my-vm",
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "my-publisher",
    };

    EXPECT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, nullptr, nullptr,
                                                              nullptr, &outMetadata, &status),
              ASDVGateway_StatusCode_NOT_FOUND);
}

TEST_F(SubscriptionManagerTest, SubscribeToPublicationByNameFailsWhenMultipleUnitsFound) {
    StatusWithErrorMsg status;
    ASDVGateway_PublicationMetadata_t outMetadata;

    // ListUnitsByName returns two units
    auto serviceFqin = sdv_comms::id::ServiceFqin::Create("my-vm", "test.package.name",
                                                          "TestBundle", "default")
                               .value();
    auto serviceId = sdv_comms::id::ServiceIdentity::Create(42, serviceFqin, {}).value();
    auto unitId1 = sdv_comms::id::UnitIdentifier::Create(serviceId, "my-publisher").value();
    auto unitId2 = sdv_comms::id::UnitIdentifier::Create(serviceId, "my-publisher-2").value();

    std::vector<sdv_comms::sd::ServiceUnitDefinition> units = {
            {
                    .unit_identifier = unitId1,
                    .unit_type = sdv_comms::sd::UnitType::Create("test.package.name", "TestBundle",
                                                                 "MyType")
                                         .value(),
                    .location = sdv_comms::sd::ServiceUnitDefinition::RelativeLocation::
                            LocalSdvInstance,
            },
            {
                    .unit_identifier = unitId2,
                    .unit_type = sdv_comms::sd::UnitType::Create("test.package.name", "TestBundle",
                                                                 "MyType")
                                         .value(),
                    .location = sdv_comms::sd::ServiceUnitDefinition::RelativeLocation::
                            LocalSdvInstance,
            },
    };

    EXPECT_CALL(mMockSdvComms, ListUnitsByName(_)).WillOnce(Return(units));

    ASDVGateway_SubscribeToPublicationByNameParams_t params = {
            .sdvVmName = "my-vm",
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "my-publisher",
    };

    EXPECT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, nullptr, nullptr,
                                                              nullptr, &outMetadata, &status),
              ASDVGateway_StatusCode_INTERNAL);
}

TEST_F(SubscriptionManagerTest, SubscribeToPublicationByNameFailsWhenMessageSizeIsZero) {
    StatusWithErrorMsg status;
    ASDVGateway_PublicationMetadata_t outMetadata;

    auto mockSubscriber = std::make_unique<sdv_comms::dt::MockSubscriber>();
    auto* mockSubscriberPtr = mockSubscriber.get();

    auto pubMetadataResult = sdv_comms::sd::PublisherUnitMetadata::Create();
    ASSERT_TRUE(pubMetadataResult.IsValid());
    ASSERT_TRUE(pubMetadataResult.SetMessageSize(0).isOk());
    ASSERT_TRUE(pubMetadataResult.SetMessageCount(kMessageCount).isOk());

    EXPECT_CALL(*mockSubscriberPtr, GetMetadata()).WillRepeatedly(Return(pubMetadataResult));

    // Stub discovery call
    auto serviceFqin = sdv_comms::id::ServiceFqin::Create("my-vm", "test.package.name",
                                                          "TestBundle", "default")
                               .value();
    auto serviceId = sdv_comms::id::ServiceIdentity::Create(42, serviceFqin, {}).value();
    auto unitId = sdv_comms::id::UnitIdentifier::Create(serviceId, "my-publisher").value();

    std::vector<sdv_comms::sd::ServiceUnitDefinition> units = {
            {
                    .unit_identifier = unitId,
                    .unit_type = sdv_comms::sd::UnitType::Create("test.package.name", "TestBundle",
                                                                 "MyType")
                                         .value(),
                    .location = sdv_comms::sd::ServiceUnitDefinition::RelativeLocation::
                            LocalSdvInstance,
            },
    };

    EXPECT_CALL(mMockSdvComms, ListUnitsByName(_)).WillOnce(Return(units));
    EXPECT_CALL(mMockSdvComms, CreateSubscriber(_, _))
            .WillOnce([&](const sdv_comms::id::UnitIdentifier&,
                          sdv_comms::dt::Subscriber::CreateOptions) {
                return ::sdv::SdvResult<std::unique_ptr<sdv_comms::dt::Subscriber>>(
                        std::move(mockSubscriber));
            });

    ASDVGateway_SubscribeToPublicationByNameParams_t params = {
            .sdvVmName = "my-vm",
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "my-publisher",
    };

    EXPECT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, nullptr, nullptr,
                                                              nullptr, &outMetadata, &status),
              ASDVGateway_StatusCode_INTERNAL);

    EXPECT_CALL(*mockSubscriberPtr, Die()).Times(1);
}

TEST_F(SubscriptionManagerTest, SubscribeToPublicationByNameFailsWhenCreateSubscriberFails) {
    StatusWithErrorMsg status;
    ASDVGateway_PublicationMetadata_t outMetadata;

    // Stub discovery call
    auto serviceFqin = sdv_comms::id::ServiceFqin::Create("my-vm", "test.package.name",
                                                          "TestBundle", "default")
                               .value();
    auto serviceId = sdv_comms::id::ServiceIdentity::Create(42, serviceFqin, {}).value();
    auto unitId = sdv_comms::id::UnitIdentifier::Create(serviceId, "my-publisher").value();

    std::vector<sdv_comms::sd::ServiceUnitDefinition> units = {
            {
                    .unit_identifier = unitId,
                    .unit_type = sdv_comms::sd::UnitType::Create("test.package.name", "TestBundle",
                                                                 "MyType")
                                         .value(),
                    .location = sdv_comms::sd::ServiceUnitDefinition::RelativeLocation::
                            LocalSdvInstance,
            },
    };

    EXPECT_CALL(mMockSdvComms, ListUnitsByName(_)).WillOnce(Return(units));

    // Mock SdvComms returns error on CreateSubscriber
    EXPECT_CALL(mMockSdvComms, CreateSubscriber(Eq(unitId), _))
            .WillOnce(Return(android::base::unexpected<::sdv::SdvStatus>(
                    ::sdv::SdvStatus(::sdv::SdvStatusCode::kInternal,
                                     "CreateSubscriber mock error"))));

    ASDVGateway_SubscribeToPublicationByNameParams_t params = {
            .sdvVmName = "my-vm",
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "my-publisher",
    };

    EXPECT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, &params, nullptr, nullptr,
                                                              nullptr, &outMetadata, &status),
              ASDVGateway_StatusCode_INTERNAL);
}

TEST_F(SubscriptionManagerTest, UnsubscribeFromPublicationFailsWhenNotFound) {
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_unsubscribeFromPublication(mClient, 999, &status),
              ASDVGateway_StatusCode_NOT_FOUND);
}

TEST_F(SubscriptionManagerTest, AvailableToReadFailsWhenOutAvailableNull) {
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_availableToRead(mClient, 1, nullptr, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(SubscriptionManagerTest, AvailableToReadFailsWhenNotFound) {
    StatusWithErrorMsg status;
    uint32_t outAvailable = 0;
    EXPECT_EQ(ASDVGateway_Client_availableToRead(mClient, 999, &outAvailable, &status),
              ASDVGateway_StatusCode_NOT_FOUND);
}

TEST_F(SubscriptionManagerTest, AvailableToReadFailsWhenSdkFails) {
    StatusWithErrorMsg status;
    auto [mockSubscriberPtr, publicationId] = subscribeTestHelper();

    // Mock AvailableToRead returns error
    EXPECT_CALL(*mockSubscriberPtr, AvailableToRead())
            .WillOnce(Return(android::base::unexpected<::sdv::SdvStatus>(
                    ::sdv::SdvStatus(::sdv::SdvStatusCode::kInternal, "SDK mock error"))));

    uint32_t outAvailable = 0;
    EXPECT_EQ(ASDVGateway_Client_availableToRead(mClient, publicationId, &outAvailable, &status),
              ASDVGateway_StatusCode_INTERNAL);

    EXPECT_CALL(*mockSubscriberPtr, Die()).Times(1);
}

TEST_F(SubscriptionManagerTest, ReadAvailableMessagesFailsWhenOutCountNull) {
    StatusWithErrorMsg status;
    std::vector<uint8_t> buffer(kMessageSizeBytes);
    EXPECT_EQ(ASDVGateway_Client_readAvailableMessages(mClient, 1, buffer.data(), buffer.size(),
                                                       nullptr, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(SubscriptionManagerTest, ReadAvailableMessagesFailsWhenDestBufferNull) {
    StatusWithErrorMsg status;
    uint32_t outCount = 0;
    EXPECT_EQ(ASDVGateway_Client_readAvailableMessages(mClient, 1, nullptr, kMessageSizeBytes,
                                                       &outCount, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(SubscriptionManagerTest, ReadAvailableMessagesFailsWhenNotFound) {
    StatusWithErrorMsg status;
    std::vector<uint8_t> buffer(kMessageSizeBytes);
    uint32_t outCount = 0;
    EXPECT_EQ(ASDVGateway_Client_readAvailableMessages(mClient, 999, buffer.data(), buffer.size(),
                                                       &outCount, &status),
              ASDVGateway_StatusCode_NOT_FOUND);
}

TEST_F(SubscriptionManagerTest, ReadAvailableMessagesFailsWhenBufferTooSmall) {
    StatusWithErrorMsg status;
    auto [mockSubscriberPtr, publicationId] = subscribeTestHelper();

    // Buffer is smaller than kMessageSizeBytes (e.g. kMessageSizeBytes - 1)
    std::vector<uint8_t> buffer(kMessageSizeBytes - 1);
    uint32_t outCount = 0;
    EXPECT_EQ(ASDVGateway_Client_readAvailableMessages(mClient, publicationId, buffer.data(),
                                                       buffer.size(), &outCount, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);

    EXPECT_CALL(*mockSubscriberPtr, Die()).Times(1);
}

TEST_F(SubscriptionManagerTest, ReadAvailableMessagesFailsWhenNoMessagesAvailable) {
    StatusWithErrorMsg status;
    auto [mockSubscriberPtr, publicationId] = subscribeTestHelper();

    // Available messages: 0
    EXPECT_CALL(*mockSubscriberPtr, AvailableToRead()).WillOnce(Return(0u));

    std::vector<uint8_t> buffer(kMessageSizeBytes);
    uint32_t outCount = 0;
    EXPECT_EQ(ASDVGateway_Client_readAvailableMessages(mClient, publicationId, buffer.data(),
                                                       buffer.size(), &outCount, &status),
              ASDVGateway_StatusCode_UNAVAILABLE);

    EXPECT_CALL(*mockSubscriberPtr, Die()).Times(1);
}

TEST_F(SubscriptionManagerTest, ReadAvailableMessagesFailsWhenSdkReadFails) {
    StatusWithErrorMsg status;
    auto [mockSubscriberPtr, publicationId] = subscribeTestHelper();

    // Available messages: 1
    // SDK ReadMessages fails
    EXPECT_CALL(*mockSubscriberPtr, AvailableToRead()).WillOnce(Return(1u));
    EXPECT_CALL(*mockSubscriberPtr, ReadMessages(_, Eq(kMessageSizeBytes)))
            .WillOnce(Return(android::base::unexpected<::sdv::SdvStatus>(
                    ::sdv::SdvStatus(::sdv::SdvStatusCode::kInternal, "SDK read mock error"))));

    std::vector<uint8_t> buffer(kMessageSizeBytes);
    uint32_t outCount = 0;
    EXPECT_EQ(ASDVGateway_Client_readAvailableMessages(mClient, publicationId, buffer.data(),
                                                       buffer.size(), &outCount, &status),
              ASDVGateway_StatusCode_INTERNAL);

    EXPECT_CALL(*mockSubscriberPtr, Die()).Times(1);
}

TEST_F(SubscriptionManagerTest, SetNotificationCallbackFromWithinCallbackSucceeds) {
    StatusWithErrorMsg status;
    auto* mockSubscriberPtr = createAndStubMockSubscriber();

    sdv_comms::dt::Subscriber::NotificationCallback capturedCallback;
    EXPECT_CALL(*mockSubscriberPtr, SetNotificationHandler(_, Eq(0u)))
            .WillOnce(DoAll(SaveArg<0>(&capturedCallback),
                            Return(::sdv::SdvStatus(::sdv::SdvStatusCode::kOk))));
    EXPECT_CALL(*mockSubscriberPtr, ClearNotificationHandler())
            .WillOnce(Return(::sdv::SdvStatus(::sdv::SdvStatusCode::kOk)));

    ASDVGateway_SubscribeToPublicationByNameParams_t subscribeParams = {
            .sdvVmName = "my-vm",
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "my-publisher",
    };

    struct CallbackData {
        ASDVGateway_Client* client = nullptr;
        int32_t publicationId = 0;
        std::mutex mutex;
        std::condition_variable cv;
        bool triggered = false;
        ASDVGateway_StatusCode_t setCallbackResult = ASDVGateway_StatusCode_INTERNAL;
    } callbackData;
    callbackData.client = mClient;

    auto notificationCallback = [](const ASDVGateway_SubscriptionNotificationData_t*,
                                   void* userData) {
        auto* data = static_cast<CallbackData*>(userData);
        StatusWithErrorMsg innerStatus;
        // Modify callback from within the callback invocation itself
        data->setCallbackResult =
                ASDVGateway_Client_setNotificationCallbackForPublicationId(data->client,
                                                                           data->publicationId,
                                                                           nullptr, nullptr,
                                                                           &innerStatus);

        std::lock_guard<std::mutex> lock(data->mutex);
        data->triggered = true;
        data->cv.notify_one();
    };

    ASDVGateway_PublicationMetadata_t outMetadata;
    EXPECT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, &subscribeParams, nullptr,
                                                              notificationCallback, &callbackData,
                                                              &outMetadata, &status),
              ASDVGateway_StatusCode_OK)
            << "Error message: " << status.errorMessage;

    callbackData.publicationId = outMetadata.publicationId;

    ASSERT_TRUE(capturedCallback);
    capturedCallback(sdv_comms::dt::Subscriber::NotificationType::DataAvailable);

    {
        std::unique_lock<std::mutex> lock(callbackData.mutex);
        callbackData.cv.wait(lock, [&]() { return callbackData.triggered; });
    }

    EXPECT_TRUE(callbackData.triggered);
    EXPECT_EQ(callbackData.setCallbackResult, ASDVGateway_StatusCode_OK);

    EXPECT_CALL(*mockSubscriberPtr, Die()).Times(1);
}

TEST_F(SubscriptionManagerTest, DestructorClearsNotificationHandlersForActiveSubscriptions) {
    StatusWithErrorMsg status;

    auto mockSubscriber = std::make_unique<sdv_comms::dt::MockSubscriber>();
    auto* mockSubscriberPtr = mockSubscriber.get();

    auto pubMetadataResult = sdv_comms::sd::PublisherUnitMetadata::Create();
    ASSERT_TRUE(pubMetadataResult.IsValid());
    ASSERT_TRUE(pubMetadataResult.SetMessageSize(kMessageSizeBytes).isOk());
    ASSERT_TRUE(pubMetadataResult.SetMessageCount(kMessageCount).isOk());

    EXPECT_CALL(*mockSubscriberPtr, GetMetadata()).WillRepeatedly(Return(pubMetadataResult));

    auto serviceFqin = sdv_comms::id::ServiceFqin::Create("my-vm", "test.package.name",
                                                          "TestBundle", "default")
                               .value();
    auto serviceId = sdv_comms::id::ServiceIdentity::Create(42, serviceFqin, {}).value();
    auto unitId = sdv_comms::id::UnitIdentifier::Create(serviceId, "my-publisher").value();

    std::vector<sdv_comms::sd::ServiceUnitDefinition> units = {
            {
                    .unit_identifier = unitId,
                    .unit_type = sdv_comms::sd::UnitType::Create("test.package.name", "TestBundle",
                                                                 "MyType")
                                         .value(),
                    .location = sdv_comms::sd::ServiceUnitDefinition::RelativeLocation::
                            LocalSdvInstance,
            },
    };

    EXPECT_CALL(mMockSdvComms, ListUnitsByName(_)).WillOnce(Return(units));
    EXPECT_CALL(*mockSubscriberPtr, SetNotificationHandler(_, _))
            .WillOnce(Return(::sdv::SdvStatus(::sdv::SdvStatusCode::kOk)));

    // Verify ClearNotificationHandler is called when SubscriptionManager is destroyed
    EXPECT_CALL(*mockSubscriberPtr, ClearNotificationHandler())
            .WillOnce(Return(::sdv::SdvStatus(::sdv::SdvStatusCode::kOk)));

    EXPECT_CALL(mMockSdvComms, CreateSubscriber(Eq(unitId), _))
            .WillOnce([&](const sdv_comms::id::UnitIdentifier&,
                          sdv_comms::dt::Subscriber::CreateOptions) {
                return ::sdv::SdvResult<std::unique_ptr<sdv_comms::dt::Subscriber>>(
                        std::move(mockSubscriber));
            });

    ASDVGateway_SubscribeToPublicationByNameParams_t subscribeParams = {
            .sdvVmName = "my-vm",
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "my-publisher",
    };

    auto notificationCallback = [](const ASDVGateway_SubscriptionNotificationData_t*, void*) {};

    ASDVGateway_PublicationMetadata_t outMetadata;
    ASSERT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, &subscribeParams, nullptr,
                                                              notificationCallback, nullptr,
                                                              &outMetadata, &status),
              ASDVGateway_StatusCode_OK);

    // Deleting the client invokes ~SubscriptionManager(), which must clear active notification
    // handlers
    EXPECT_EQ(ASDVGateway_Client_delete(mClient, &status), ASDVGateway_StatusCode_OK);
    mClient = nullptr;

    EXPECT_CALL(*mockSubscriberPtr, Die()).Times(1);
}

TEST_F(SubscriptionManagerTest, SetNotificationCallbackToNullClearsHandlerOnSubscriber) {
    StatusWithErrorMsg status;

    auto mockSubscriber = std::make_unique<sdv_comms::dt::MockSubscriber>();
    auto* mockSubscriberPtr = mockSubscriber.get();

    auto pubMetadataResult = sdv_comms::sd::PublisherUnitMetadata::Create();
    ASSERT_TRUE(pubMetadataResult.IsValid());
    ASSERT_TRUE(pubMetadataResult.SetMessageSize(kMessageSizeBytes).isOk());
    ASSERT_TRUE(pubMetadataResult.SetMessageCount(kMessageCount).isOk());

    EXPECT_CALL(*mockSubscriberPtr, GetMetadata()).WillRepeatedly(Return(pubMetadataResult));

    auto serviceFqin = sdv_comms::id::ServiceFqin::Create("my-vm", "test.package.name",
                                                          "TestBundle", "default")
                               .value();
    auto serviceId = sdv_comms::id::ServiceIdentity::Create(42, serviceFqin, {}).value();
    auto unitId = sdv_comms::id::UnitIdentifier::Create(serviceId, "my-publisher").value();

    std::vector<sdv_comms::sd::ServiceUnitDefinition> units = {
            {
                    .unit_identifier = unitId,
                    .unit_type = sdv_comms::sd::UnitType::Create("test.package.name", "TestBundle",
                                                                 "MyType")
                                         .value(),
                    .location = sdv_comms::sd::ServiceUnitDefinition::RelativeLocation::
                            LocalSdvInstance,
            },
    };

    EXPECT_CALL(mMockSdvComms, ListUnitsByName(_)).WillOnce(Return(units));
    EXPECT_CALL(*mockSubscriberPtr, SetNotificationHandler(_, _))
            .WillOnce(Return(::sdv::SdvStatus(::sdv::SdvStatusCode::kOk)));

    EXPECT_CALL(mMockSdvComms, CreateSubscriber(Eq(unitId), _))
            .WillOnce([&](const sdv_comms::id::UnitIdentifier&,
                          sdv_comms::dt::Subscriber::CreateOptions) {
                return ::sdv::SdvResult<std::unique_ptr<sdv_comms::dt::Subscriber>>(
                        std::move(mockSubscriber));
            });

    ASDVGateway_SubscribeToPublicationByNameParams_t subscribeParams = {
            .sdvVmName = "my-vm",
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "my-publisher",
    };

    auto notificationCallback = [](const ASDVGateway_SubscriptionNotificationData_t*, void*) {};

    ASDVGateway_PublicationMetadata_t outMetadata;
    ASSERT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, &subscribeParams, nullptr,
                                                              notificationCallback, nullptr,
                                                              &outMetadata, &status),
              ASDVGateway_StatusCode_OK);

    // Verify calling setNotificationCallbackForPublicationId with null calls
    // ClearNotificationHandler
    EXPECT_CALL(*mockSubscriberPtr, ClearNotificationHandler())
            .WillOnce(Return(::sdv::SdvStatus(::sdv::SdvStatusCode::kOk)));

    EXPECT_EQ(ASDVGateway_Client_setNotificationCallbackForPublicationId(mClient,
                                                                         outMetadata.publicationId,
                                                                         nullptr, nullptr, &status),
              ASDVGateway_StatusCode_OK);

    EXPECT_CALL(*mockSubscriberPtr, Die()).Times(1);
}

TEST_F(SubscriptionManagerTest, SetNotificationCallbackForPublicationIdSucceeds) {
    StatusWithErrorMsg status;

    auto mockSubscriber = std::make_unique<sdv_comms::dt::MockSubscriber>();
    auto* mockSubscriberPtr = mockSubscriber.get();

    auto pubMetadataResult = sdv_comms::sd::PublisherUnitMetadata::Create();
    ASSERT_TRUE(pubMetadataResult.IsValid());
    ASSERT_TRUE(pubMetadataResult.SetMessageSize(kMessageSizeBytes).isOk());
    ASSERT_TRUE(pubMetadataResult.SetMessageCount(kMessageCount).isOk());

    EXPECT_CALL(*mockSubscriberPtr, GetMetadata()).WillRepeatedly(Return(pubMetadataResult));

    auto serviceFqin = sdv_comms::id::ServiceFqin::Create("my-vm", "test.package.name",
                                                          "TestBundle", "default")
                               .value();
    auto serviceId = sdv_comms::id::ServiceIdentity::Create(42, serviceFqin, {}).value();
    auto unitId = sdv_comms::id::UnitIdentifier::Create(serviceId, "my-publisher").value();

    std::vector<sdv_comms::sd::ServiceUnitDefinition> units = {
            {
                    .unit_identifier = unitId,
                    .unit_type = sdv_comms::sd::UnitType::Create("test.package.name", "TestBundle",
                                                                 "MyType")
                                         .value(),
                    .location = sdv_comms::sd::ServiceUnitDefinition::RelativeLocation::
                            LocalSdvInstance,
            },
    };

    EXPECT_CALL(mMockSdvComms, ListUnitsByName(_)).WillOnce(Return(units));

    EXPECT_CALL(mMockSdvComms, CreateSubscriber(Eq(unitId), _))
            .WillOnce([&](const sdv_comms::id::UnitIdentifier&,
                          sdv_comms::dt::Subscriber::CreateOptions) {
                return ::sdv::SdvResult<std::unique_ptr<sdv_comms::dt::Subscriber>>(
                        std::move(mockSubscriber));
            });

    ASDVGateway_SubscribeToPublicationByNameParams_t subscribeParams = {
            .sdvVmName = "my-vm",
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "my-publisher",
    };

    ASDVGateway_PublicationMetadata_t outMetadata;
    // Subscribe without callback initially
    ASSERT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, &subscribeParams, nullptr,
                                                              nullptr, nullptr, &outMetadata,
                                                              &status),
              ASDVGateway_StatusCode_OK);

    // Now set notification callback using setNotificationCallbackForPublicationId
    sdv_comms::dt::Subscriber::NotificationCallback capturedCallback;
    EXPECT_CALL(*mockSubscriberPtr, SetNotificationHandler(_, Eq(0u)))
            .WillOnce(DoAll(SaveArg<0>(&capturedCallback),
                            Return(::sdv::SdvStatus(::sdv::SdvStatusCode::kOk))));

    struct CallbackData {
        std::mutex mutex;
        std::condition_variable cv;
        bool triggered = false;
        int32_t publicationId = 0;
    } callbackData;

    auto notificationCallback = [](const ASDVGateway_SubscriptionNotificationData_t* event,
                                   void* userData) {
        auto* data = static_cast<CallbackData*>(userData);
        std::lock_guard<std::mutex> lock(data->mutex);
        data->triggered = true;
        data->publicationId = event->publication.publicationId;
        data->cv.notify_one();
    };

    EXPECT_EQ(ASDVGateway_Client_setNotificationCallbackForPublicationId(mClient,
                                                                         outMetadata.publicationId,
                                                                         notificationCallback,
                                                                         &callbackData, &status),
              ASDVGateway_StatusCode_OK);

    ASSERT_TRUE(capturedCallback);
    capturedCallback(sdv_comms::dt::Subscriber::NotificationType::DataAvailable);

    {
        std::unique_lock<std::mutex> lock(callbackData.mutex);
        callbackData.cv.wait(lock, [&]() { return callbackData.triggered; });
    }

    EXPECT_TRUE(callbackData.triggered);
    EXPECT_EQ(callbackData.publicationId, outMetadata.publicationId);

    EXPECT_CALL(*mockSubscriberPtr, ClearNotificationHandler())
            .WillOnce(Return(::sdv::SdvStatus(::sdv::SdvStatusCode::kOk)));

    EXPECT_CALL(*mockSubscriberPtr, Die()).Times(1);
}

TEST_F(SubscriptionManagerTest, ReplaceNotificationCallbackSucceeds) {
    StatusWithErrorMsg status;

    auto mockSubscriber = std::make_unique<sdv_comms::dt::MockSubscriber>();
    auto* mockSubscriberPtr = mockSubscriber.get();

    auto pubMetadataResult = sdv_comms::sd::PublisherUnitMetadata::Create();
    ASSERT_TRUE(pubMetadataResult.IsValid());
    ASSERT_TRUE(pubMetadataResult.SetMessageSize(kMessageSizeBytes).isOk());
    ASSERT_TRUE(pubMetadataResult.SetMessageCount(kMessageCount).isOk());

    EXPECT_CALL(*mockSubscriberPtr, GetMetadata()).WillRepeatedly(Return(pubMetadataResult));

    auto serviceFqin = sdv_comms::id::ServiceFqin::Create("my-vm", "test.package.name",
                                                          "TestBundle", "default")
                               .value();
    auto serviceId = sdv_comms::id::ServiceIdentity::Create(42, serviceFqin, {}).value();
    auto unitId = sdv_comms::id::UnitIdentifier::Create(serviceId, "my-publisher").value();

    std::vector<sdv_comms::sd::ServiceUnitDefinition> units = {
            {
                    .unit_identifier = unitId,
                    .unit_type = sdv_comms::sd::UnitType::Create("test.package.name", "TestBundle",
                                                                 "MyType")
                                         .value(),
                    .location = sdv_comms::sd::ServiceUnitDefinition::RelativeLocation::
                            LocalSdvInstance,
            },
    };

    EXPECT_CALL(mMockSdvComms, ListUnitsByName(_)).WillOnce(Return(units));

    EXPECT_CALL(mMockSdvComms, CreateSubscriber(Eq(unitId), _))
            .WillOnce([&](const sdv_comms::id::UnitIdentifier&,
                          sdv_comms::dt::Subscriber::CreateOptions) {
                return ::sdv::SdvResult<std::unique_ptr<sdv_comms::dt::Subscriber>>(
                        std::move(mockSubscriber));
            });

    ASDVGateway_SubscribeToPublicationByNameParams_t subscribeParams = {
            .sdvVmName = "my-vm",
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "my-publisher",
    };

    auto initialCallback = [](const ASDVGateway_SubscriptionNotificationData_t*, void*) {};

    sdv_comms::dt::Subscriber::NotificationCallback capturedCallback;
    EXPECT_CALL(*mockSubscriberPtr, SetNotificationHandler(_, _))
            .Times(1)
            .WillOnce(DoAll(SaveArg<0>(&capturedCallback),
                            Return(::sdv::SdvStatus(::sdv::SdvStatusCode::kOk))));

    ASDVGateway_PublicationMetadata_t outMetadata;
    ASSERT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, &subscribeParams, nullptr,
                                                              initialCallback, nullptr,
                                                              &outMetadata, &status),
              ASDVGateway_StatusCode_OK);

    // Replace initialCallback with replacementCallback

    struct CallbackData {
        std::mutex mutex;
        std::condition_variable cv;
        bool replacementTriggered = false;
    } callbackData;

    auto replacementCallback = [](const ASDVGateway_SubscriptionNotificationData_t*,
                                  void* userData) {
        auto* data = static_cast<CallbackData*>(userData);
        std::lock_guard<std::mutex> lock(data->mutex);
        data->replacementTriggered = true;
        data->cv.notify_one();
    };

    EXPECT_EQ(ASDVGateway_Client_setNotificationCallbackForPublicationId(mClient,
                                                                         outMetadata.publicationId,
                                                                         replacementCallback,
                                                                         &callbackData, &status),
              ASDVGateway_StatusCode_OK);

    ASSERT_TRUE(capturedCallback);
    capturedCallback(sdv_comms::dt::Subscriber::NotificationType::DataAvailable);

    {
        std::unique_lock<std::mutex> lock(callbackData.mutex);
        callbackData.cv.wait(lock, [&]() { return callbackData.replacementTriggered; });
    }

    EXPECT_TRUE(callbackData.replacementTriggered);

    EXPECT_CALL(*mockSubscriberPtr, ClearNotificationHandler())
            .WillOnce(Return(::sdv::SdvStatus(::sdv::SdvStatusCode::kOk)));

    EXPECT_CALL(*mockSubscriberPtr, Die()).Times(1);
}

TEST_F(SubscriptionManagerTest, PublicationDestroyedNotificationSucceeds) {
    StatusWithErrorMsg status;
    auto* mockSubscriberPtr = createAndStubMockSubscriber();

    sdv_comms::dt::Subscriber::NotificationCallback capturedCallback;
    EXPECT_CALL(*mockSubscriberPtr, SetNotificationHandler(_, Eq(0u)))
            .WillOnce(DoAll(SaveArg<0>(&capturedCallback),
                            Return(::sdv::SdvStatus(::sdv::SdvStatusCode::kOk))));

    ASDVGateway_SubscribeToPublicationByNameParams_t subscribeParams = {
            .sdvVmName = "my-vm",
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "my-publisher",
    };

    struct CallbackData {
        std::mutex mutex;
        std::condition_variable cv;
        bool triggered = false;
        ASDVGateway_SubscriptionNotificationType_t receivedNotificationType =
                ASDVGateway_SubscriptionNotificationType_DataAvailable;
    } callbackData;

    auto notificationCallback = [](const ASDVGateway_SubscriptionNotificationData_t* notification,
                                   void* userData) {
        auto* data = static_cast<CallbackData*>(userData);
        std::lock_guard<std::mutex> lock(data->mutex);
        data->triggered = true;
        data->receivedNotificationType = notification->notificationType;
        data->cv.notify_one();
    };

    ASDVGateway_PublicationMetadata_t outMetadata;
    EXPECT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, &subscribeParams, nullptr,
                                                              notificationCallback, &callbackData,
                                                              &outMetadata, &status),
              ASDVGateway_StatusCode_OK);

    ASSERT_TRUE(capturedCallback);
    // Simulating SDK reporting publication destruction by passing std::nullopt to callback
    capturedCallback(std::nullopt);

    {
        std::unique_lock<std::mutex> lock(callbackData.mutex);
        callbackData.cv.wait(lock, [&]() { return callbackData.triggered; });
    }

    EXPECT_TRUE(callbackData.triggered);
    EXPECT_EQ(callbackData.receivedNotificationType,
              ASDVGateway_SubscriptionNotificationType_PublicationDestroyed);

    EXPECT_CALL(*mockSubscriberPtr, ClearNotificationHandler())
            .WillOnce(Return(::sdv::SdvStatus(::sdv::SdvStatusCode::kOk)));

    EXPECT_CALL(*mockSubscriberPtr, Die()).Times(1);
}

TEST_F(SubscriptionManagerTest, NotificationDeduplicationSucceeds) {
    StatusWithErrorMsg status;
    auto* mockSubscriberPtr = createAndStubMockSubscriber();

    sdv_comms::dt::Subscriber::NotificationCallback capturedCallback;
    EXPECT_CALL(*mockSubscriberPtr, SetNotificationHandler(_, Eq(0u)))
            .WillOnce(DoAll(SaveArg<0>(&capturedCallback),
                            Return(::sdv::SdvStatus(::sdv::SdvStatusCode::kOk))));

    ASDVGateway_SubscribeToPublicationByNameParams_t subscribeParams = {
            .sdvVmName = "my-vm",
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "my-publisher",
    };

    struct CallbackData {
        std::mutex mutex;
        std::condition_variable cv;
        int callCount = 0;
        ASDVGateway_SubscriptionNotificationType_t lastNotificationType =
                ASDVGateway_SubscriptionNotificationType_PublicationDestroyed;
    } callbackData;

    auto notificationCallback = [](const ASDVGateway_SubscriptionNotificationData_t* notification,
                                   void* userData) {
        auto* data = static_cast<CallbackData*>(userData);
        std::lock_guard<std::mutex> lock(data->mutex);
        data->callCount++;
        data->lastNotificationType = notification->notificationType;
        data->cv.notify_one();
    };

    ASDVGateway_PublicationMetadata_t outMetadata;
    EXPECT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, &subscribeParams, nullptr,
                                                              notificationCallback, &callbackData,
                                                              &outMetadata, &status),
              ASDVGateway_StatusCode_OK);

    ASSERT_TRUE(capturedCallback);

    // Pause the NotificationExecutor by enqueuing a task that waits on a promise.
    std::promise<void> unblockExecutorPromise;
    std::shared_future<void> unblockExecutorFuture = unblockExecutorPromise.get_future().share();
    auto executor = mClient->getNotificationExecutor();
    executor->enqueue([unblockExecutorFuture]() { unblockExecutorFuture.wait(); });

    // Send multiple DataAvailable notifications while executor is paused.
    for (int i = 0; i < 5; ++i) {
        capturedCallback(sdv_comms::dt::Subscriber::NotificationType::DataAvailable);
    }

    // Enqueue a sentinel task after notifications to ensure all prior tasks have executed.
    std::promise<void> sentinelPromise;
    auto sentinelFuture = sentinelPromise.get_future();
    executor->enqueue([&sentinelPromise]() { sentinelPromise.set_value(); });

    // Unblock executor so it processes the enqueued notification tasks and the sentinel.
    unblockExecutorPromise.set_value();

    // Wait for the sentinel task to finish execution.
    sentinelFuture.get();

    {
        std::lock_guard<std::mutex> lock(callbackData.mutex);
        EXPECT_EQ(callbackData.callCount, 1);
        EXPECT_EQ(callbackData.lastNotificationType,
                  ASDVGateway_SubscriptionNotificationType_DataAvailable);
    }

    EXPECT_CALL(*mockSubscriberPtr, ClearNotificationHandler())
            .WillOnce(Return(::sdv::SdvStatus(::sdv::SdvStatusCode::kOk)));

    EXPECT_CALL(*mockSubscriberPtr, Die()).Times(1);
}

TEST_F(SubscriptionManagerTest, NotificationDeduplicationMultipleTypesSucceeds) {
    StatusWithErrorMsg status;
    auto* mockSubscriberPtr = createAndStubMockSubscriber();

    sdv_comms::dt::Subscriber::NotificationCallback capturedCallback;
    EXPECT_CALL(*mockSubscriberPtr, SetNotificationHandler(_, Eq(0u)))
            .WillOnce(DoAll(SaveArg<0>(&capturedCallback),
                            Return(::sdv::SdvStatus(::sdv::SdvStatusCode::kOk))));

    ASDVGateway_SubscribeToPublicationByNameParams_t subscribeParams = {
            .sdvVmName = "my-vm",
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "my-publisher",
    };

    struct CallbackData {
        std::mutex mutex;
        int callCount = 0;
        std::vector<ASDVGateway_SubscriptionNotificationType_t> receivedTypes;
    } callbackData;

    auto notificationCallback = [](const ASDVGateway_SubscriptionNotificationData_t* notification,
                                   void* userData) {
        auto* data = static_cast<CallbackData*>(userData);
        std::lock_guard<std::mutex> lock(data->mutex);
        data->callCount++;
        data->receivedTypes.push_back(notification->notificationType);
    };

    ASDVGateway_PublicationMetadata_t outMetadata;
    EXPECT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, &subscribeParams, nullptr,
                                                              notificationCallback, &callbackData,
                                                              &outMetadata, &status),
              ASDVGateway_StatusCode_OK);

    ASSERT_TRUE(capturedCallback);

    // Pause the NotificationExecutor by enqueuing a task that waits on a promise.
    std::promise<void> unblockExecutorPromise;
    std::shared_future<void> unblockExecutorFuture = unblockExecutorPromise.get_future().share();
    auto executor = mClient->getNotificationExecutor();
    executor->enqueue([unblockExecutorFuture]() { unblockExecutorFuture.wait(); });

    // Send interleaved multiple DataAvailable and PublicationDestroyed notifications
    capturedCallback(sdv_comms::dt::Subscriber::NotificationType::DataAvailable);
    capturedCallback(sdv_comms::dt::Subscriber::NotificationType::DataAvailable);
    capturedCallback(std::nullopt);  // PublicationDestroyed
    capturedCallback(std::nullopt);  // PublicationDestroyed
    capturedCallback(sdv_comms::dt::Subscriber::NotificationType::DataAvailable);

    // Enqueue a sentinel task after notifications to ensure all prior tasks finish executing.
    std::promise<void> sentinelPromise;
    auto sentinelFuture = sentinelPromise.get_future();
    executor->enqueue([&sentinelPromise]() { sentinelPromise.set_value(); });

    // Unblock executor so it processes the enqueued notification tasks and the sentinel.
    unblockExecutorPromise.set_value();

    // Wait for the sentinel task to finish execution.
    sentinelFuture.get();

    {
        std::lock_guard<std::mutex> lock(callbackData.mutex);
        EXPECT_EQ(callbackData.callCount, 2);
        ASSERT_EQ(callbackData.receivedTypes.size(), 2u);
        EXPECT_EQ(callbackData.receivedTypes[0],
                  ASDVGateway_SubscriptionNotificationType_DataAvailable);
        EXPECT_EQ(callbackData.receivedTypes[1],
                  ASDVGateway_SubscriptionNotificationType_PublicationDestroyed);
    }

    EXPECT_CALL(*mockSubscriberPtr, ClearNotificationHandler())
            .WillOnce(Return(::sdv::SdvStatus(::sdv::SdvStatusCode::kOk)));

    EXPECT_CALL(*mockSubscriberPtr, Die()).Times(1);
}

TEST_F(SubscriptionManagerTest,
       ClearCallbackDuringDataAvailableWithPendingPublicationDestroyedSucceeds) {
    StatusWithErrorMsg status;
    auto* mockSubscriberPtr = createAndStubMockSubscriber();

    sdv_comms::dt::Subscriber::NotificationCallback capturedCallback;
    EXPECT_CALL(*mockSubscriberPtr, SetNotificationHandler(_, Eq(0u)))
            .WillOnce(DoAll(SaveArg<0>(&capturedCallback),
                            Return(::sdv::SdvStatus(::sdv::SdvStatusCode::kOk))));
    EXPECT_CALL(*mockSubscriberPtr, ClearNotificationHandler())
            .WillOnce(Return(::sdv::SdvStatus(::sdv::SdvStatusCode::kOk)));

    ASDVGateway_SubscribeToPublicationByNameParams_t subscribeParams = {
            .sdvVmName = "my-vm",
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "my-publisher",
    };

    struct CallbackData {
        ASDVGateway_Client* client = nullptr;
        int32_t publicationId = 0;
        std::mutex mutex;
        int callCount = 0;
        std::vector<ASDVGateway_SubscriptionNotificationType_t> receivedTypes;
        ASDVGateway_StatusCode_t setCallbackResult = ASDVGateway_StatusCode_INTERNAL;
    } callbackData;
    callbackData.client = mClient;

    auto notificationCallback = [](const ASDVGateway_SubscriptionNotificationData_t* notification,
                                   void* userData) {
        auto* data = static_cast<CallbackData*>(userData);
        StatusWithErrorMsg innerStatus;
        if (notification->notificationType ==
            ASDVGateway_SubscriptionNotificationType_DataAvailable) {
            data->setCallbackResult =
                    ASDVGateway_Client_setNotificationCallbackForPublicationId(data->client,
                                                                               data->publicationId,
                                                                               nullptr, nullptr,
                                                                               &innerStatus);
        }

        std::lock_guard<std::mutex> lock(data->mutex);
        data->callCount++;
        data->receivedTypes.push_back(notification->notificationType);
    };

    ASDVGateway_PublicationMetadata_t outMetadata;
    EXPECT_EQ(ASDVGateway_Client_subscribeToPublicationByName(mClient, &subscribeParams, nullptr,
                                                              notificationCallback, &callbackData,
                                                              &outMetadata, &status),
              ASDVGateway_StatusCode_OK);

    callbackData.publicationId = outMetadata.publicationId;

    ASSERT_TRUE(capturedCallback);

    // Pause the NotificationExecutor by enqueuing a task that waits on a promise.
    std::promise<void> unblockExecutorPromise;
    std::shared_future<void> unblockExecutorFuture = unblockExecutorPromise.get_future().share();
    auto executor = mClient->getNotificationExecutor();
    executor->enqueue([unblockExecutorFuture]() { unblockExecutorFuture.wait(); });

    // Send both DataAvailable and PublicationDestroyed notifications while executor is paused.
    capturedCallback(sdv_comms::dt::Subscriber::NotificationType::DataAvailable);
    capturedCallback(std::nullopt);  // PublicationDestroyed

    // Enqueue a sentinel task after notifications to ensure all prior tasks finish executing.
    std::promise<void> sentinelPromise;
    auto sentinelFuture = sentinelPromise.get_future();
    executor->enqueue([&sentinelPromise]() { sentinelPromise.set_value(); });

    // Unblock executor so it processes the enqueued notification tasks and the sentinel.
    unblockExecutorPromise.set_value();

    // Wait for the sentinel task to finish execution.
    sentinelFuture.get();

    {
        std::lock_guard<std::mutex> lock(callbackData.mutex);
        EXPECT_EQ(callbackData.setCallbackResult, ASDVGateway_StatusCode_OK);
        EXPECT_EQ(callbackData.callCount, 1);
        ASSERT_EQ(callbackData.receivedTypes.size(), 1u);
        EXPECT_EQ(callbackData.receivedTypes[0],
                  ASDVGateway_SubscriptionNotificationType_DataAvailable);
    }

    EXPECT_CALL(*mockSubscriberPtr, Die()).Times(1);
}

}  // namespace test
}  // namespace android::sdv::gateway::client
