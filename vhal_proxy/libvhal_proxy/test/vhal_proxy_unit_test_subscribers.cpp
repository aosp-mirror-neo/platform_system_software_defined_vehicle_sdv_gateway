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
using ::aidl::android::hardware::automotive::vehicle::VehiclePropertyStatus;
using ::aidl::android::hardware::automotive::vehicle::VehiclePropValue;
using ::android::sdv::gateway::client::test::MockLibSdvgatewayClient;
using ::android::sdv::gateway::test::VhalProxyUnitTest;
using ::testing::_;
using ::testing::An;
using ::testing::DoAll;
using ::testing::Eq;
using ::testing::NotNull;
using ::testing::Return;
using ::testing::SaveArg;
using ::testing::SetArgPointee;
using ::testing::SetArrayArgument;
using ::testing::StrEq;
using PropertyChangeCallback = std::function<void(int32_t property_id, int32_t area_id)>;
using SubscriptionCallback = std::function<void(const ASDVGateway_SubscriptionNotificationData_t&)>;
}  // namespace

namespace android::sdv::vhal_proxy::test {

TEST_F(VhalProxyUnitTest, ListInactiveSubscribersSucceedsWhenSomeInactiveSubscribersAreSet) {
    // Arrange: Given that an SDV Gateway client is provided
    // And that expect calls are set to fail when subscribing to non-existing publications
    setupFailedCallsForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                              "sdv-sample-vhal-property-first");
    setupFailedCallsForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                              "sdv-sample-vhal-property-second");
    setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName("", kPackageName,
                                                                     kServiceBundleName,
                                                                     "sdv-sample-vhal-property-"
                                                                     "first");
    setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName("", kPackageName,
                                                                     kServiceBundleName,
                                                                     "sdv-sample-vhal-property-"
                                                                     "second");

    // And that a vhal proxy client using such unavailable publications is created
    std::string config_path = kDefaultConfigDir + "/DummySubscriber";
    android::sdv::vhal_proxy::VhalProxy vhalProxy =
            android::sdv::vhal_proxy::VhalProxy({config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // Act: When the inactive subscribers are listed.
    auto result = vhalProxy.ListInactiveSubscribers();

    std::vector<std::pair<int, int>> expected_values = {
            {kPropertyId2, 1},
            {kPropertyId2, 2},
    };

    // Assert: The call to list subscribers succeeds and the outcome matches the expected values.
    EXPECT_TRUE(result.ok());

    auto service_units = result.value();
    std::sort(service_units.begin(), service_units.end(),
              [](const auto& a, const auto& b) { return a.second < b.second; });

    EXPECT_THAT(service_units.size(), 2);
    for (size_t i = 0; i < service_units.size(); ++i) {
        EXPECT_THAT(service_units[i].first, expected_values[i].first);
        EXPECT_THAT(service_units[i].second, expected_values[i].second);
    }
}

TEST_F(VhalProxyUnitTest, ReadMessagesSucceedsWhenReadingAFloatMessage) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And a vhal proxy publisher is created.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0, /* messageSize */ 6,
                                            /* messageCount */ 8);
    setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName("", kPackageName,
                                                                     kServiceBundleName,
                                                                     kServiceUnitName);
    std::string pub_config_path = kDefaultConfigDir + "/RangeRemainingPublisherFloat";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);
    const auto const_prop_value = 10.0f;

    // And that a message of type VehiclePropValue is written.
    setupSuccessfulCallForPublishMessages(/* publicationId */ 0);

    RawPropValues raw_prop_value{
            .floatValues = {const_prop_value},
    };
    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};
    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});
    EXPECT_THAT(write_errs.size(), 0);

    // And that a vhal proxy subscriber is created.
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberFloat";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    std::vector<uint8_t> expected_message_bytes = {0x05, 0x0d, 0x00, 0x00, 0x20, 0x41};

    // Act: When messages are read.
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_availableToRead(client,
                                                   Eq(0),  // srcPublicationId
                                                   _,      // outAvailableToRead
                                                   _       // outStatus
                                                   ))
            .WillOnce(DoAll(SetArgPointee<2>(1), Return(ASDVGateway_StatusCode_OK)));

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(client,
                                                         Eq(0),  // srcPublicationId
                                                         _,      // destMessagesBuffer
                                                         _,      // destMessagesBufferMaxSize
                                                         _,      // outActualMessageCount
                                                         _       // outStatus
                                                         ))
            .WillOnce(DoAll(SetArrayArgument<2>(expected_message_bytes.begin(),
                                                expected_message_bytes.end()),
                            SetArgPointee<4>(1), Return(ASDVGateway_StatusCode_OK)));

    const auto result = sub_vhal_proxy.ReadMessages(kPropertyId3, kAreaId);

    // Assert: The call to read obtains the expected written message
    if (result.has_value()) {
        auto values = result.value();
        for (auto& prop_value : values) {
            ALOGD("Vehicle prop value received: %s", prop_value.toString().c_str());
        }
    }

    EXPECT_TRUE(result.has_value());
    EXPECT_THAT(result.value()[0].value, raw_prop_value);
}

TEST_F(VhalProxyUnitTest, ReadMessagesSucceedsWhenReadingAStringMessage) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And a vhal proxy publisher is created.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0,
                                            /* messageSize */ 22,
                                            /* messageCount */ 8);
    setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName("", kPackageName,
                                                                     kServiceBundleName,
                                                                     kServiceUnitName);
    std::string pub_config_path = kDefaultConfigDir + "/RangeRemainingPublisherString";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // And that a message of type VehiclePropValue is written, which includes a string field.
    setupSuccessfulCallForPublishMessages(/* publicationId */ 0);

    RawPropValues raw_prop_value{
            .stringValue = "sample string value",
    };

    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};
    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});

    EXPECT_THAT(write_errs.size(), 0);

    // And that a vhal proxy subscriber is created.
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberString";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    std::vector<uint8_t> expected_message_bytes = {0x15, 0x0a, 0x13, 0x73, 0x61, 0x6d, 0x70, 0x6c,
                                                   0x65, 0x20, 0x73, 0x74, 0x72, 0x69, 0x6e, 0x67,
                                                   0x20, 0x76, 0x61, 0x6c, 0x75, 0x65};

    // Act: When messages are read.
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_availableToRead(client,
                                                   Eq(0),  // srcPublicationId
                                                   _,      // outAvailableToRead
                                                   _       // outStatus
                                                   ))
            .WillOnce(DoAll(SetArgPointee<2>(1), Return(ASDVGateway_StatusCode_OK)));

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(client,
                                                         Eq(0),  // srcPublicationId
                                                         _,      // destMessagesBuffer
                                                         _,      // destMessagesBufferMaxSize
                                                         _,      // outActualMessageCount
                                                         _       // outStatus
                                                         ))
            .WillOnce(DoAll(SetArrayArgument<2>(expected_message_bytes.begin(),
                                                expected_message_bytes.end()),
                            SetArgPointee<4>(1), Return(ASDVGateway_StatusCode_OK)));

    const auto result = sub_vhal_proxy.ReadMessages(kPropertyId3, kAreaId);

    // Assert: The call to read obtains the expected written message.
    if (result.has_value()) {
        auto values = result.value();
        for (auto& prop_value : values) {
            ALOGD("Vehicle prop value received: %s", prop_value.toString().c_str());
        }
    }

    EXPECT_TRUE(result.has_value());
    EXPECT_THAT(result.value()[0].value, raw_prop_value);
}

