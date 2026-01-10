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

#include "MockLibsdvgatewayclient.h"
#include "libsdvgatewayclient.h"
#include "vhal_proxy_unit_test.h"

#include <android-base/logging.h>
#include <android/binder_process.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <VehicleUtils.h>
#include <vhal_proxy.h>

#include <ctime>
#include <string>

namespace {
using ::aidl::android::hardware::automotive::vehicle::RawPropValues;
using ::aidl::android::hardware::automotive::vehicle::StatusCode;
using ::aidl::android::hardware::automotive::vehicle::VehiclePropValue;
using ::android::sdv::gateway::client::test::MockLibSdvgatewayClient;
using ::android::sdv::gateway::test::VhalProxyUnitTest;
using ::testing::Return;
using PropertyChangeCallback = std::function<void(int32_t property_id, int32_t area_id)>;
using SubscriptionCallback = std::function<void(const ASDVGateway_SubscriptionNotificationData_t&)>;
}  // namespace

namespace android::sdv::vhal_proxy::test {

TEST_F(VhalProxyUnitTest, CreatePublicationFailsWithNullGatewayClient) {
    // Arrange: Given that an invalid reference for an SDV Gateway client is provided when creating
    // a Vhal publisher.
    ASDVGateway_Client* null_client = nullptr;
    std::string pub_config_path = kDefaultConfigDir + "/PublisherConfig";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                null_client);

    // Act: When the publisher tries to write a message.
    const auto const_prop_value = 10.0f;
    RawPropValues raw_prop_value{
            .floatValues = {const_prop_value},
    };

    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId1,
                                        .value = raw_prop_value};

    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});

    // Assert: An error is produced. In the current Vhal implementation, the effect of setting a
    // nullptr client is seen as if the publisher created from the Json config is unavailable, which
    // makes the writing of messages to fail.
    EXPECT_THAT(write_errs.size(), 1);
    EXPECT_THAT(write_errs[0].error().code(), StatusCode::INVALID_ARG);
}

