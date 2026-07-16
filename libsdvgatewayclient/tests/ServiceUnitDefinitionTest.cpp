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
#include "ServiceUnitDefinition.h"
#include "StatusWithErrorMsg.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <sdv/mock_sdv_comms.hpp>
#include <sdv/sdv_comms.hpp>

namespace android::sdv::gateway::client {
namespace test {

using ::testing::NiceMock;

class ServiceUnitDefinitionTest : public ::testing::Test {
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

    sdv_comms::sd::ServiceUnitDefinition createTestUnitDefinition(bool isServer, bool isPublisher) {
        auto unitTypeRes =
                sdv_comms::sd::UnitType::Create("test.package.name", "TestBundle", "MyUnitType");
        EXPECT_TRUE(unitTypeRes.has_value());

        auto fqinRes = sdv_comms::id::ServiceFqin::Create("vm1", "test.package.name", "TestBundle",
                                                          "inst1");
        EXPECT_TRUE(fqinRes.has_value());

        sdv_comms::id::ServicePublicKey pubKey{};
        auto identityRes = sdv_comms::id::ServiceIdentity::Create(12345, fqinRes.value(), pubKey);
        EXPECT_TRUE(identityRes.has_value());

        auto unitIdRes = sdv_comms::id::UnitIdentifier::Create(identityRes.value(), "unit1");
        EXPECT_TRUE(unitIdRes.has_value());

        sdv_comms::sd::UnitMetadata metadata;
        if (isServer) {
            auto serverMeta = sdv_comms::sd::ServerUnitMetadata::Create();
            EXPECT_TRUE(serverMeta.SetVersion(2).isOk());
            metadata.emplace<sdv_comms::sd::ServerUnitMetadata>(std::move(serverMeta));
        } else if (isPublisher) {
            auto pubMeta = sdv_comms::sd::PublisherUnitMetadata::Create();
            EXPECT_TRUE(pubMeta.SetVersion(1).isOk());
            EXPECT_TRUE(pubMeta.SetMessageSize(512).isOk());
            EXPECT_TRUE(pubMeta.SetMessageCount(16).isOk());
            EXPECT_TRUE(pubMeta.SetTopic("test-topic").isOk());
            metadata.emplace<sdv_comms::sd::PublisherUnitMetadata>(std::move(pubMeta));
        }

        sdv_comms::sd::ServiceUnitDefinition unitDef{
                .unit_identifier = unitIdRes.value(),
                .unit_type = unitTypeRes.value(),
                .location =
                        sdv_comms::sd::ServiceUnitDefinition::RelativeLocation::LocalSdvInstance,
                .unit_metadata = std::move(metadata),
                .application_metadata = {0x01, 0x02, 0x03, 0x04},
        };

        return unitDef;
    }