TEST_F(VhalProxyUnitTest, ReadMessagesSucceedsWhenReadingAnInt64Message) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And a vhal proxy publisher is created.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0,
                                            /* messageSize */ 3,
                                            /* messageCount */ 8);
    setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName("", kPackageName,
                                                                     kServiceBundleName,
                                                                     kServiceUnitName);
    std::string pub_config_path = kDefaultConfigDir + "/RangeRemainingPublisherInt64";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // And that a message of type VehiclePropValue is written, which includes an int64 field.
    setupSuccessfulCallForPublishMessages(/* publicationId */ 0);

    RawPropValues raw_prop_value{
            .int64Values = {64LL},
    };

    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};
    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});

    EXPECT_THAT(write_errs.size(), 0);

    // And that a vhal proxy subscriber is created.
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberInt64";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    std::vector<uint8_t> expected_message_bytes = {0x02, 0x08, 0x40};

    // Act: When messages are read.
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_availableToRead(client,
                                                   Eq(0),  // srcPublicationId
                                                   _,      // outAvailableToRead
                                                   _       // outStatus
                                                   ))
            .WillOnce(DoAll(SetArgPointee<2>(1), Return(ASDVGateway_StatusCode_OK)));

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(client,
                                                         Eq(0),  // srcPublicationId
                                                         _,      // destMessagesBuffer
                                                         _,      // destMessagesBufferMaxSize
                                                         _,      // outActualMessageCount
                                                         _       // outStatus
                                                         ))
            .WillOnce(DoAll(SetArrayArgument<2>(expected_message_bytes.begin(),
                                                expected_message_bytes.end()),
                            SetArgPointee<4>(1), Return(ASDVGateway_StatusCode_OK)));

    const auto result = sub_vhal_proxy.ReadMessages(kPropertyId3, kAreaId);

    // Assert: The call to read obtains the expected written message.
    if (result.has_value()) {
        auto values = result.value();
        for (auto& prop_value : values) {
            ALOGD("Vehicle prop value received: %s", prop_value.toString().c_str());
        }
    }

    EXPECT_TRUE(result.has_value());
    EXPECT_THAT(result.value()[0].value, raw_prop_value);
}

TEST_F(VhalProxyUnitTest, ReadMessagesSucceedsWhenReadingAnInt32Message) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And a vhal proxy publisher is created.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0,
                                            /* messageSize */ 3,
                                            /* messageCount */ 8);
    setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName("", kPackageName,
                                                                     kServiceBundleName,
                                                                     kServiceUnitName);
    std::string pub_config_path = kDefaultConfigDir + "/RangeRemainingPublisherInt32";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // And that a message of type VehiclePropValue is written, which includes an int32 field.
    setupSuccessfulCallForPublishMessages(/* publicationId */ 0);

    RawPropValues raw_prop_value{
            .int32Values = {5},
    };

    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};
    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});

    EXPECT_THAT(write_errs.size(), 0);

    // And that a vhal proxy subscriber is created.
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberInt32";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    std::vector<uint8_t> expected_message_bytes = {0x02, 0x08, 0x05};

    // Act: When messages are read.
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_availableToRead(client,
                                                   Eq(0),  // srcPublicationId
                                                   _,      // outAvailableToRead
                                                   _       // outStatus
                                                   ))
            .WillOnce(DoAll(SetArgPointee<2>(1), Return(ASDVGateway_StatusCode_OK)));

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(client,
                                                         Eq(0),  // srcPublicationId
                                                         _,      // destMessagesBuffer
                                                         _,      // destMessagesBufferMaxSize
                                                         _,      // outActualMessageCount
                                                         _       // outStatus
                                                         ))
            .WillOnce(DoAll(SetArrayArgument<2>(expected_message_bytes.begin(),
                                                expected_message_bytes.end()),
                            SetArgPointee<4>(1), Return(ASDVGateway_StatusCode_OK)));

    const auto result = sub_vhal_proxy.ReadMessages(kPropertyId3, kAreaId);

    // Assert: The call to read obtains the expected written message.
    if (result.has_value()) {
        auto values = result.value();
        for (auto& prop_value : values) {
            ALOGD("Vehicle prop value received: %s", prop_value.toString().c_str());
        }
    }

    EXPECT_TRUE(result.has_value());
    EXPECT_THAT(result.value()[0].value, raw_prop_value);
}

TEST_F(VhalProxyUnitTest, ReadMessagesSucceedsWhenReadingABytesMessage) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And a vhal proxy publisher is created.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0,
                                            /* messageSize */ 4,
                                            /* messageCount */ 8);
    setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName("", kPackageName,
                                                                     kServiceBundleName,
                                                                     kServiceUnitName);
    std::string pub_config_path = kDefaultConfigDir + "/RangeRemainingPublisherByte";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // And that a message of type VehiclePropValue is written, which includes a bytes field.
    setupSuccessfulCallForPublishMessages(/* publicationId */ 0);

    RawPropValues raw_prop_value{
            .byteValues = {static_cast<uint8_t>(8)},
    };

    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};
    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});

    EXPECT_THAT(write_errs.size(), 0);

    // And that a vhal proxy subscriber is created.
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberByte";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    std::vector<uint8_t> expected_message_bytes = {0x03, 0x0a, 0x01, 0x38};

    // Act: When messages are read.
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_availableToRead(client,
                                                   Eq(0),  // srcPublicationId
                                                   _,      // outAvailableToRead
                                                   _       // outStatus
                                                   ))
            .WillOnce(DoAll(SetArgPointee<2>(1), Return(ASDVGateway_StatusCode_OK)));

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(client,
                                                         Eq(0),  // srcPublicationId
                                                         _,      // destMessagesBuffer
                                                         _,      // destMessagesBufferMaxSize
                                                         _,      // outActualMessageCount
                                                         _       // outStatus
                                                         ))
            .WillOnce(DoAll(SetArrayArgument<2>(expected_message_bytes.begin(),
                                                expected_message_bytes.end()),
                            SetArgPointee<4>(1), Return(ASDVGateway_StatusCode_OK)));

    const auto result = sub_vhal_proxy.ReadMessages(kPropertyId3, kAreaId);

    // Assert: The call to read obtains the expected written message.
    if (result.has_value()) {
        auto values = result.value();
        for (auto& prop_value : values) {
            ALOGD("Vehicle prop value received: %s", prop_value.toString().c_str());
        }
    }

    EXPECT_TRUE(result.has_value());
    EXPECT_THAT(result.value()[0].value, raw_prop_value);
}

TEST_F(VhalProxyUnitTest, ReadMessagesFailsWhenBytesCanNotBeParsedBackIntoAMessage) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And a vhal proxy publisher is created.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0, /* messageSize */ 6,
                                            /* messageCount */ 8);
    setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName("", kPackageName,
                                                                     kServiceBundleName,
                                                                     kServiceUnitName);
    std::string pub_config_path = kDefaultConfigDir + "/RangeRemainingPublisherFloat";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // And that a message of type VehiclePropValue is written.
    setupSuccessfulCallForPublishMessages(/* publicationId */ 0);

    RawPropValues raw_prop_value{
            .stringValue = "sample string value",
    };
    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};
    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});
    EXPECT_THAT(write_errs.size(), 0);

    // And that a vhal proxy subscriber is created, expecting a float type.
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberFloat";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // Act: When a message with the wrong bytes (that is, bytes that can be parsed into something
    // but not with the expected shape) is read.
    std::vector<uint8_t> invalid_message_bytes = {0x0b, 0x0a, 0x01, 0x02, 0x03, 0x04,
                                                  0x05, 0x06, 0x07, 0x08, 0x09, 0x10};

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_availableToRead(client,
                                                   Eq(0),  // srcPublicationId
                                                   _,      // outAvailableToRead
                                                   _       // outStatus
                                                   ))
            .WillOnce(DoAll(SetArgPointee<2>(1), Return(ASDVGateway_StatusCode_OK)));

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(client,
                                                         Eq(0),  // srcPublicationId
                                                         _,      // destMessagesBuffer
                                                         _,      // destMessagesBufferMaxSize
                                                         _,      // outActualMessageCount
                                                         _       // outStatus
                                                         ))
            .WillOnce(DoAll(SetArrayArgument<2>(invalid_message_bytes.begin(),
                                                invalid_message_bytes.end()),
                            SetArgPointee<4>(1), Return(ASDVGateway_StatusCode_OK)));

    const auto result = sub_vhal_proxy.ReadMessages(kPropertyId3, kAreaId);

    // Assert: The call to read succeeds, but the numbers of messages is 0 as the message couldn't
    // be read.
    EXPECT_TRUE(result.has_value());
    EXPECT_THAT(result.value().size(), 0);
}