TEST_F(VhalProxyUnitTest, ListInactivePublishersSucceedsWhenThereAreNoInactivePublishers) {
    // Arrange: Given that an SDV Gateway client is provided
    // And that a publisher with 2 valid publications is created.
    std::string config_path = kDefaultConfigDir + "/DummyPublisher";
    setupSuccessfulCallForCreatePublication("sdv-sample-vhal-property-first", /* publicationId */ 0,
                                            /* messageSize */ 5, /* messageCount */ 8);
    setupSuccessfulCallForCreatePublication("sdv-sample-vhal-property-second",
                                            /* publicationId */ 0, /* messageSize */ 5,
                                            /* messageCount */ 8);
    android::sdv::vhal_proxy::VhalProxy vhal_proxy1 =
            android::sdv::vhal_proxy::VhalProxy({config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // And that a publisher that tries to create the same 2 publications is created.
    setupFailedCallsForCreatePublication("sdv-sample-vhal-property-first");
    setupFailedCallsForCreatePublication("sdv-sample-vhal-property-second");
    android::sdv::vhal_proxy::VhalProxy vhal_proxy2 =
            android::sdv::vhal_proxy::VhalProxy({config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // Act: When the list of unavailable publishers in each vhal proxy is retrieved.
    auto result1 = vhal_proxy1.ListInactivePublishers();

    // Assert: The calls succeed and the expected number of unavailable publishers is obtained (0
    // for the first vhal proxy as the initial 2 were registered).
    EXPECT_TRUE(result1.ok());

    auto service_units1 = result1.value();
    EXPECT_THAT(service_units1.size(), 0);
}

TEST_F(VhalProxyUnitTest, ListInactivePublishersSucceedsWhenThereAreInactivePublishers) {
    // Arrange: Given that an SDV Gateway client is provided
    // And that a publisher with 2 valid publications is created.
    std::string config_path = kDefaultConfigDir + "/DummyPublisher";
    setupSuccessfulCallForCreatePublication("sdv-sample-vhal-property-first", /* publicationId */ 0,
                                            /* messageSize */ 5, /* messageCount */ 8);
    setupSuccessfulCallForCreatePublication("sdv-sample-vhal-property-second",
                                            /* publicationId */ 0, /* messageSize */ 5,
                                            /* messageCount */ 8);
    android::sdv::vhal_proxy::VhalProxy vhal_proxy1 =
            android::sdv::vhal_proxy::VhalProxy({config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // And that a publisher that tries to create the same 2 publications is created.
    setupFailedCallsForCreatePublication("sdv-sample-vhal-property-first");
    setupFailedCallsForCreatePublication("sdv-sample-vhal-property-second");
    android::sdv::vhal_proxy::VhalProxy vhal_proxy2 =
            android::sdv::vhal_proxy::VhalProxy({config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // Act: When the list of unavailable publishers in the second vhal proxy is retrieved.
    auto result2 = vhal_proxy2.ListInactivePublishers();

    // Assert: The calls succeed and the expected number of unavailable publishers is obtained (2
    // for the second vhal proxy as they could not get registered because they duplicate the
    // existing ones).
    EXPECT_TRUE(result2.ok());

    // The expected values.
    std::vector<std::pair<int, int>> expected_values = {
            {kPropertyId2, 1},
            {kPropertyId2, 2},
    };

    auto service_units2 = result2.value();

    std::sort(service_units2.begin(), service_units2.end(),
              [](const auto& a, const auto& b) { return a.second < b.second; });

    EXPECT_THAT(service_units2.size(), 2);

    for (size_t i = 0; i < service_units2.size(); ++i) {
        EXPECT_THAT(service_units2[i].first, expected_values[i].first);
        EXPECT_THAT(service_units2[i].second, expected_values[i].second);
    }
}

TEST_F(VhalProxyUnitTest, ListInactivePublishersSucceedsWhenSomeInactivePublishersAreSet) {
    // Arrange: Given that an SDV Gateway client is provided
    // And that a publisher with 2 valid publications is created.
    std::string config_path = kDefaultConfigDir + "/DummyPublisher";
    setupSuccessfulCallForCreatePublication("sdv-sample-vhal-property-first", /* publicationId */ 0,
                                            /* messageSize */ 5, /* messageCount */ 8);
    setupSuccessfulCallForCreatePublication("sdv-sample-vhal-property-second",
                                            /* publicationId */ 0, /* messageSize */ 5,
                                            /* messageCount */ 8);
    android::sdv::vhal_proxy::VhalProxy vhal_proxy1 =
            android::sdv::vhal_proxy::VhalProxy({config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // And that a publisher that tries to create the same 2 publications is created.
    setupFailedCallsForCreatePublication("sdv-sample-vhal-property-first");
    setupFailedCallsForCreatePublication("sdv-sample-vhal-property-second");
    android::sdv::vhal_proxy::VhalProxy vhal_proxy2 =
            android::sdv::vhal_proxy::VhalProxy({config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // Act: When the list of unavailable publishers in each vhal proxy is retrieved.
    auto result1 = vhal_proxy1.ListInactivePublishers();
    auto result2 = vhal_proxy2.ListInactivePublishers();

    // Assert: The calls succeed and the expected number of unavailable publishers is obtained (0
    // for the first vhal proxy as the initial 2 were registered and 0 for the second vhal proxy as
    // they could not get registered because they duplicate the existing ones).
    EXPECT_TRUE(result1.ok());
    EXPECT_TRUE(result2.ok());

    // The expected values.
    std::vector<std::pair<int, int>> expected_values = {
            {kPropertyId2, 1},
            {kPropertyId2, 2},
    };

    auto service_units1 = result1.value();
    auto service_units2 = result2.value();

    std::sort(service_units2.begin(), service_units2.end(),
              [](const auto& a, const auto& b) { return a.second < b.second; });

    EXPECT_THAT(service_units1.size(), 0);
    EXPECT_THAT(service_units2.size(), 2);

    for (size_t i = 0; i < service_units2.size(); ++i) {
        EXPECT_THAT(service_units2[i].first, expected_values[i].first);
        EXPECT_THAT(service_units2[i].second, expected_values[i].second);
    }
}

TEST_F(VhalProxyUnitTest, WriteMessagesSucceedsWhenPublicationsHaveBeenCreated) {
    // Arrange: Given that an SDV Gateway client is provided.
    setupSuccessfulCallForCreatePublication("sdv-sample-vhal-proxy-tire-pressure-front-left",
                                            /* publicationId */ 0, /* messageSize */ 5,
                                            /* messageCount */ 8);
    setupSuccessfulCallForCreatePublication("sdv-sample-vhal-proxy-tire-pressure-front-right",
                                            /* publicationId */ 1, /* messageSize */ 5,
                                            /* messageCount */ 8);
    setupSuccessfulCallForCreatePublication("sdv-sample-vhal-proxy-tire-pressure-rear-left",
                                            /* publicationId */ 2, /* messageSize */ 5,
                                            /* messageCount */ 8);
    setupSuccessfulCallForCreatePublication("sdv-sample-vhal-proxy-tire-pressure-rear-right",
                                            /* publicationId */ 3, /* messageSize */ 5,
                                            /* messageCount */ 8);

    // And that a Vhal publisher is created.
    std::string pub_config_path = kDefaultConfigDir + "/PublisherConfig";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // Act: When messages are published.
    setupSuccessfulCallForPublishMessages(/* publicationId */ 0);

    const auto const_prop_value = 10.0f;
    RawPropValues raw_prop_value{
            .floatValues = {const_prop_value},
    };

    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId1,
                                        .value = raw_prop_value};

    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});

    // Assert: No errors are produced.
    EXPECT_THAT(write_errs.size(), 0);
}

TEST_F(VhalProxyUnitTest, WriteMessagesFailsWhenTheAreaIdIsUnknown) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And a vhal proxy publisher is created.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0, /* messageSize */ 6,
                                            /* messageCount */ 8);
    std::string pub_config_path = kDefaultConfigDir + "/RangeRemainingPublisherFloat";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);
    const auto const_prop_value = 10.0f;

    // Act: When trying to publish messages to an area that does not exist.
    int32_t unknown_area_id = 4;
    RawPropValues raw_prop_value{
            .floatValues = {const_prop_value},
    };
    VehiclePropValue vehicle_prop_value{.areaId = unknown_area_id,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};
    const auto result = pub_vhal_proxy.WriteMessages({vehicle_prop_value});

    // Assert: The call obtains an element with an error highlighting the invalid argument value.
    EXPECT_THAT(result.size(), 1);
    EXPECT_THAT(result[0].error().code(), StatusCode::INVALID_ARG);
    EXPECT_THAT(result[0].error().message(),
                testing::Eq("Publisher with areaId: 4 does not exist for publisher with id: 98765: "
                            "INVALID_ARG"));
}

TEST_F(VhalProxyUnitTest, WriteMessagesFailsWhenThePropertyIdIsUnknown) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And a vhal proxy publisher is created.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0, /* messageSize */ 6,
                                            /* messageCount */ 8);
    std::string pub_config_path = kDefaultConfigDir + "/RangeRemainingPublisherFloat";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);
    const auto const_prop_value = 10.0f;

    // Act: When trying to publish messages to a propertyId that does not exist.
    const int32_t unknown_property_id = 4;
    RawPropValues raw_prop_value{
            .floatValues = {const_prop_value},
    };
    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = unknown_property_id,
                                        .value = raw_prop_value};
    const auto result = pub_vhal_proxy.WriteMessages({vehicle_prop_value});

    // Assert: The call obtains an element with an error highlighting the invalid argument value.
    EXPECT_THAT(result.size(), 1);
    EXPECT_THAT(result[0].error().code(), StatusCode::INVALID_ARG);
    EXPECT_THAT(result[0].error().message(),
                testing::Eq("Publisher with id: 4 does not exist in vhal proxy: INVALID_ARG"));
}

TEST_F(VhalProxyUnitTest, WriteMessagesFailsWhenTheMessageMappingIsIncorrect) {
    // Arrange: Given that an SDV Gateway client is provided with a mismatch on the mapping
    // configuration. And a vhal proxy publisher is created.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0, /* messageSize */ 6,
                                            /* messageCount */ 8);
    std::string pub_config_path =
            kDefaultConfigDir + "/InvalidJsonConfigurationWrongMessageMapping";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // Act: When trying to publish messages.
    const auto const_prop_value = 10.0f;
    RawPropValues raw_prop_value{
            .floatValues = {const_prop_value},
    };
    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};

    const auto result = pub_vhal_proxy.WriteMessages({vehicle_prop_value});

    // Assert: The call obtains an element with an error highlighting the invalid argument value.
    EXPECT_THAT(result.size(), 1);
    EXPECT_THAT(result[0].error().code(), StatusCode::INTERNAL_ERROR);
    EXPECT_THAT(result[0].error().message(), testing::Eq("INTERNAL_ERROR"));
}

TEST_F(VhalProxyUnitTest, WriteMessagesFailsWhenWritingAMessageWithUnknownFieldType) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And a vhal proxy publisher is created using a descriptor with types unknown to VHAL Proxy.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0, /* messageSize */ 6,
                                            /* messageCount */ 8);
    std::string pub_config_path = kDefaultConfigDir + "/InvalidJsonConfigurationUnknownFieldType";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // Act: When trying to write a message.
    const auto const_prop_value = 10.0f;
    RawPropValues raw_prop_value{
            .floatValues = {const_prop_value},
    };

    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};
    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});

    // Assert: The writing of the message fails as the vehicle_prop_value can't be serialized.
    EXPECT_THAT(write_errs.size(), 1);
    EXPECT_THAT(write_errs[0].error().code(), StatusCode::INTERNAL_ERROR);
}

}  // namespace android::sdv::vhal_proxy::test
