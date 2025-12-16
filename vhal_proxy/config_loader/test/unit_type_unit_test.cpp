// Copyright 2025 Google LLC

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