    NiceMock<sdv_comms::MockSdvComms> mMockSdvComms;
    ASDVGateway_Client* mClient{nullptr};
};

TEST_F(ServiceUnitDefinitionTest, GetServiceUnitIdentifierSuccess) {
    StatusWithErrorMsg status;
    auto sdkUnitDef = createTestUnitDefinition(/*isServer=*/true, /*isPublisher=*/false);
    ASDVGateway_ServiceUnitDefinition cUnitDef(std::move(sdkUnitDef));

    ASDVGateway_ServiceUnitIdentifier_t identifier{};
    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(mClient, &cUnitDef,
                                                                         &identifier, &status),
              ASDVGateway_StatusCode_OK);
    EXPECT_STREQ(identifier.serviceFqin.sdvVmName, "vm1");
    EXPECT_STREQ(identifier.serviceFqin.packageName, "test.package.name");
    EXPECT_STREQ(identifier.serviceFqin.serviceBundleName, "TestBundle");
    EXPECT_STREQ(identifier.serviceFqin.serviceInstanceName, "inst1");
    EXPECT_STREQ(identifier.serviceUnitName, "unit1");
}

TEST_F(ServiceUnitDefinitionTest, GetServiceUnitIdentifierNullArgs) {
    StatusWithErrorMsg status;
    auto sdkUnitDef = createTestUnitDefinition(/*isServer=*/true, /*isPublisher=*/false);
    ASDVGateway_ServiceUnitDefinition cUnitDef(std::move(sdkUnitDef));
    ASDVGateway_ServiceUnitIdentifier_t identifier{};

    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(mClient, nullptr,
                                                                         &identifier, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);

    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(mClient, &cUnitDef,
                                                                         nullptr, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(ServiceUnitDefinitionTest, GetUnitTypeSuccess) {
    StatusWithErrorMsg status;
    auto sdkUnitDef = createTestUnitDefinition(/*isServer=*/true, /*isPublisher=*/false);
    ASDVGateway_ServiceUnitDefinition cUnitDef(std::move(sdkUnitDef));

    ASDVGateway_UnitType_t unitType{};
    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getUnitType(mClient, &cUnitDef, &unitType, &status),
              ASDVGateway_StatusCode_OK);
    EXPECT_STREQ(unitType.sdvPackageName, "test.package.name");
    EXPECT_STREQ(unitType.serviceBundleName, "TestBundle");
    EXPECT_STREQ(unitType.unitTypeName, "MyUnitType");
}

TEST_F(ServiceUnitDefinitionTest, GetUnitTypeNullArgs) {
    StatusWithErrorMsg status;
    auto sdkUnitDef = createTestUnitDefinition(/*isServer=*/true, /*isPublisher=*/false);
    ASDVGateway_ServiceUnitDefinition cUnitDef(std::move(sdkUnitDef));
    ASDVGateway_UnitType_t unitType{};

    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getUnitType(mClient, nullptr, &unitType, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);

    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getUnitType(mClient, &cUnitDef, nullptr, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(ServiceUnitDefinitionTest, ServerUnitMetadataAccessors) {
    StatusWithErrorMsg status;
    auto sdkUnitDef = createTestUnitDefinition(/*isServer=*/true, /*isPublisher=*/false);
    ASDVGateway_ServiceUnitDefinition cUnitDef(std::move(sdkUnitDef));

    EXPECT_TRUE(ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata(mClient, &cUnitDef));
    EXPECT_FALSE(ASDVGateway_ServiceUnitDefinition_hasPublisherUnitMetadata(mClient, &cUnitDef));

    ASDVGateway_ServerUnitMetadata_t serverMeta{};
    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getServerUnitMetadata(mClient, &cUnitDef,
                                                                      &serverMeta, &status),
              ASDVGateway_StatusCode_OK);
    EXPECT_EQ(serverMeta.version, 2u);

    // Fetching publisher metadata on a server unit fails precondition
    ASDVGateway_PublisherUnitMetadata_t pubMeta{};
    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadata(mClient, &cUnitDef,
                                                                         &pubMeta, &status),
              ASDVGateway_StatusCode_FAILED_PRECONDITION);
}

TEST_F(ServiceUnitDefinitionTest, ServerUnitMetadataNullArgs) {
    StatusWithErrorMsg status;
    auto sdkUnitDef = createTestUnitDefinition(/*isServer=*/true, /*isPublisher=*/false);
    ASDVGateway_ServiceUnitDefinition cUnitDef(std::move(sdkUnitDef));
    ASDVGateway_ServerUnitMetadata_t serverMeta{};

    EXPECT_FALSE(ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata(mClient, nullptr));

    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getServerUnitMetadata(mClient, nullptr, &serverMeta,
                                                                      &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);

    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getServerUnitMetadata(mClient, &cUnitDef, nullptr,
                                                                      &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(ServiceUnitDefinitionTest, PublisherUnitMetadataAccessors) {
    StatusWithErrorMsg status;
    auto sdkUnitDef = createTestUnitDefinition(/*isServer=*/false, /*isPublisher=*/true);
    ASDVGateway_ServiceUnitDefinition cUnitDef(std::move(sdkUnitDef));

    EXPECT_FALSE(ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata(mClient, &cUnitDef));
    EXPECT_TRUE(ASDVGateway_ServiceUnitDefinition_hasPublisherUnitMetadata(mClient, &cUnitDef));

    ASDVGateway_PublisherUnitMetadata_t pubMeta{};
    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadata(mClient, &cUnitDef,
                                                                         &pubMeta, &status),
              ASDVGateway_StatusCode_OK);
    EXPECT_EQ(pubMeta.version, 1u);
    EXPECT_EQ(pubMeta.messageSizeBytes, 512u);
    EXPECT_EQ(pubMeta.messageCount, 16u);

    ASDVGateway_PublisherUnitMetadataV2_t pubMetaV2{};
    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadataV2(mClient, &cUnitDef,
                                                                           &pubMetaV2, &status),
              ASDVGateway_StatusCode_OK);
    EXPECT_EQ(pubMetaV2.version, 1u);
    EXPECT_EQ(pubMetaV2.messageSizeBytes, 512u);
    EXPECT_EQ(pubMetaV2.messageCount, 16u);
    EXPECT_STREQ(pubMetaV2.topicName, "test-topic");

    // Fetching server metadata on a publisher unit fails precondition
    ASDVGateway_ServerUnitMetadata_t serverMeta{};
    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getServerUnitMetadata(mClient, &cUnitDef,
                                                                      &serverMeta, &status),
              ASDVGateway_StatusCode_FAILED_PRECONDITION);
}

TEST_F(ServiceUnitDefinitionTest, PublisherUnitMetadataNullArgs) {
    StatusWithErrorMsg status;
    auto sdkUnitDef = createTestUnitDefinition(/*isServer=*/false, /*isPublisher=*/true);
    ASDVGateway_ServiceUnitDefinition cUnitDef(std::move(sdkUnitDef));
    ASDVGateway_PublisherUnitMetadata_t pubMeta{};
    ASDVGateway_PublisherUnitMetadataV2_t pubMetaV2{};

    EXPECT_FALSE(ASDVGateway_ServiceUnitDefinition_hasPublisherUnitMetadata(mClient, nullptr));

    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadata(mClient, nullptr, &pubMeta,
                                                                         &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);

    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadata(mClient, &cUnitDef,
                                                                         nullptr, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);

    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadataV2(mClient, nullptr,
                                                                           &pubMetaV2, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);

    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadataV2(mClient, &cUnitDef,
                                                                           nullptr, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(ServiceUnitDefinitionTest, ValueHolderAccessors) {
    StatusWithErrorMsg status;
    auto sdkUnitDef = createTestUnitDefinition(/*isServer=*/true, /*isPublisher=*/false);
    ASDVGateway_ServiceUnitDefinition cUnitDef(std::move(sdkUnitDef));

    uint32_t sizeBytes = 0;
    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getValueHolderSizeBytes(mClient, &cUnitDef,
                                                                        &sizeBytes, &status),
              ASDVGateway_StatusCode_OK);
    EXPECT_EQ(sizeBytes, 4u);

    std::vector<uint8_t> buffer(4);
    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getValueHolderBuffer(mClient, &cUnitDef,
                                                                     buffer.size(), buffer.data(),
                                                                     &status),
              ASDVGateway_StatusCode_OK);
    EXPECT_EQ(buffer, std::vector<uint8_t>({0x01, 0x02, 0x03, 0x04}));

    // Buffer size too small
    std::vector<uint8_t> smallBuffer(2);
    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getValueHolderBuffer(mClient, &cUnitDef,
                                                                     smallBuffer.size(),
                                                                     smallBuffer.data(), &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(ServiceUnitDefinitionTest, ValueHolderNullArgs) {
    StatusWithErrorMsg status;
    auto sdkUnitDef = createTestUnitDefinition(/*isServer=*/true, /*isPublisher=*/false);
    ASDVGateway_ServiceUnitDefinition cUnitDef(std::move(sdkUnitDef));
    uint32_t sizeBytes = 0;
    uint8_t buffer[4];

    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getValueHolderSizeBytes(mClient, nullptr,
                                                                        &sizeBytes, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);

    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getValueHolderSizeBytes(mClient, &cUnitDef, nullptr,
                                                                        &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);

    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getValueHolderBuffer(mClient, nullptr,
                                                                     sizeof(buffer), buffer,
                                                                     &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);

    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getValueHolderBuffer(mClient, &cUnitDef,
                                                                     sizeof(buffer), nullptr,
                                                                     &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

}  // namespace test
}  // namespace android::sdv::gateway::client