TEST_F(VhalProxyUnitTest, ReadMessagesFailsWhenBytesForAFloatMessageAreNotReceived) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And a vhal proxy publisher is created.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0, /* messageSize */ 6,
                                            /* messageCount */ 8);
    setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName("", kPackageName,
                                                                     kServiceBundleName,
                                                                     kServiceUnitName);
    std::string pub_config_path = kDefaultConfigDir + "/RangeRemainingPublisherFloat";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // And that a message of type VehiclePropValue is written.
    setupSuccessfulCallForPublishMessages(/* publicationId */ 0);

    RawPropValues raw_prop_value{
            .stringValue = "sample string value",
    };
    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};
    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});
    EXPECT_THAT(write_errs.size(), 0);

    // And that a vhal proxy subscriber is created.
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberFloat";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // Act: When a message with the wrong bytes is read.
    std::vector<uint8_t> expected_message_bytes = {0x81, 0x82, 0x83, 0x84, 0x85, 0x01};

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_availableToRead(client,
                                                   Eq(0),  // srcPublicationId
                                                   _,      // outAvailableToRead
                                                   _       // outStatus
                                                   ))
            .WillOnce(DoAll(SetArgPointee<2>(1), Return(ASDVGateway_StatusCode_OK)));

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(client,
                                                         Eq(0),  // srcPublicationId
                                                         _,      // destMessagesBuffer
                                                         _,      // destMessagesBufferMaxSize
                                                         _,      // outActualMessageCount
                                                         _       // outStatus
                                                         ))
            .WillOnce(DoAll(SetArrayArgument<2>(expected_message_bytes.begin(),
                                                expected_message_bytes.end()),
                            SetArgPointee<4>(1), Return(ASDVGateway_StatusCode_OK)));

    const auto result = sub_vhal_proxy.ReadMessages(kPropertyId3, kAreaId);

    // Assert: The call to read succeeds, but the numbers of messages is 0.
    EXPECT_TRUE(result.has_value());
    EXPECT_THAT(result.value().size(), 0);
}

TEST_F(VhalProxyUnitTest, ReadMessagesFailsWhenVarIntBytesInMessageAreWrong) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And a vhal proxy publisher is created.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0, /* messageSize */ 1,
                                            /* messageCount */ 8);
    setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName("", kPackageName,
                                                                     kServiceBundleName,
                                                                     kServiceUnitName);
    std::string pub_config_path =
            kDefaultConfigDir + "/InvalidJsonConfigurationWrongVarIntPublisher";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // And that a message of type VehiclePropValue is written.
    setupSuccessfulCallForPublishMessages(/* publicationId */ 0);

    RawPropValues raw_prop_value{
            .stringValue = "sample string value",
    };
    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};
    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});
    EXPECT_THAT(write_errs.size(), 0);

    // And that a vhal proxy subscriber is created.
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    std::string sub_config_path =
            kDefaultConfigDir + "/InvalidJsonConfigurationWrongVarIntSubscriber";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // Act: When a message with the wrong bytes is read (Varint can't be parsed from this).
    std::vector<uint8_t> expected_message_bytes = {0x80, 0x01};

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_availableToRead(client,
                                                   Eq(0),  // srcPublicationId
                                                   _,      // outAvailableToRead
                                                   _       // outStatus
                                                   ))
            .WillOnce(DoAll(SetArgPointee<2>(1), Return(ASDVGateway_StatusCode_OK)));

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(client,
                                                         Eq(0),  // srcPublicationId
                                                         _,      // destMessagesBuffer
                                                         _,      // destMessagesBufferMaxSize
                                                         _,      // outActualMessageCount
                                                         _       // outStatus
                                                         ))
            .WillOnce(DoAll(SetArrayArgument<2>(expected_message_bytes.begin(),
                                                expected_message_bytes.end()),
                            SetArgPointee<4>(1), Return(ASDVGateway_StatusCode_OK)));

    const auto result = sub_vhal_proxy.ReadMessages(kPropertyId3, kAreaId);

    // Assert: The call to read succeeds, but the numbers of messages is 0.
    EXPECT_TRUE(result.has_value());
    EXPECT_THAT(result.value().size(), 0);
}

TEST_F(VhalProxyUnitTest, ReadMessagesFailsWhenAvailableToReadFails) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And a vhal proxy publisher is created.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0, /* messageSize */ 6,
                                            /* messageCount */ 8);
    setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName("", kPackageName,
                                                                     kServiceBundleName,
                                                                     kServiceUnitName);
    std::string pub_config_path = kDefaultConfigDir + "/RangeRemainingPublisherFloat";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);
    const auto const_prop_value = 10.0f;

    // And that a message of type VehiclePropValue is written.
    setupSuccessfulCallForPublishMessages(/* publicationId */ 0);

    RawPropValues raw_prop_value{
            .floatValues = {const_prop_value},
    };
    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};
    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});
    EXPECT_THAT(write_errs.size(), 0);

    // And that a vhal proxy subscriber is created.
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberFloat";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // Act: When messages are read.
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_availableToRead(client,
                                                   Eq(0),  // srcPublicationId
                                                   _,      // outAvailableToRead
                                                   _       // outStatus
                                                   ))
            .WillOnce(DoAll(SetArgPointee<2>(0), Return(ASDVGateway_StatusCode_INTERNAL)));

    const auto result = sub_vhal_proxy.ReadMessages(kPropertyId3, kAreaId);

    // Assert: The call to read succeeds and the returned value reflects the error from
    // availableToRead. For this test, the default VehiclePropertyStatus::AVAILABLE value is the
    // expected one since it does not get adjusted when returned by VHAL proxy.
    EXPECT_TRUE(result.has_value());
    EXPECT_THAT(result.value()[0].status, VehiclePropertyStatus::AVAILABLE);
}

TEST_F(VhalProxyUnitTest, ReadMessagesFailsWhenReadAvailableMessagesFails) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And a vhal proxy publisher is created.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0, /* messageSize */ 6,
                                            /* messageCount */ 8);
    setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName("", kPackageName,
                                                                     kServiceBundleName,
                                                                     kServiceUnitName);
    std::string pub_config_path = kDefaultConfigDir + "/RangeRemainingPublisherFloat";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);
    const auto const_prop_value = 10.0f;

    // And that a message of type VehiclePropValue is written.
    setupSuccessfulCallForPublishMessages(/* publicationId */ 0);

    RawPropValues raw_prop_value{
            .floatValues = {const_prop_value},
    };
    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};
    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});
    EXPECT_THAT(write_errs.size(), 0);

    // And that a vhal proxy subscriber is created.
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberFloat";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // Act: When messages are read.
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_availableToRead(client,
                                                   Eq(0),  // srcPublicationId
                                                   _,      // outAvailableToRead
                                                   _       // outStatus
                                                   ))
            .WillOnce(DoAll(SetArgPointee<2>(1), Return(ASDVGateway_StatusCode_OK)));

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(client,
                                                         Eq(0),  // srcPublicationId
                                                         _,      // destMessagesBuffer
                                                         _,      // destMessagesBufferMaxSize
                                                         _,      // outActualMessageCount
                                                         _       // outStatus
                                                         ))
            .WillOnce(Return(ASDVGateway_StatusCode_INTERNAL));

    const auto result = sub_vhal_proxy.ReadMessages(kPropertyId3, kAreaId);

    // Assert: The call to read fails with the internal error reported by ReadAvailableMessages.
    EXPECT_FALSE(result.has_value());
    EXPECT_THAT(result.error().code(), StatusCode::INTERNAL_ERROR);
}

TEST_F(VhalProxyUnitTest, SubscribeFailsWhenNullCallbackIsProvided) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And a vhal proxy publisher is created.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0, /* messageSize */ 6,
                                            /* messageCount */ 8);
    setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName("", kPackageName,
                                                                     kServiceBundleName,
                                                                     kServiceUnitName);
    std::string pub_config_path = kDefaultConfigDir + "/RangeRemainingPublisherFloat";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);
    const auto const_prop_value = 10.0f;

    // And that messages are written.
    setupSuccessfulCallForPublishMessages(/* publicationId */ 0);

    RawPropValues raw_prop_value{
            .floatValues = {const_prop_value},
    };
    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};
    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});
    EXPECT_THAT(write_errs.size(), 0);

    // And that a vhal proxy subscriber is created.
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberFloat";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // Act: When the subscriber tries to subscribe with a null callback.
    PropertyChangeCallback property_change_callback = nullptr;
    const auto result = sub_vhal_proxy.Subscribe(property_change_callback);

    // Assert: The call fails with the correct error message.
    EXPECT_FALSE(result.has_value());
    EXPECT_THAT(result.error().message(), testing::Eq("Callback cannot be nullptr!: INVALID_ARG"));
}

