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

#include "PublicationManager.h"
#include "SdvGatewayClientSdkImpl.h"
#include "StatusWithErrorMsg.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <sdv/mock_sdv_comms.hpp>
#include <sdv/sdv_comms.hpp>

namespace android::sdv::gateway::client {
namespace test {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

class PublicationManagerTest : public ::testing::Test {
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

    NiceMock<sdv_comms::MockSdvComms> mMockSdvComms;
    ASDVGateway_Client* mClient{nullptr};

    static constexpr int32_t kMessageSizeBytes = 64;
    static constexpr int32_t kMessageCount = 16;
};

TEST_F(PublicationManagerTest, CreatePublicationV2Succeeds) {
    StatusWithErrorMsg status;

    auto mockPublisher = std::make_unique<sdv_comms::dt::MockPublisher>();
    auto* mockPublisherPtr = mockPublisher.get();

    auto pubMetadataResult = sdv_comms::sd::PublisherUnitMetadata::Create();
    ASSERT_TRUE(pubMetadataResult.IsValid());
    ASSERT_TRUE(pubMetadataResult.SetMessageSize(kMessageSizeBytes).isOk());
    ASSERT_TRUE(pubMetadataResult.SetMessageCount(kMessageCount).isOk());

    EXPECT_CALL(*mockPublisherPtr, GetMetadata()).WillRepeatedly(Return(pubMetadataResult));

    EXPECT_CALL(mMockSdvComms, CreatePublisher(_))
            .WillOnce([&](sdv_comms::sd::UnitRegistrationArgs args) {
                EXPECT_EQ(args.GetServiceUnitName(), "my-publisher");
                return ::sdv::SdvResult<std::unique_ptr<sdv_comms::dt::Publisher>>(
                        std::move(mockPublisher));
            });

    ASDVGateway_CreatePublicationParamsV2_t params = {
            .serviceUnitName = "my-publisher",
            .unitType =
                    {
                            .sdvPackageName = "test.package.name",
                            .serviceBundleName = "TestBundle",
                            .unitTypeName = "MyType",
                    },
            .publisherUnitMetadata =
                    {
                            .version = 1,
                            .messageSizeBytes = kMessageSizeBytes,
                            .messageCount = kMessageCount,
                            .topicName = "my-topic",
                    },
            .applicationMetadata =
                    {
                            .valueHolderSizeBytes = 0,
                            .valueHolder = nullptr,
                    },
    };

    ASDVGateway_PublicationMetadata_t outMetadata;
    EXPECT_EQ(ASDVGateway_Client_createPublicationV2(mClient, &params, &outMetadata, &status),
              ASDVGateway_StatusCode_OK)
            << "Error message: " << status.errorMessage;

    EXPECT_EQ(outMetadata.messageSizeBytes, kMessageSizeBytes);
    EXPECT_EQ(outMetadata.messageCount, kMessageCount);
    EXPECT_GT(outMetadata.publicationId, 0);

    EXPECT_CALL(*mockPublisherPtr, Die()).Times(1);
}

TEST_F(PublicationManagerTest, DestroyPublicationSucceeds) {
    StatusWithErrorMsg status;

    auto mockPublisher = std::make_unique<sdv_comms::dt::MockPublisher>();
    auto* mockPublisherPtr = mockPublisher.get();

    auto pubMetadataResult = sdv_comms::sd::PublisherUnitMetadata::Create();
    ASSERT_TRUE(pubMetadataResult.IsValid());
    ASSERT_TRUE(pubMetadataResult.SetMessageSize(kMessageSizeBytes).isOk());
    ASSERT_TRUE(pubMetadataResult.SetMessageCount(kMessageCount).isOk());

    EXPECT_CALL(*mockPublisherPtr, GetMetadata()).WillRepeatedly(Return(pubMetadataResult));

    EXPECT_CALL(mMockSdvComms, CreatePublisher(_))
            .WillOnce([&](sdv_comms::sd::UnitRegistrationArgs) {
                return ::sdv::SdvResult<std::unique_ptr<sdv_comms::dt::Publisher>>(
                        std::move(mockPublisher));
            });

    ASDVGateway_CreatePublicationParamsV2_t params = {
            .serviceUnitName = "my-publisher",
            .unitType =
                    {
                            .sdvPackageName = "test.package.name",
                            .serviceBundleName = "TestBundle",
                            .unitTypeName = "MyType",
                    },
            .publisherUnitMetadata =
                    {
                            .version = 1,
                            .messageSizeBytes = kMessageSizeBytes,
                            .messageCount = kMessageCount,
                            .topicName = "my-topic",
                    },
    };

    ASDVGateway_PublicationMetadata_t outMetadata;
    ASSERT_EQ(ASDVGateway_Client_createPublicationV2(mClient, &params, &outMetadata, &status),
              ASDVGateway_StatusCode_OK);

    EXPECT_CALL(*mockPublisherPtr, Die()).Times(1);

    EXPECT_EQ(ASDVGateway_Client_destroyPublication(mClient, outMetadata.publicationId, &status),
              ASDVGateway_StatusCode_OK)
            << "Error message: " << status.errorMessage;
}

TEST_F(PublicationManagerTest, PublishMessagesSucceeds) {
    StatusWithErrorMsg status;

    auto mockPublisher = std::make_unique<sdv_comms::dt::MockPublisher>();
    auto* mockPublisherPtr = mockPublisher.get();

    auto pubMetadataResult = sdv_comms::sd::PublisherUnitMetadata::Create();
    ASSERT_TRUE(pubMetadataResult.IsValid());
    ASSERT_TRUE(pubMetadataResult.SetMessageSize(kMessageSizeBytes).isOk());
    ASSERT_TRUE(pubMetadataResult.SetMessageCount(kMessageCount).isOk());

    EXPECT_CALL(*mockPublisherPtr, GetMetadata()).WillRepeatedly(Return(pubMetadataResult));

    EXPECT_CALL(mMockSdvComms, CreatePublisher(_))
            .WillOnce([&](sdv_comms::sd::UnitRegistrationArgs) {
                return ::sdv::SdvResult<std::unique_ptr<sdv_comms::dt::Publisher>>(
                        std::move(mockPublisher));
            });

    ASDVGateway_CreatePublicationParamsV2_t params = {
            .serviceUnitName = "my-publisher",
            .unitType =
                    {
                            .sdvPackageName = "test.package.name",
                            .serviceBundleName = "TestBundle",
                            .unitTypeName = "MyType",
                    },
            .publisherUnitMetadata =
                    {
                            .version = 1,
                            .messageSizeBytes = kMessageSizeBytes,
                            .messageCount = kMessageCount,
                            .topicName = "my-topic",
                    },
    };

    ASDVGateway_PublicationMetadata_t outMetadata;
    ASSERT_EQ(ASDVGateway_Client_createPublicationV2(mClient, &params, &outMetadata, &status),
              ASDVGateway_StatusCode_OK);

    std::vector<uint8_t> buffer(kMessageSizeBytes, 0xAA);
    EXPECT_CALL(*mockPublisherPtr, WriteMessages(_, kMessageSizeBytes))
            .WillOnce([&](const void* data, uint32_t size) {
                EXPECT_EQ(size, kMessageSizeBytes);
                EXPECT_EQ(memcmp(data, buffer.data(), size), 0);
                return ::sdv::SdvResult<uint32_t>(size);
            });

    EXPECT_EQ(ASDVGateway_Client_publishMessages(mClient, buffer.data(), buffer.size(),
                                                 outMetadata.publicationId, &status),
              ASDVGateway_StatusCode_OK)
            << "Error message: " << status.errorMessage;

    EXPECT_CALL(*mockPublisherPtr, Die()).Times(1);
}

TEST_F(PublicationManagerTest, CreatePublicationNullArgs) {
    StatusWithErrorMsg status;
    ASDVGateway_PublicationMetadata_t outMetadata;
    ASDVGateway_CreatePublicationParamsV2_t params = {};

    EXPECT_EQ(ASDVGateway_Client_createPublicationV2(mClient, nullptr, &outMetadata, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(ASDVGateway_Client_createPublicationV2(mClient, &params, nullptr, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(PublicationManagerTest, CreatePublicationUninitializedComms) {
    StatusWithErrorMsg status;
    ASDVGateway_PublicationMetadata_t outMetadata;
    ASDVGateway_CreatePublicationParamsV2_t params = {};

    // Delete the default client created in SetUp
    ASSERT_EQ(ASDVGateway_Client_delete(mClient, &status), ASDVGateway_StatusCode_OK);
    mClient = nullptr;

    ASDVGateway_Client* uninitializedClient = nullptr;
    ASSERT_EQ(ASDVGateway_Client_new(&uninitializedClient, &status), ASDVGateway_StatusCode_OK);
    ASSERT_NE(uninitializedClient, nullptr);

    EXPECT_EQ(ASDVGateway_Client_createPublicationV2(uninitializedClient, &params, &outMetadata,
                                                     &status),
              ASDVGateway_StatusCode_FAILED_PRECONDITION);

    EXPECT_EQ(ASDVGateway_Client_delete(uninitializedClient, &status), ASDVGateway_StatusCode_OK);
}

TEST_F(PublicationManagerTest, CreatePublicationInvalidRegArgs) {
    StatusWithErrorMsg status;
    ASDVGateway_PublicationMetadata_t outMetadata;

    // Package name is empty, which is invalid in SDK validations
    ASDVGateway_CreatePublicationParamsV2_t params = {
            .serviceUnitName = "my-publisher",
            .unitType =
                    {
                            .sdvPackageName = "",
                            .serviceBundleName = "TestBundle",
                            .unitTypeName = "MyType",
                    },
    };

    EXPECT_EQ(ASDVGateway_Client_createPublicationV2(mClient, &params, &outMetadata, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(PublicationManagerTest, CreatePublicationSdkCreatePublisherFails) {
    StatusWithErrorMsg status;
    ASDVGateway_PublicationMetadata_t outMetadata;

    // Mock SdvComms returns error on CreatePublisher
    EXPECT_CALL(mMockSdvComms, CreatePublisher(_))
            .WillOnce(Return(android::base::unexpected<::sdv::SdvStatus>(
                    ::sdv::SdvStatus(::sdv::SdvStatusCode::kInternal, "SDK mock error"))));

    ASDVGateway_CreatePublicationParamsV2_t params = {
            .serviceUnitName = "my-publisher",
            .unitType =
                    {
                            .sdvPackageName = "test.package.name",
                            .serviceBundleName = "TestBundle",
                            .unitTypeName = "MyType",
                    },
    };

    EXPECT_EQ(ASDVGateway_Client_createPublicationV2(mClient, &params, &outMetadata, &status),
              ASDVGateway_StatusCode_INTERNAL);
}

TEST_F(PublicationManagerTest, DestroyPublicationNotFound) {
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_destroyPublication(mClient, 999, &status),
              ASDVGateway_StatusCode_NOT_FOUND);
}

TEST_F(PublicationManagerTest, PublishMessagesNotFound) {
    StatusWithErrorMsg status;
    std::vector<uint8_t> buffer(64, 0xAA);
    EXPECT_EQ(ASDVGateway_Client_publishMessages(mClient, buffer.data(), buffer.size(), 999,
                                                 &status),
              ASDVGateway_StatusCode_NOT_FOUND);
}

TEST_F(PublicationManagerTest, PublishMessagesSdkWriteFails) {
    StatusWithErrorMsg status;

    auto mockPublisher = std::make_unique<sdv_comms::dt::MockPublisher>();
    auto* mockPublisherPtr = mockPublisher.get();

    auto pubMetadataResult = sdv_comms::sd::PublisherUnitMetadata::Create();
    ASSERT_TRUE(pubMetadataResult.IsValid());
    ASSERT_TRUE(pubMetadataResult.SetMessageSize(kMessageSizeBytes).isOk());
    ASSERT_TRUE(pubMetadataResult.SetMessageCount(kMessageCount).isOk());

    EXPECT_CALL(*mockPublisherPtr, GetMetadata()).WillRepeatedly(Return(pubMetadataResult));

    EXPECT_CALL(mMockSdvComms, CreatePublisher(_))
            .WillOnce([&](sdv_comms::sd::UnitRegistrationArgs) {
                return ::sdv::SdvResult<std::unique_ptr<sdv_comms::dt::Publisher>>(
                        std::move(mockPublisher));
            });

    ASDVGateway_CreatePublicationParamsV2_t params = {
            .serviceUnitName = "my-publisher",
            .unitType =
                    {
                            .sdvPackageName = "test.package.name",
                            .serviceBundleName = "TestBundle",
                            .unitTypeName = "MyType",
                    },
            .publisherUnitMetadata =
                    {
                            .version = 1,
                            .messageSizeBytes = kMessageSizeBytes,
                            .messageCount = kMessageCount,
                            .topicName = "my-topic",
                    },
    };

    ASDVGateway_PublicationMetadata_t outMetadata;
    ASSERT_EQ(ASDVGateway_Client_createPublicationV2(mClient, &params, &outMetadata, &status),
              ASDVGateway_StatusCode_OK);

    std::vector<uint8_t> buffer(kMessageSizeBytes, 0xAA);
    // WriteMessages returns RESOURCE_EXHAUSTED error
    EXPECT_CALL(*mockPublisherPtr, WriteMessages(_, kMessageSizeBytes))
            .WillOnce(Return(android::base::unexpected<::sdv::SdvStatus>(
                    ::sdv::SdvStatus(::sdv::SdvStatusCode::kResourceExhausted, "buffer full"))));

    EXPECT_EQ(ASDVGateway_Client_publishMessages(mClient, buffer.data(), buffer.size(),
                                                 outMetadata.publicationId, &status),
              ASDVGateway_StatusCode_RESOURCE_EXHAUSTED)
            << "Error message: " << status.errorMessage;

    EXPECT_CALL(*mockPublisherPtr, Die()).Times(1);
}

TEST_F(PublicationManagerTest, ClientCreatePublicationV1Succeeds) {
    StatusWithErrorMsg status;

    // Setup mock publisher
    auto mockPublisher = std::make_unique<sdv_comms::dt::MockPublisher>();
    auto* mockPublisherPtr = mockPublisher.get();

    auto pubMetadataResult = sdv_comms::sd::PublisherUnitMetadata::Create();
    ASSERT_TRUE(pubMetadataResult.IsValid());
    ASSERT_TRUE(pubMetadataResult.SetMessageSize(kMessageSizeBytes).isOk());
    ASSERT_TRUE(pubMetadataResult.SetMessageCount(kMessageCount).isOk());

    EXPECT_CALL(*mockPublisherPtr, GetMetadata()).WillRepeatedly(Return(pubMetadataResult));

    // Set up SdvComms expectation
    EXPECT_CALL(mMockSdvComms, CreatePublisher(_))
            .WillOnce([&](sdv_comms::sd::UnitRegistrationArgs args) {
                EXPECT_EQ(args.GetServiceUnitName(), "my-publisher");
                return ::sdv::SdvResult<std::unique_ptr<sdv_comms::dt::Publisher>>(
                        std::move(mockPublisher));
            });

    // Create publication V1
    ASDVGateway_CreatePublicationParams_t params = {
            .serviceUnitName = "my-publisher",
            .unitType =
                    {
                            .sdvPackageName = "test.package.name",
                            .serviceBundleName = "TestBundle",
                            .unitTypeName = "MyType",
                    },
            .publisherUnitMetadata =
                    {
                            .version = 1,
                            .messageSizeBytes = kMessageSizeBytes,
                            .messageCount = kMessageCount,
                    },
            .applicationMetadata =
                    {
                            .valueHolderSizeBytes = 0,
                            .valueHolder = nullptr,
                    },
    };

    ASDVGateway_PublicationMetadata_t outMetadata;
    EXPECT_EQ(ASDVGateway_Client_createPublication(mClient, &params, &outMetadata, &status),
              ASDVGateway_StatusCode_OK)
            << "Error message: " << status.errorMessage;

    EXPECT_EQ(outMetadata.messageSizeBytes, kMessageSizeBytes);
    EXPECT_EQ(outMetadata.messageCount, kMessageCount);
    EXPECT_GT(outMetadata.publicationId, 0);

    EXPECT_CALL(*mockPublisherPtr, Die()).Times(1);
}

}  // namespace test
}  // namespace android::sdv::gateway::client
