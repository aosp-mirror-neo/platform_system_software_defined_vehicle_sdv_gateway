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
}  // namespace

namespace android::sdv::vhal_proxy::test {

TEST_F(VhalProxyUnitTest, ReadMessagesFailsWhenNoConfigurationPathIsProvided) {
    // Arrange: Given that an SDV Gateway client is provided and no configuration path is given.
    android::sdv::vhal_proxy::VhalProxy vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({}, kFqinStr, kForTesting, kIsDebug, client);

    // Act: When messages are read but no message has been written yet
    auto result = vhal_proxy.ReadMessages(kPropertyId2, kAreaId);

    // Assert: The status of message is UNAVAILABLE
    EXPECT_THAT(result.value()[0].status, VehiclePropertyStatus::UNAVAILABLE);
}

TEST_F(VhalProxyUnitTest, ReadMessagesFailsWhenConfigurationPathDoesNotExist) {
    // Arrange: Given that an SDV Gateway client is provided and a wrong configuration path is
    // given.
    android::sdv::vhal_proxy::VhalProxy vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({"invalid_config_path"}, kFqinStr, kForTesting,
                                                kIsDebug, client);

    // Act: When messages are read for an invalid vhal proxy client.
    auto result = vhal_proxy.ReadMessages(kPropertyId2, kAreaId);

    // Assert: The status of message is UNAVAILABLE.
    EXPECT_THAT(result.value()[0].status, VehiclePropertyStatus::UNAVAILABLE);
}

TEST_F(VhalProxyUnitTest, VhalProxyFailsWhenMalformedJsonConfigurationIsUsed) {
    // Arrange: Given that a malformed json file is provided for the publisher.
    std::string pub_config_path = kDefaultConfigDir + "/InvalidJsonConfigurationMalformedPublisher";
    android::sdv::vhal_proxy::VhalProxy pub_vhal_proxy =
            android::sdv::vhal_proxy::VhalProxy({pub_config_path}, kFqinStr, kForTesting, kIsDebug,
                                                client);

    RawPropValues raw_prop_value{
            .floatValues = {10.0f},
    };

    // Act: When trying to write a message.
    VehiclePropValue vehicle_prop_value{.areaId = kAreaId,
                                        .prop = kPropertyId1,
                                        .value = raw_prop_value};

    const auto write_errs = pub_vhal_proxy.WriteMessages({vehicle_prop_value});

    // Assert: The operation fails as no publisher has been registered due to JSON error when
    // calling the Vhal constructor.
    EXPECT_THAT(write_errs.size(), 1);
    EXPECT_THAT(write_errs[0].error().code(), StatusCode::INVALID_ARG);
}

}  // namespace android::sdv::vhal_proxy::test