TEST_F(VhalProxyUnitTest, SubscribeSucceedsWhenAValidCallbackIsPassed) {
    // Helper to store the notification callback passed to the C-API.
    // This allows the test to later trigger the stored callback.
    std::map<int, std::unique_ptr<SubscriptionCallback>> captured_callbacks;

    // Arrange: Given that an SDV Gateway client is provided
    // And a vhal proxy publisher is created.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0, /* messageSize */ 6,
                                            /* messageCount */ 8);
    setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName("", kPackageName,
                                                                     kServiceBundleName,
                                                                     kServiceUnitName);
    std::string pub_config_path = kDefaultConfigDir + "/RangeRemainingPublisherFloat";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // And that a message of type VehiclePropValue is written.
    setupSuccessfulCallForPublishMessages(/* publicationId */ 0);
    const auto const_prop_value = 10.0f;
    RawPropValues raw_prop_value{
            .floatValues = {const_prop_value},
    };
    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};
    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});
    EXPECT_THAT(write_errs.size(), 0);

    // And that a vhal proxy subscriber is created.
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberFloat";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    testing::MockFunction<void(int32_t, int32_t)> mock_property_change_callback;

    EXPECT_CALL(mock_property_change_callback, Call(kPropertyId3, kAreaId)).Times(1);

    // Act: When the subscriber tries to sign up for notifications.
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_setNotificationCallbackForPublicationId(
                        client,
                        /* publicationId */ Eq(0),
                        /* notificationCallback */ _,
                        /* notificationCallbackUserData*/ _,
                        /* outStatus */ _))
            .WillOnce(testing::Invoke(
                    [&captured_callbacks](const ASDVGateway_Client*, int32_t publication_id,
                                          ASDVGateway_SubscriptionNotificationCallback,
                                          void* callback_user_data,
                                          ASDVGateway_Status_t* status_out) {
                        // Capture the callback and put it in the map.
                        auto callback_ptr =
                                reinterpret_cast<SubscriptionCallback*>(callback_user_data);

                        if (callback_ptr) {
                            captured_callbacks[publication_id] =
                                    std::make_unique<SubscriptionCallback>(
                                            std::move(*callback_ptr));
                        }

                        // Mark the call as successful from the gateway client.
                        if (status_out) {
                            status_out->statusCode = ASDVGateway_StatusCode_OK;
                        }

                        // Return successful status from the call.
                        return ASDVGateway_StatusCode_OK;
                    }));

    const auto result = sub_vhal_proxy.Subscribe([&](int32_t prop_id, int32_t area_id) {
        ALOGD("Callback for prop_id %d and area_id %d", prop_id, area_id);
        mock_property_change_callback.Call(prop_id, area_id);
    });

    ASDVGateway_SubscriptionNotificationData_t data_notification;
    data_notification.notificationType = ASDVGateway_SubscriptionNotificationType_DataAvailable;

    // Assert: The call succeeds and the stored callbacks don't crash when executed.
    EXPECT_TRUE(result.has_value());
    // Each captured callback executes property_change_callback_, which is the 2-param lambda
    // function passed to Subscribe.
    for (auto const& [pub_id, captured_cb_ptr] : captured_callbacks) {
        ASSERT_TRUE(captured_cb_ptr != nullptr);
        (*captured_cb_ptr)(data_notification);
    }
}

TEST_F(VhalProxyUnitTest, UnsubscribeSucceedsWhenSubscriptionsHaveBeenSet) {
    // Helper to store the notification callback passed to the C-API.
    // This allows the test to later trigger the stored callback.
    std::map<int, std::unique_ptr<SubscriptionCallback>> captured_callbacks;

    // Arrange: Given that an SDV Gateway client is provided
    // And a vhal proxy publisher is created.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0, /* messageSize */ 6,
                                            /* messageCount */ 8);
    setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName("", kPackageName,
                                                                     kServiceBundleName,
                                                                     kServiceUnitName);
    std::string pub_config_path = kDefaultConfigDir + "/RangeRemainingPublisherFloat";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // And that a message of type VehiclePropValue is written.
    setupSuccessfulCallForPublishMessages(/* publicationId */ 0);
    const auto const_prop_value = 10.0f;
    RawPropValues raw_prop_value{
            .floatValues = {const_prop_value},
    };
    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};
    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});
    EXPECT_THAT(write_errs.size(), 0);

    // And that a vhal proxy subscriber is created.
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberFloat";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    testing::MockFunction<void(int32_t, int32_t)> mock_property_change_callback;

    // And that a suscription has been set.
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_setNotificationCallbackForPublicationId(
                        client,
                        /* publicationId */ Eq(0),
                        /* notificationCallback */ _,
                        /* notificationCallbackUserData*/ _,
                        /* outStatus */ _))
            .WillOnce(testing::Invoke(
                    [&captured_callbacks](const ASDVGateway_Client*, int32_t publication_id,
                                          ASDVGateway_SubscriptionNotificationCallback,
                                          void* callback_user_data,
                                          ASDVGateway_Status_t* status_out) {
                        // Capture the callback and put it in the map.
                        auto callback_ptr =
                                reinterpret_cast<SubscriptionCallback*>(callback_user_data);

                        if (callback_ptr) {
                            captured_callbacks[publication_id] =
                                    std::make_unique<SubscriptionCallback>(
                                            std::move(*callback_ptr));
                        }

                        // Mark the call as successful from the gateway client.
                        if (status_out) {
                            status_out->statusCode = ASDVGateway_StatusCode_OK;
                        }

                        // Return successful status from the call.
                        return ASDVGateway_StatusCode_OK;
                    }));

    sub_vhal_proxy.Subscribe([&](int32_t prop_id, int32_t area_id) {
        ALOGD("Callback for prop_id %d and area_id %d", prop_id, area_id);
        mock_property_change_callback.Call(prop_id, area_id);
    });

    // Act: When Unsubscribe is called.
    EXPECT_CALL(
            *MockLibSdvgatewayClient::instance,
            ASDVGateway_Client_unregisterListenerForServiceUnitChangeByName(client,  // client
                                                                            _,  // listenerHandle
                                                                            _   // out status
                                                                            ))
            .WillOnce(DoAll(Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_unsubscribeFromPublication(client,  // client
                                                              Eq(0),   // publicationId
                                                              _        // out status
                                                              ))
            .WillOnce(DoAll(Return(ASDVGateway_StatusCode_OK)));
    const auto result = sub_vhal_proxy.Unsubscribe();

    // Assert: The call succeeds.
    EXPECT_TRUE(result.has_value());
}

TEST_F(VhalProxyUnitTest, ReadMessagesFailsWhenTheAreaIdIsUnknown) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And a vhal proxy publisher is created.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0, /* messageSize */ 6,
                                            /* messageCount */ 8);
    setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName("", kPackageName,
                                                                     kServiceBundleName,
                                                                     kServiceUnitName);
    std::string pub_config_path = kDefaultConfigDir + "/RangeRemainingPublisherFloat";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);
    const auto const_prop_value = 10.0f;

    // And that a message of type VehiclePropValue is written.
    setupSuccessfulCallForPublishMessages(/* publicationId */ 0);

    RawPropValues raw_prop_value{
            .floatValues = {const_prop_value},
    };
    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};
    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});
    EXPECT_THAT(write_errs.size(), 0);

    // And that a vhal proxy subscriber is created.
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberFloat";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // Act: When trying to read messages from an unknown area.
    const int32_t unknown_area_id = 4;
    auto result = sub_vhal_proxy.ReadMessages(kPropertyId3, unknown_area_id);

    // Assert: The call to read succeeds, but the property status is unavailable.
    EXPECT_TRUE(result.has_value());
    EXPECT_THAT(result.value()[0].status, VehiclePropertyStatus::UNAVAILABLE);
}

TEST_F(VhalProxyUnitTest, ReadMessagesFailsWhenThePropertyIdIsUnknown) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And a vhal proxy subscriber is created.
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);
    setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName("", kPackageName,
                                                                     kServiceBundleName,
                                                                     kServiceUnitName);

    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberFloat";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // Act: When trying to read messages from an unknown property id.
    const int32_t unknown_property_id = 99;
    const auto result = sub_vhal_proxy.ReadMessages(unknown_property_id, kAreaId);

    // Assert: The call to read succeeds, but the property status is unavailable.
    EXPECT_TRUE(result.has_value());
    EXPECT_THAT(result.value()[0].status, VehiclePropertyStatus::UNAVAILABLE);
}

