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

#include "unit_type.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

TEST(UnitTypeTest, FromStringFailsWhenStringIsNull) {
    std::string input_string = "";
    const auto result = UnitType::FromString(input_string);

    EXPECT_FALSE(result.has_value());
}

TEST(UnitTypeTest, FromStringFailsWhenServiceBundleNameIsEmpty) {
    std::string input_string = "empty.service_bundle.#RangeRemainingFloat";
    const auto result = UnitType::FromString(input_string);

    EXPECT_FALSE(result.has_value());
}

TEST(UnitTypeTest, FromStringFailsWhenATooLargeUnitTypeIsProvided) {
    std::string input_string = "a.too.long.package.name.is.provided.sdv.sample.vsidl.vhal_proxy_"
                               "integration.RangeRemainingPublisher#RangeRemainingFloat";
    const auto result = UnitType::FromString(input_string);

    EXPECT_FALSE(result.has_value());
}

TEST(UnitTypeTest, FromStringFailsWhenUnitTypeHasLessThanTwoDots) {
    std::string input_string = "vhal_proxy_integration.RangeRemainingPublisher#RangeRemainingFloat";
    const auto result = UnitType::FromString(input_string);

    EXPECT_FALSE(result.has_value());
}

TEST(UnitTypeTest, FromStringFailsWhenUnitTypeHasMoreThanOneHashSymbol) {
    std::string input_string =
            "sdv.sample.vhal_proxy_integration.RangeRemainingPublisher#RangeRemainingFloat#extra";
    const auto result = UnitType::FromString(input_string);

    EXPECT_FALSE(result.has_value());
}

TEST(UnitTypeTest, FromStringFailsWhenDotIsAfterHashSymbol) {
    std::string input_string = "sdv.sample.vsidl.vhal_proxy_integration.RangeRemainingPublisher#"
                               "RangeRemainingFloat.extra";
    const auto result = UnitType::FromString(input_string);

    EXPECT_FALSE(result.has_value());
}

TEST(UnitTypeTest, FromStringSucceedsWhenThereIsNoServiceBundle) {
    std::string input_string = "sdv.sample.vsidl.vhal_proxy_integration.TirePressure";
    const auto result = UnitType::FromString(input_string);

    EXPECT_TRUE(result.has_value());
}

TEST(UnitTypeTest, ToStringSucceedsWhenAUnitTypeCreatedWithFromStringIsUsed) {
    std::string input_string =
            "sdv.sample.vsidl.vhal_proxy_integration.RangeRemainingPublisher#RangeRemainingFloat";
    auto result = UnitType::FromString(input_string);

    EXPECT_TRUE(result.has_value());
    EXPECT_THAT(result.value().ToString(),
                "sdv.sample.vsidl.vhal_proxy_integration.RangeRemainingFloat");
}

TEST(UnitTypeTest, GettersSucceedWhenAUnitTypeIsCreatedViaFromString) {
    std::string input_string =
            "sdv.sample.vsidl.vhal_proxy_integration.RangeRemainingPublisher#RangeRemainingFloat";
    auto result = UnitType::FromString(input_string);

    EXPECT_TRUE(result.has_value());
    EXPECT_THAT(result.value().sdv_package_name(), "sdv.sample.vsidl.vhal_proxy_integration");
    EXPECT_THAT(result.value().service_bundle_name(), "");  // deprecated
    EXPECT_THAT(result.value().unit_type_name(), "RangeRemainingFloat");
}