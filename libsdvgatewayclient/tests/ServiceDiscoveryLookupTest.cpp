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
#include "libsdvgatewayclient.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <sdv/mock_sdv_comms.hpp>
#include <sdv/sdv_comms.hpp>

namespace android::sdv::gateway::client {
namespace test {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

class ServiceDiscoveryLookupTest : public ::testing::Test {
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

TEST_F(ServiceDiscoveryLookupTest, FetchServiceUnitsByTypeSucceeds) {
    StatusWithErrorMsg status;

    std::vector<sdv_comms::sd::ServiceUnitDefinition> unitList;
    unitList.push_back(createTestUnitDefinition(/*isServer=*/true, /*isPublisher=*/false));

    EXPECT_CALL(mMockSdvComms, ListUnitsByType(_))
            .WillOnce([&](const sdv_comms::sd::UnitType& type) {
                EXPECT_EQ(type.sdv_package_name(), "test.package.name");
                EXPECT_EQ(type.service_bundle_name(), "TestBundle");
                EXPECT_EQ(type.unit_type_name(), "MyUnitType");
                return sdv_comms::sd::ServiceUnitListResult(std::move(unitList));
            });

    ASDVGateway_UnitType_t searchType = {
            .sdvPackageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .unitTypeName = "MyUnitType",
    };

    std::vector<ASDVGateway_ServiceUnitDefinition> fetchedUnits;
    auto callback = [](const ASDVGateway_ServiceUnitDefinition* def, void* userData) {
        auto* units = static_cast<std::vector<ASDVGateway_ServiceUnitDefinition>*>(userData);
        ASSERT_NE(def, nullptr);
        units->push_back(*def);
    };

    EXPECT_EQ(ASDVGateway_Client_fetchServiceUnitsByType(mClient, &searchType, callback,
                                                         &fetchedUnits, &status),
              ASDVGateway_StatusCode_OK)
            << "Error: " << status.errorMessage;

    ASSERT_EQ(fetchedUnits.size(), 1u);
    ASDVGateway_UnitType_t unitType{};
    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getUnitType(mClient, &fetchedUnits[0], &unitType,
                                                            &status),
              ASDVGateway_StatusCode_OK);
    EXPECT_STREQ(unitType.sdvPackageName, "test.package.name");
    EXPECT_STREQ(unitType.serviceBundleName, "TestBundle");
    EXPECT_STREQ(unitType.unitTypeName, "MyUnitType");
    EXPECT_TRUE(ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata(mClient, &fetchedUnits[0]));
    EXPECT_FALSE(
            ASDVGateway_ServiceUnitDefinition_hasPublisherUnitMetadata(mClient, &fetchedUnits[0]));
}

TEST_F(ServiceDiscoveryLookupTest, FetchServiceUnitsByTypeNullArgs) {
    StatusWithErrorMsg status;
    ASDVGateway_UnitType_t searchType = {};
    auto callback = [](const ASDVGateway_ServiceUnitDefinition*, void*) {};

    EXPECT_EQ(ASDVGateway_Client_fetchServiceUnitsByType(mClient, nullptr, callback, nullptr,
                                                         &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);

    EXPECT_EQ(ASDVGateway_Client_fetchServiceUnitsByType(mClient, &searchType, nullptr, nullptr,
                                                         &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);

    EXPECT_EQ(ASDVGateway_Client_fetchServiceUnitsByType(nullptr, &searchType, callback, nullptr,
                                                         &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(ServiceDiscoveryLookupTest, FetchServiceUnitsByTypeUninitializedClient) {
    StatusWithErrorMsg status;
    ASSERT_EQ(ASDVGateway_Client_delete(mClient, &status), ASDVGateway_StatusCode_OK);
    mClient = nullptr;

    ASDVGateway_Client* uninitClient = nullptr;
    ASSERT_EQ(ASDVGateway_Client_new(&uninitClient, &status), ASDVGateway_StatusCode_OK);

    ASDVGateway_UnitType_t searchType = {};
    auto callback = [](const ASDVGateway_ServiceUnitDefinition*, void*) {};

    EXPECT_EQ(ASDVGateway_Client_fetchServiceUnitsByType(uninitClient, &searchType, callback,
                                                         nullptr, &status),
              ASDVGateway_StatusCode_FAILED_PRECONDITION);

    EXPECT_EQ(ASDVGateway_Client_delete(uninitClient, &status), ASDVGateway_StatusCode_OK);
}

TEST_F(ServiceDiscoveryLookupTest, FetchServiceUnitsByTypeSdkFailure) {
    StatusWithErrorMsg status;

    EXPECT_CALL(mMockSdvComms, ListUnitsByType(_))
            .WillOnce(Return(android::base::unexpected<::sdv::SdvStatus>(
                    ::sdv::SdvStatus(::sdv::SdvStatusCode::kNotFound, "Units not found"))));

    ASDVGateway_UnitType_t searchType = {
            .sdvPackageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .unitTypeName = "MyUnitType",
    };
    auto callback = [](const ASDVGateway_ServiceUnitDefinition*, void*) {};

    EXPECT_EQ(ASDVGateway_Client_fetchServiceUnitsByType(mClient, &searchType, callback, nullptr,
                                                         &status),
              ASDVGateway_StatusCode_NOT_FOUND);
}

TEST_F(ServiceDiscoveryLookupTest, FetchServiceUnitsByNameSucceeds) {
    StatusWithErrorMsg status;

    std::vector<sdv_comms::sd::ServiceUnitDefinition> unitList;
    unitList.push_back(createTestUnitDefinition(/*isServer=*/false, /*isPublisher=*/true));

    EXPECT_CALL(mMockSdvComms, ListUnitsByName(_))
            .WillOnce([&](const sdv_comms::sd::UnitNameDiscoveryArgs& args) {
                EXPECT_EQ(args.sdv_package_name(), "test.package.name");
                EXPECT_EQ(args.service_bundle_name(), "TestBundle");
                EXPECT_EQ(args.service_unit_name(), "unit1");
                EXPECT_EQ(args.sdv_vm_name(), "vm1");
                return sdv_comms::sd::ServiceUnitListResult(std::move(unitList));
            });

    ASDVGateway_UnitNameDiscoveryArgs_t searchArgs = {
            .sdvVmName = "vm1",
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "unit1",
    };

    std::vector<ASDVGateway_ServiceUnitDefinition> fetchedUnits;
    auto callback = [](const ASDVGateway_ServiceUnitDefinition* def, void* userData) {
        auto* units = static_cast<std::vector<ASDVGateway_ServiceUnitDefinition>*>(userData);
        ASSERT_NE(def, nullptr);
        units->push_back(*def);
    };

    EXPECT_EQ(ASDVGateway_Client_fetchServiceUnitsByName(mClient, &searchArgs, callback,
                                                         &fetchedUnits, &status),
              ASDVGateway_StatusCode_OK)
            << "Error: " << status.errorMessage;

    ASSERT_EQ(fetchedUnits.size(), 1u);
    ASDVGateway_ServiceUnitIdentifier_t identifier{};
    EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(mClient, &fetchedUnits[0],
                                                                         &identifier, &status),
              ASDVGateway_StatusCode_OK);
    EXPECT_STREQ(identifier.serviceFqin.sdvVmName, "vm1");
    EXPECT_STREQ(identifier.serviceFqin.packageName, "test.package.name");
    EXPECT_STREQ(identifier.serviceFqin.serviceBundleName, "TestBundle");
    EXPECT_STREQ(identifier.serviceFqin.serviceInstanceName, "inst1");
    EXPECT_STREQ(identifier.serviceUnitName, "unit1");
    EXPECT_FALSE(
            ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata(mClient, &fetchedUnits[0]));
    EXPECT_TRUE(
            ASDVGateway_ServiceUnitDefinition_hasPublisherUnitMetadata(mClient, &fetchedUnits[0]));
}

TEST_F(ServiceDiscoveryLookupTest, FetchServiceUnitsByNameNullArgs) {
    StatusWithErrorMsg status;
    ASDVGateway_UnitNameDiscoveryArgs_t searchArgs = {};
    auto callback = [](const ASDVGateway_ServiceUnitDefinition*, void*) {};

    EXPECT_EQ(ASDVGateway_Client_fetchServiceUnitsByName(mClient, nullptr, callback, nullptr,
                                                         &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);

    EXPECT_EQ(ASDVGateway_Client_fetchServiceUnitsByName(mClient, &searchArgs, nullptr, nullptr,
                                                         &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);

    EXPECT_EQ(ASDVGateway_Client_fetchServiceUnitsByName(nullptr, &searchArgs, callback, nullptr,
                                                         &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(ServiceDiscoveryLookupTest, FetchServiceUnitsByTypeMultipleRecordsSucceeds) {
    StatusWithErrorMsg status;

    std::vector<sdv_comms::sd::ServiceUnitDefinition> unitList;
    unitList.push_back(createTestUnitDefinition(/*isServer=*/true, /*isPublisher=*/false));
    unitList.push_back(createTestUnitDefinition(/*isServer=*/false, /*isPublisher=*/true));

    EXPECT_CALL(mMockSdvComms, ListUnitsByType(_))
            .WillOnce([&](const sdv_comms::sd::UnitType& type) {
                EXPECT_EQ(type.sdv_package_name(), "test.package.name");
                EXPECT_EQ(type.service_bundle_name(), "TestBundle");
                EXPECT_EQ(type.unit_type_name(), "MyUnitType");
                return sdv_comms::sd::ServiceUnitListResult(std::move(unitList));
            });

    ASDVGateway_UnitType_t searchType = {
            .sdvPackageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .unitTypeName = "MyUnitType",
    };

    std::vector<ASDVGateway_ServiceUnitDefinition> fetchedUnits;
    auto callback = [](const ASDVGateway_ServiceUnitDefinition* def, void* userData) {
        auto* units = static_cast<std::vector<ASDVGateway_ServiceUnitDefinition>*>(userData);
        ASSERT_NE(def, nullptr);
        units->push_back(*def);
    };

    EXPECT_EQ(ASDVGateway_Client_fetchServiceUnitsByType(mClient, &searchType, callback,
                                                         &fetchedUnits, &status),
              ASDVGateway_StatusCode_OK)
            << "Error: " << status.errorMessage;

    ASSERT_EQ(fetchedUnits.size(), 2u);

    for (const auto& unitDef : fetchedUnits) {
        ASDVGateway_UnitType_t unitType{};
        EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getUnitType(mClient, &unitDef, &unitType,
                                                                &status),
                  ASDVGateway_StatusCode_OK);
        EXPECT_STREQ(unitType.sdvPackageName, "test.package.name");
        EXPECT_STREQ(unitType.serviceBundleName, "TestBundle");
        EXPECT_STREQ(unitType.unitTypeName, "MyUnitType");
    }

    EXPECT_TRUE(ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata(mClient, &fetchedUnits[0]));
    EXPECT_FALSE(
            ASDVGateway_ServiceUnitDefinition_hasPublisherUnitMetadata(mClient, &fetchedUnits[0]));

    EXPECT_FALSE(
            ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata(mClient, &fetchedUnits[1]));
    EXPECT_TRUE(
            ASDVGateway_ServiceUnitDefinition_hasPublisherUnitMetadata(mClient, &fetchedUnits[1]));
}

TEST_F(ServiceDiscoveryLookupTest, FetchServiceUnitsByNameMultipleRecordsSucceeds) {
    StatusWithErrorMsg status;

    std::vector<sdv_comms::sd::ServiceUnitDefinition> unitList;
    unitList.push_back(createTestUnitDefinition(/*isServer=*/true, /*isPublisher=*/false));
    unitList.push_back(createTestUnitDefinition(/*isServer=*/false, /*isPublisher=*/true));
    unitList.push_back(createTestUnitDefinition(/*isServer=*/true, /*isPublisher=*/false));

    EXPECT_CALL(mMockSdvComms, ListUnitsByName(_))
            .WillOnce([&](const sdv_comms::sd::UnitNameDiscoveryArgs& args) {
                EXPECT_EQ(args.sdv_package_name(), "test.package.name");
                EXPECT_EQ(args.service_bundle_name(), "TestBundle");
                EXPECT_EQ(args.service_unit_name(), "unit1");
                EXPECT_EQ(args.sdv_vm_name(), "vm1");
                return sdv_comms::sd::ServiceUnitListResult(std::move(unitList));
            });

    ASDVGateway_UnitNameDiscoveryArgs_t searchArgs = {
            .sdvVmName = "vm1",
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "unit1",
    };

    std::vector<ASDVGateway_ServiceUnitDefinition> fetchedUnits;
    auto callback = [](const ASDVGateway_ServiceUnitDefinition* def, void* userData) {
        auto* units = static_cast<std::vector<ASDVGateway_ServiceUnitDefinition>*>(userData);
        ASSERT_NE(def, nullptr);
        units->push_back(*def);
    };

    EXPECT_EQ(ASDVGateway_Client_fetchServiceUnitsByName(mClient, &searchArgs, callback,
                                                         &fetchedUnits, &status),
              ASDVGateway_StatusCode_OK)
            << "Error: " << status.errorMessage;

    ASSERT_EQ(fetchedUnits.size(), 3u);

    for (const auto& unitDef : fetchedUnits) {
        ASDVGateway_ServiceUnitIdentifier_t identifier{};
        EXPECT_EQ(ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(mClient, &unitDef,
                                                                             &identifier, &status),
                  ASDVGateway_StatusCode_OK);
        EXPECT_STREQ(identifier.serviceFqin.sdvVmName, "vm1");
        EXPECT_STREQ(identifier.serviceFqin.packageName, "test.package.name");
        EXPECT_STREQ(identifier.serviceFqin.serviceBundleName, "TestBundle");
        EXPECT_STREQ(identifier.serviceFqin.serviceInstanceName, "inst1");
        EXPECT_STREQ(identifier.serviceUnitName, "unit1");
    }

    EXPECT_TRUE(ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata(mClient, &fetchedUnits[0]));
    EXPECT_FALSE(
            ASDVGateway_ServiceUnitDefinition_hasPublisherUnitMetadata(mClient, &fetchedUnits[0]));

    EXPECT_FALSE(
            ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata(mClient, &fetchedUnits[1]));
    EXPECT_TRUE(
            ASDVGateway_ServiceUnitDefinition_hasPublisherUnitMetadata(mClient, &fetchedUnits[1]));

    EXPECT_TRUE(ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata(mClient, &fetchedUnits[2]));
    EXPECT_FALSE(
            ASDVGateway_ServiceUnitDefinition_hasPublisherUnitMetadata(mClient, &fetchedUnits[2]));
}

}  // namespace test
}  // namespace android::sdv::gateway::client