TEST_F(VhalProxyUnitTest, HandleServiceUnitChangeCallbackSucceedsWhenRegisteredEventIsTriggered) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And that a notification callback for the publication is set.
    void* captured_subscription_user_data = nullptr;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_setNotificationCallbackForPublicationId(client, An<int32_t>(), _,
                                                                           _, _))
            .WillRepeatedly(DoAll(SaveArg<3>(&captured_subscription_user_data),
                                  Return(ASDVGateway_StatusCode_OK)));

    // And that a vhal proxy publisher is created and a message is written.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0, /* messageSize */ 6,
                                            /* messageCount */ 8);
    std::string pub_config_path = kDefaultConfigDir + "/RangeRemainingPublisherFloat";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);
    setupSuccessfulCallForPublishMessages(/* publicationId */ 0);

    RawPropValues raw_prop_value{
            .floatValues = {10.0f},
    };
    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};
    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});
    EXPECT_THAT(write_errs.size(), 0);

    // And that a vhal proxy subscriber is created.
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    ASDVGateway_ServiceUnitChangeListenerCallback captured_listener_callback = nullptr;
    void* captured_user_data = nullptr;

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_registerListenerForServiceUnitChangeByName(
                        client,
                        testing::Pointee(
                                AllOf(Field(&ASDVGateway_UnitNameDiscoveryArgs_t::sdvVmName,
                                            StrEq("")),
                                      Field(&ASDVGateway_UnitNameDiscoveryArgs_t::packageName,
                                            StrEq(kPackageName)),
                                      Field(&ASDVGateway_UnitNameDiscoveryArgs_t::serviceBundleName,
                                            StrEq(kServiceBundleName)),
                                      Field(&ASDVGateway_UnitNameDiscoveryArgs_t::serviceUnitName,
                                            StrEq(kServiceUnitName)))),
                        _,          // ASDVGateway_ServiceUnitChangeListenerCallback
                        _,          // userData
                        NotNull(),  // outListenerHandle
                        _))
            .WillOnce(
                    DoAll(SaveArg<2>(&captured_listener_callback),  // Save the callback function
                          SaveArg<3>(&captured_user_data),  // Save the userData (CallbackContext*)
                          Return(ASDVGateway_StatusCode_OK)));

    // (help vhal to locate the correct service unit definition so as to provide notification to its
    // subscribers).
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(
                        client,
                        _,          // serviceUnitDefinition
                        NotNull(),  // outServiceUnitIdentifier
                        _))         // outStatus
            .WillOnce(DoAll(SetArgPointee<2>(kServiceUnitIdentifier),
                            Return(ASDVGateway_StatusCode_OK)));

    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberFloat";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // Act: When the subscriber calls Subscribe() and passes a callback
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    testing::MockFunction<void(int32_t, int32_t)> mock_property_change_callback;

    EXPECT_CALL(mock_property_change_callback, Call(kPropertyId3, kAreaId)).Times(1);

    sub_vhal_proxy.Subscribe([&](int32_t prop_id, int32_t area_id) {
        ALOGD("Callback for prop_id %d and area_id %d", prop_id, area_id);
        mock_property_change_callback.Call(prop_id, area_id);
    });

    // And the registration event is triggered.
    static char service_unit_definition_placeholder[16];  // Opaque buffer to use for service
                                                          // definition.
    captured_listener_callback(ASDVGateway_ServiceUnitChangeEventType_REGISTERED,
                               reinterpret_cast<const ASDVGateway_ServiceUnitDefinition*>(
                                       &service_unit_definition_placeholder),
                               captured_user_data);

    // Assert: The callback specified in Subscribe is executed (as set by its assert).
    // (manually perform the call from the test)
    auto* internal_callback =
            reinterpret_cast<SubscriptionCallback*>(captured_subscription_user_data);

    ASDVGateway_SubscriptionNotificationData_t data_notification;
    data_notification.notificationType = ASDVGateway_SubscriptionNotificationType_DataAvailable;

    (*internal_callback)(data_notification);
}

TEST_F(VhalProxyUnitTest, HandleServiceUnitChangeCallbackSucceedsWhenUnregisteredEventIsTriggered) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And that a notification callback for the publication is set.
    void* captured_subscription_user_data = nullptr;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_setNotificationCallbackForPublicationId(client, An<int32_t>(), _,
                                                                           _, _))
            .WillRepeatedly(DoAll(SaveArg<3>(&captured_subscription_user_data),
                                  Return(ASDVGateway_StatusCode_OK)));

    // And that a vhal proxy publisher is created and a message is written.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0, /* messageSize */ 6,
                                            /* messageCount */ 8);
    std::string pub_config_path = kDefaultConfigDir + "/RangeRemainingPublisherFloat";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // And that a message of type VehiclePropValue is written.
    setupSuccessfulCallForPublishMessages(/* publicationId */ 0);

    RawPropValues raw_prop_value{
            .floatValues = {10.0f},
    };
    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};
    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});
    EXPECT_THAT(write_errs.size(), 0);

    // And that a vhal proxy subscriber is created.
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    ASDVGateway_ServiceUnitChangeListenerCallback captured_listener_callback = nullptr;
    void* captured_user_data = nullptr;  // This is for the ServiceUnitChange callback context

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_registerListenerForServiceUnitChangeByName(
                        client,
                        testing::Pointee(
                                AllOf(Field(&ASDVGateway_UnitNameDiscoveryArgs_t::sdvVmName,
                                            StrEq("")),
                                      Field(&ASDVGateway_UnitNameDiscoveryArgs_t::packageName,
                                            StrEq(kPackageName)),
                                      Field(&ASDVGateway_UnitNameDiscoveryArgs_t::serviceBundleName,
                                            StrEq(kServiceBundleName)),
                                      Field(&ASDVGateway_UnitNameDiscoveryArgs_t::serviceUnitName,
                                            StrEq(kServiceUnitName)))),
                        _,          // ASDVGateway_ServiceUnitChangeListenerCallback
                        _,          // userData
                        NotNull(),  // outListenerHandle
                        _))
            .WillOnce(
                    DoAll(SaveArg<2>(&captured_listener_callback),  // Save the callback function
                          SaveArg<3>(&captured_user_data),  // Save the userData (CallbackContext*)
                          Return(ASDVGateway_StatusCode_OK)));

    // (help vhal to locate the correct service unit definition so as to provide notification to its
    // subscribers).
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(
                        client,
                        _,          // serviceUnitDefinition
                        NotNull(),  // outServiceUnitIdentifier
                        _))         // outStatus
            .WillOnce(DoAll(SetArgPointee<2>(kServiceUnitIdentifier),
                            Return(ASDVGateway_StatusCode_OK)));

    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberFloat";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    testing::MockFunction<void(int32_t, int32_t)> mock_property_change_callback;

    EXPECT_CALL(mock_property_change_callback, Call(kPropertyId3, kAreaId)).Times(1);

    // Act: When the subscriber calls Subscribe().
    sub_vhal_proxy.Subscribe([&](int32_t prop_id, int32_t area_id) {
        ALOGD("Callback for prop_id %d and area_id %d", prop_id, area_id);
        mock_property_change_callback.Call(prop_id, area_id);
    });

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_unsubscribeFromPublication(client,  // client
                                                              Eq(0),   // publicationId
                                                              _        // out status
                                                              ))
            .WillOnce(DoAll(Return(ASDVGateway_StatusCode_OK)));

    static char service_unit_definition_placeholder[16];  // Opaque buffer to use for service
                                                          // definition.

    // And the unregistration event is triggered.
    captured_listener_callback(ASDVGateway_ServiceUnitChangeEventType_UNREGISTERED,
                               reinterpret_cast<const ASDVGateway_ServiceUnitDefinition*>(
                                       &service_unit_definition_placeholder),  // Use the dummy
                                                                               // buffer
                               captured_user_data);

    // Assert: The callback specified in Subscribe is executed (as set by its assert).
    // And as a consequence of the unregistration, the subscriber can no longer read
    // more messages from the publication.
    setupSuccessfulCallForPublishMessages(/* publicationId */ 0);
    RawPropValues raw_prop_value2{
            .floatValues = {10.0f},
    };
    VehiclePropValue vehicle_prop_value2{.areaId = kAreaId,
                                         .prop = kPropertyId3,
                                         .value = raw_prop_value2};
    const auto write_errs2 = pub_vhal_proxy.WriteMessages({vehicle_prop_value2});
    EXPECT_THAT(write_errs2.size(), 0);

    std::vector<uint8_t> expected_message_bytes = {0x05, 0x0d, 0x00, 0x00, 0x20, 0x41};

    const auto result = sub_vhal_proxy.ReadMessages(kPropertyId3, kAreaId);

    // (the call to read succeeds, but the property status is unavailable due to the
    // UNREGISTER event triggered above)
    EXPECT_TRUE(result.has_value());
    EXPECT_THAT(result.value()[0].status, VehiclePropertyStatus::UNAVAILABLE);
}

TEST_F(VhalProxyUnitTest, HandleServiceUnitChangeCallbackFailsWhenGetServiceUnitIdentifierFails) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And that a notification callback for the publication is set.
    void* captured_subscription_user_data = nullptr;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_setNotificationCallbackForPublicationId(client, An<int32_t>(), _,
                                                                           _, _))
            .WillRepeatedly(DoAll(SaveArg<3>(&captured_subscription_user_data),
                                  Return(ASDVGateway_StatusCode_OK)));

    // And that a vhal proxy publisher is created and a message is written.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0, /* messageSize */ 6,
                                            /* messageCount */ 8);
    std::string pub_config_path = kDefaultConfigDir + "/RangeRemainingPublisherFloat";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    setupSuccessfulCallForPublishMessages(/* publicationId */ 0);

    RawPropValues raw_prop_value{
            .floatValues = {10.0f},
    };
    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};
    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});
    EXPECT_THAT(write_errs.size(), 0);

    // And that a vhal proxy subscriber is created.
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    ASDVGateway_ServiceUnitChangeListenerCallback captured_listener_callback = nullptr;
    void* captured_user_data = nullptr;

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_registerListenerForServiceUnitChangeByName(
                        client,
                        testing::Pointee(
                                AllOf(Field(&ASDVGateway_UnitNameDiscoveryArgs_t::sdvVmName,
                                            StrEq("")),
                                      Field(&ASDVGateway_UnitNameDiscoveryArgs_t::packageName,
                                            StrEq(kPackageName)),
                                      Field(&ASDVGateway_UnitNameDiscoveryArgs_t::serviceBundleName,
                                            StrEq(kServiceBundleName)),
                                      Field(&ASDVGateway_UnitNameDiscoveryArgs_t::serviceUnitName,
                                            StrEq(kServiceUnitName)))),
                        _,          // ASDVGateway_ServiceUnitChangeListenerCallback
                        _,          // userData
                        NotNull(),  // outListenerHandle
                        _))
            .WillOnce(
                    DoAll(SaveArg<2>(&captured_listener_callback),  // Save the callback function
                          SaveArg<3>(&captured_user_data),  // Save the userData (CallbackContext*)
                          Return(ASDVGateway_StatusCode_OK)));

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(
                        client,
                        _,          // serviceUnitDefinition
                        NotNull(),  // outServiceUnitIdentifier
                        _))         // outStatus
            .WillOnce(DoAll(Return(ASDVGateway_StatusCode_INTERNAL)));

    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberFloat";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // Act: When the subscriber calls Subscribe() and getServiceUnitIdentifier is set to fail.
    testing::MockFunction<void(int32_t, int32_t)> mock_property_change_callback;

    EXPECT_CALL(mock_property_change_callback, Call(kPropertyId3, kAreaId)).Times(1);

    sub_vhal_proxy.Subscribe([&](int32_t prop_id, int32_t area_id) {
        ALOGD("Callback for prop_id %d and area_id %d", prop_id, area_id);
        mock_property_change_callback.Call(prop_id, area_id);
    });

    // And the registration event is triggered.
    static char service_unit_definition_placeholder[16];  // Opaque buffer to use for service
                                                          // definition.
    captured_listener_callback(ASDVGateway_ServiceUnitChangeEventType_REGISTERED,
                               reinterpret_cast<const ASDVGateway_ServiceUnitDefinition*>(
                                       &service_unit_definition_placeholder),
                               captured_user_data);

    // Assert: The callback specified in Subscribe is executed (as set by its assert).
    // (manually perform the call from the test)
    auto* internal_callback =
            reinterpret_cast<SubscriptionCallback*>(captured_subscription_user_data);

    ASDVGateway_SubscriptionNotificationData_t data_notification;
    data_notification.notificationType = ASDVGateway_SubscriptionNotificationType_DataAvailable;

    (*internal_callback)(data_notification);

    // And the list of inactive subscribers is still empty (in the current implementation, if
    // getServiceUnitIdentifier fails, no effect is produced in the list of inactive subscribers).
    auto result = sub_vhal_proxy.ListInactiveSubscribers();
    EXPECT_TRUE(result.ok());

    auto service_units = result.value();
    EXPECT_THAT(service_units.size(), 0);
}

TEST_F(VhalProxyUnitTest,
       HandleServiceUnitChangeCallbackFailsWhenSubscribeToPublicationByNameFails) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And that a notification callback for the publication is set.
    void* captured_subscription_user_data = nullptr;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_setNotificationCallbackForPublicationId(client, An<int32_t>(), _,
                                                                           _, _))
            .WillRepeatedly(DoAll(SaveArg<3>(&captured_subscription_user_data),
                                  Return(ASDVGateway_StatusCode_OK)));

    // And that a vhal proxy publisher is created and a message is written.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0, /* messageSize */ 6,
                                            /* messageCount */ 8);
    std::string pub_config_path = kDefaultConfigDir + "/RangeRemainingPublisherFloat";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    setupSuccessfulCallForPublishMessages(/* publicationId */ 0);

    RawPropValues raw_prop_value{
            .floatValues = {10.0f},
    };
    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};
    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});
    EXPECT_THAT(write_errs.size(), 0);

    // And that a vhal proxy subscriber is created.
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    ASDVGateway_ServiceUnitChangeListenerCallback captured_listener_callback = nullptr;
    void* captured_user_data = nullptr;

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_registerListenerForServiceUnitChangeByName(
                        client,
                        testing::Pointee(
                                AllOf(Field(&ASDVGateway_UnitNameDiscoveryArgs_t::sdvVmName,
                                            StrEq("")),
                                      Field(&ASDVGateway_UnitNameDiscoveryArgs_t::packageName,
                                            StrEq(kPackageName)),
                                      Field(&ASDVGateway_UnitNameDiscoveryArgs_t::serviceBundleName,
                                            StrEq(kServiceBundleName)),
                                      Field(&ASDVGateway_UnitNameDiscoveryArgs_t::serviceUnitName,
                                            StrEq(kServiceUnitName)))),
                        _,          // ASDVGateway_ServiceUnitChangeListenerCallback
                        _,          // userData
                        NotNull(),  // outListenerHandle
                        _))
            .WillOnce(
                    DoAll(SaveArg<2>(&captured_listener_callback),  // Save the callback function
                          SaveArg<3>(&captured_user_data),  // Save the userData (CallbackContext*)
                          Return(ASDVGateway_StatusCode_OK)));

    // (help vhal to locate the correct service unit definition so as to provide notification to its
    // subscribers).
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(
                        client,
                        _,          // serviceUnitDefinition
                        NotNull(),  // outServiceUnitIdentifier
                        _))         // outStatus
            .WillOnce(DoAll(SetArgPointee<2>(kServiceUnitIdentifier),
                            Return(ASDVGateway_StatusCode_OK)));

    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberFloat";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // Act: When the subscriber calls Subscribe() and passes a callback
    setupFailedCallsForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                              kServiceUnitName);

    testing::MockFunction<void(int32_t, int32_t)> mock_property_change_callback;

    EXPECT_CALL(mock_property_change_callback, Call(kPropertyId3, kAreaId)).Times(1);

    sub_vhal_proxy.Subscribe([&](int32_t prop_id, int32_t area_id) {
        ALOGD("Callback for prop_id %d and area_id %d", prop_id, area_id);
        mock_property_change_callback.Call(prop_id, area_id);
    });

    // And the registration event is triggered.
    static char service_unit_definition_placeholder[16];  // Opaque buffer to use for service
                                                          // definition.
    captured_listener_callback(ASDVGateway_ServiceUnitChangeEventType_REGISTERED,
                               reinterpret_cast<const ASDVGateway_ServiceUnitDefinition*>(
                                       &service_unit_definition_placeholder),
                               captured_user_data);

    // Assert: The callback specified in Subscribe is executed (as set by its assert).
    // (manually perform the call from the test)
    auto* internal_callback =
            reinterpret_cast<SubscriptionCallback*>(captured_subscription_user_data);

    ASDVGateway_SubscriptionNotificationData_t data_notification;
    data_notification.notificationType = ASDVGateway_SubscriptionNotificationType_DataAvailable;

    (*internal_callback)(data_notification);

    // And since ASDVGateway_Client_subscribeToPublicationByName returned an error, the list of
    // inactive subscribers should contain one element.
    auto result = sub_vhal_proxy.ListInactiveSubscribers();
    EXPECT_TRUE(result.ok());

    auto service_units = result.value();
    EXPECT_THAT(service_units.size(), 1);
}

TEST_F(VhalProxyUnitTest,
       HandleServiceUnitChangeCallbackNotCalledWhenRegisterListenerForServiceUnitChangeByNameFails) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And that a notification callback for the publication is set.
    void* captured_subscription_user_data = nullptr;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_setNotificationCallbackForPublicationId(client, An<int32_t>(), _,
                                                                           _, _))
            .WillRepeatedly(DoAll(SaveArg<3>(&captured_subscription_user_data),
                                  Return(ASDVGateway_StatusCode_OK)));

    // And that the call to ASDVGateway_Client_registerListenerForServiceUnitChangeByName is set to
    // fail.
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);
    ASDVGateway_ServiceUnitChangeListenerCallback captured_listener_callback = nullptr;
    void* captured_user_data = nullptr;

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_registerListenerForServiceUnitChangeByName(
                        client,
                        testing::Pointee(
                                AllOf(Field(&ASDVGateway_UnitNameDiscoveryArgs_t::sdvVmName,
                                            StrEq("")),
                                      Field(&ASDVGateway_UnitNameDiscoveryArgs_t::packageName,
                                            StrEq(kPackageName)),
                                      Field(&ASDVGateway_UnitNameDiscoveryArgs_t::serviceBundleName,
                                            StrEq(kServiceBundleName)),
                                      Field(&ASDVGateway_UnitNameDiscoveryArgs_t::serviceUnitName,
                                            StrEq(kServiceUnitName)))),
                        _,          // ASDVGateway_ServiceUnitChangeListenerCallback
                        _,          // userData
                        NotNull(),  // outListenerHandle
                        _))
            .WillOnce(
                    DoAll(SaveArg<2>(&captured_listener_callback),  // Save the callback function
                          SaveArg<3>(&captured_user_data),  // Save the userData (CallbackContext*)
                          SetArgPointee<5>(ASDVGateway_Status_t{ASDVGateway_StatusCode_INTERNAL}),
                          Return(ASDVGateway_StatusCode_INTERNAL)));

    // Act: When a vhal proxy subscriber is created.
    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberFloat";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // Assert: Since the call to HandleServiceUnitChangeCallback failed, the test should not attempt
    // to execute the callback as it will crash here. Instead, we check for the effects of the whole
    // subscriber creation indirectly, in this case by looking at the result of
    // ListInactiveSubscribers. Furthermore, verifying for the code dying here via ASSERT_DEATH
    // conflicts with policies in CI/CD.
    auto result = sub_vhal_proxy.ListInactiveSubscribers();
    EXPECT_TRUE(result.ok());

    auto service_units = result.value();
    EXPECT_THAT(service_units.size(), 0);
}

TEST_F(VhalProxyUnitTest, HandleServiceUnitChangeCallbackFailsWhenANullClientIsProvided) {
    // Arrange: Given that a subscriber is created with a null client.
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_registerListenerForServiceUnitChangeByName(
                        NULL,
                        testing::Pointee(
                                AllOf(Field(&ASDVGateway_UnitNameDiscoveryArgs_t::sdvVmName,
                                            StrEq(kSdvVmName)),
                                      Field(&ASDVGateway_UnitNameDiscoveryArgs_t::packageName,
                                            StrEq(kPackageName)),
                                      Field(&ASDVGateway_UnitNameDiscoveryArgs_t::serviceBundleName,
                                            StrEq(kServiceBundleName)),
                                      Field(&ASDVGateway_UnitNameDiscoveryArgs_t::serviceUnitName,
                                            StrEq(kServiceUnitName)))),
                        _,          // ASDVGateway_ServiceUnitChangeListenerCallback
                        _,          // userData
                        NotNull(),  // outListenerHandle
                        _           // outStatus
                        ))
            .WillOnce(DoAll(Return(ASDVGateway_StatusCode_OK)));

    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberFloat";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                nullptr);

    // Act: When messages are read.
    const auto result = sub_vhal_proxy.ReadMessages(kPropertyId3, kAreaId);

    // Assert: The message that is read has unavailable status.
    EXPECT_TRUE(result.has_value());
    EXPECT_THAT(result.value()[0].status, VehiclePropertyStatus::UNAVAILABLE);
}

TEST_F(VhalProxyUnitTest, ReadMessagesSucceedsWhenReadingAFloatRepeatedMessage) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And a vhal proxy publisher is created.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0, /* messageSize */ 6,
                                            /* messageCount */ 8);
    setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName("", kPackageName,
                                                                     kServiceBundleName,
                                                                     kServiceUnitName);
    std::string pub_config_path = kDefaultConfigDir + "/RangeRemainingPublisherFloatRepeated";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // And that a message of type VehiclePropValue is written.
    setupSuccessfulCallForPublishMessages(/* publicationId */ 0);

    const auto const_prop_value = 10.0f;
    RawPropValues raw_prop_value{
            .floatValues = {const_prop_value},
    };
    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};
    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});
    EXPECT_THAT(write_errs.size(), 0);

    // And that a vhal proxy subscriber is created.
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberFloatRepeated";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    std::vector<uint8_t> expected_message_bytes = {0x05, 0x0d, 0x00, 0x00, 0x20, 0x41};

    // Act: When messages are read.
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_availableToRead(client,
                                                   Eq(0),  // srcPublicationId
                                                   _,      // outAvailableToRead
                                                   _       // outStatus
                                                   ))
            .WillOnce(DoAll(SetArgPointee<2>(1), Return(ASDVGateway_StatusCode_OK)));

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(client,
                                                         Eq(0),  // srcPublicationId
                                                         _,      // destMessagesBuffer
                                                         _,      // destMessagesBufferMaxSize
                                                         _,      // outActualMessageCount
                                                         _       // outStatus
                                                         ))
            .WillOnce(DoAll(SetArrayArgument<2>(expected_message_bytes.begin(),
                                                expected_message_bytes.end()),
                            SetArgPointee<4>(1), Return(ASDVGateway_StatusCode_OK)));

    const auto result = sub_vhal_proxy.ReadMessages(kPropertyId3, kAreaId);

    // Assert: The call to read obtains the expected written message
    if (result.has_value()) {
        auto values = result.value();
        for (auto& prop_value : values) {
            ALOGD("Vehicle prop value received: %s", prop_value.toString().c_str());
        }
    }

    EXPECT_TRUE(result.has_value());
    EXPECT_THAT(result.value()[0].value, raw_prop_value);
}

TEST_F(VhalProxyUnitTest, ReadMessagesSucceedsWhenReadingAnInt32RepeatedMessage) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And a vhal proxy publisher is created.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0,
                                            /* messageSize */ 3,
                                            /* messageCount */ 8);
    setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName("", kPackageName,
                                                                     kServiceBundleName,
                                                                     kServiceUnitName);
    std::string pub_config_path = kDefaultConfigDir + "/RangeRemainingPublisherInt32Repeated";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // And that a message of type VehiclePropValue is written, which includes an int32 field.
    setupSuccessfulCallForPublishMessages(/* publicationId */ 0);

    RawPropValues raw_prop_value{
            .int32Values = {5},
    };

    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};
    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});

    EXPECT_THAT(write_errs.size(), 0);

    // And that a vhal proxy subscriber is created.
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberInt32Repeated";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    std::vector<uint8_t> expected_message_bytes = {0x02, 0x08, 0x05};

    // Act: When messages are read.
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_availableToRead(client,
                                                   Eq(0),  // srcPublicationId
                                                   _,      // outAvailableToRead
                                                   _       // outStatus
                                                   ))
            .WillOnce(DoAll(SetArgPointee<2>(1), Return(ASDVGateway_StatusCode_OK)));

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(client,
                                                         Eq(0),  // srcPublicationId
                                                         _,      // destMessagesBuffer
                                                         _,      // destMessagesBufferMaxSize
                                                         _,      // outActualMessageCount
                                                         _       // outStatus
                                                         ))
            .WillOnce(DoAll(SetArrayArgument<2>(expected_message_bytes.begin(),
                                                expected_message_bytes.end()),
                            SetArgPointee<4>(1), Return(ASDVGateway_StatusCode_OK)));

    const auto result = sub_vhal_proxy.ReadMessages(kPropertyId3, kAreaId);

    // Assert: The call to read obtains the expected written message.
    if (result.has_value()) {
        auto values = result.value();
        for (auto& prop_value : values) {
            ALOGD("Vehicle prop value received: %s", prop_value.toString().c_str());
        }
    }

    EXPECT_TRUE(result.has_value());
    EXPECT_THAT(result.value()[0].value, raw_prop_value);
}

TEST_F(VhalProxyUnitTest, ReadMessagesSucceedsWhenReadingAnInt64RepeatedMessage) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And a vhal proxy publisher is created.
    setupSuccessfulCallForCreatePublication(kServiceUnitName,
                                            /* publicationId */ 0,
                                            /* messageSize */ 3,
                                            /* messageCount */ 8);
    setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName("", kPackageName,
                                                                     kServiceBundleName,
                                                                     kServiceUnitName);
    std::string pub_config_path = kDefaultConfigDir + "/RangeRemainingPublisherInt64Repeated";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // And that a message of type VehiclePropValue is written, which includes an int64 field.
    setupSuccessfulCallForPublishMessages(/* publicationId */ 0);

    RawPropValues raw_prop_value{
            .int64Values = {64LL},
    };

    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId3,
                                        .value = raw_prop_value};
    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});

    EXPECT_THAT(write_errs.size(), 0);

    // And that a vhal proxy subscriber is created.
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberInt64Repeated";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    std::vector<uint8_t> expected_message_bytes = {0x02, 0x08, 0x40};

    // Act: When messages are read.
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_availableToRead(client,
                                                   Eq(0),  // srcPublicationId
                                                   _,      // outAvailableToRead
                                                   _       // outStatus
                                                   ))
            .WillOnce(DoAll(SetArgPointee<2>(1), Return(ASDVGateway_StatusCode_OK)));

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(client,
                                                         Eq(0),  // srcPublicationId
                                                         _,      // destMessagesBuffer
                                                         _,      // destMessagesBufferMaxSize
                                                         _,      // outActualMessageCount
                                                         _       // outStatus
                                                         ))
            .WillOnce(DoAll(SetArrayArgument<2>(expected_message_bytes.begin(),
                                                expected_message_bytes.end()),
                            SetArgPointee<4>(1), Return(ASDVGateway_StatusCode_OK)));

    const auto result = sub_vhal_proxy.ReadMessages(kPropertyId3, kAreaId);

    // Assert: The call to read obtains the expected written message.
    if (result.has_value()) {
        auto values = result.value();
        for (auto& prop_value : values) {
            ALOGD("Vehicle prop value received: %s", prop_value.toString().c_str());
        }
    }

    EXPECT_TRUE(result.has_value());
    EXPECT_THAT(result.value()[0].value, raw_prop_value);
}

TEST_F(VhalProxyUnitTest, ReadMessagesSucceedsWhenReadingAnUInt32Message) {
    // Given that a vhal proxy subscriber is created, and that it is configured for receiving
    // messages with UInt32 values.
    RawPropValues raw_prop_value{
            .int64Values = {64LL},
    };
    setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName("", kPackageName,
                                                                     kServiceBundleName,
                                                                     kServiceUnitName);
    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    std::string sub_config_path = kDefaultConfigDir + "/RangeRemainingSubscriberUInt32";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // Act: When messages are read.
    std::vector<uint8_t> expected_message_bytes = {0x02, 0x08, 0x40};
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_availableToRead(client,
                                                   Eq(0),  // srcPublicationId
                                                   _,      // outAvailableToRead
                                                   _       // outStatus
                                                   ))
            .WillOnce(DoAll(SetArgPointee<2>(1), Return(ASDVGateway_StatusCode_OK)));

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(client,
                                                         Eq(0),  // srcPublicationId
                                                         _,      // destMessagesBuffer
                                                         _,      // destMessagesBufferMaxSize
                                                         _,      // outActualMessageCount
                                                         _       // outStatus
                                                         ))
            .WillOnce(DoAll(SetArrayArgument<2>(expected_message_bytes.begin(),
                                                expected_message_bytes.end()),
                            SetArgPointee<4>(1), Return(ASDVGateway_StatusCode_OK)));

    const auto result = sub_vhal_proxy.ReadMessages(kPropertyId3, kAreaId);

    // Assert: The call to read obtains the expected written message, which includes UInt32 values.
    EXPECT_TRUE(result.has_value());
    EXPECT_THAT(result.value()[0].value, raw_prop_value);
}

TEST_F(VhalProxyUnitTest, ReadMessagesFailsWhenUsingAnUnknownFieldName) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And a vhal proxy subscriber is created with a mismatch in the FieldPath.
    setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName("", kPackageName,
                                                                     kServiceBundleName,
                                                                     kServiceUnitName);

    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    std::string sub_config_path =
            kDefaultConfigDir + "/InvalidJsonConfigurationMismatchedFieldPath";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    // Act: When messages are read.
    std::vector<uint8_t> expected_message_bytes = {0x05, 0x0d, 0x00, 0x00, 0x20, 0x41};

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_availableToRead(client,
                                                   Eq(0),  // srcPublicationId
                                                   _,      // outAvailableToRead
                                                   _       // outStatus
                                                   ))
            .WillOnce(DoAll(SetArgPointee<2>(1), Return(ASDVGateway_StatusCode_OK)));

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(client,
                                                         Eq(0),  // srcPublicationId
                                                         _,      // destMessagesBuffer
                                                         _,      // destMessagesBufferMaxSize
                                                         _,      // outActualMessageCount
                                                         _       // outStatus
                                                         ))
            .WillOnce(DoAll(SetArrayArgument<2>(expected_message_bytes.begin(),
                                                expected_message_bytes.end()),
                            SetArgPointee<4>(1), Return(ASDVGateway_StatusCode_OK)));

    const auto result = sub_vhal_proxy.ReadMessages(kPropertyId3, kAreaId);

    // Assert: The call to read obtains no messages.
    EXPECT_TRUE(result.has_value());
    EXPECT_THAT(result.value().size(), 0);
}

TEST_F(VhalProxyUnitTest, ReadMessagesFailsWhenReadingAnUnknownFieldType) {
    // Arrange: Given that an SDV Gateway client is provided.
    // And a vhal proxy subscriber that uses an unknown field type (enum) is created.
    RawPropValues raw_prop_value{
            .int64Values = {64LL},
    };
    setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName("", kPackageName,
                                                                     kServiceBundleName,
                                                                     kServiceUnitName);

    setupSuccessfulCallForSubscribeToPublication("", kPackageName, kServiceBundleName,
                                                 kServiceUnitName);

    std::string sub_config_path = kDefaultConfigDir + "/InvalidJsonConfigurationInvalidEnumType";
    android::sdv::vhal_proxy::VhalProxy sub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({sub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    std::vector<uint8_t> expected_message_bytes = {0x02, 0x08, 0x40};

    // Act: When messages are read.
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_availableToRead(client,
                                                   Eq(0),  // srcPublicationId
                                                   _,      // outAvailableToRead
                                                   _       // outStatus
                                                   ))
            .WillOnce(DoAll(SetArgPointee<2>(1), Return(ASDVGateway_StatusCode_OK)));

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(client,
                                                         Eq(0),  // srcPublicationId
                                                         _,      // destMessagesBuffer
                                                         _,      // destMessagesBufferMaxSize
                                                         _,      // outActualMessageCount
                                                         _       // outStatus
                                                         ))
            .WillOnce(DoAll(SetArrayArgument<2>(expected_message_bytes.begin(),
                                                expected_message_bytes.end()),
                            SetArgPointee<4>(1), Return(ASDVGateway_StatusCode_OK)));

    const auto result = sub_vhal_proxy.ReadMessages(kPropertyId3, kAreaId);

    // Assert: The call to read obtains no messages.
    EXPECT_TRUE(result.has_value());
    EXPECT_THAT(result.value().size(), 0);
}

}  // namespace android::sdv::vhal_proxy::test
