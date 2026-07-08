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

#include "Conversion.h"
#include "ConversionMacros.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace android::sdv::gateway::client {
namespace test {

using aidl::google::sdv::identity::ServiceFqin;

class CopyCStrToStrStringTest : public ::testing::Test {
protected:
    void SetUp() override { outStringValue = "initial_value"; }

    std::string outStringValue;
};

TEST_F(CopyCStrToStrStringTest, FalseWhenSrcIsNull) {
    bool result = copyCStrToStr(nullptr, 5, outStringValue);

    ASSERT_FALSE(result);
    ASSERT_EQ(outStringValue, "initial_value");
}

TEST_F(CopyCStrToStrStringTest, FalseWhenSrcLengthExceedsMaxSize) {
    const char* src = "hello";
    size_t maxSize = 4;

    bool result = copyCStrToStr(src, maxSize, outStringValue);

    ASSERT_FALSE(result);
    ASSERT_EQ(outStringValue, "initial_value");
}

TEST_F(CopyCStrToStrStringTest, FalseWhenSrcLengthExceedsZeroMaxSize) {
    const char* src = "a";
    size_t maxSize = 0;

    bool result = copyCStrToStr(src, maxSize, outStringValue);

    ASSERT_FALSE(result);
    ASSERT_EQ(outStringValue, "initial_value");
}

TEST_F(CopyCStrToStrStringTest, FalseWhenEmptyStringAndZeroMaxSize) {
    const char* src = "";
    size_t maxSize = 0;

    bool result = copyCStrToStr(src, maxSize, outStringValue);

    ASSERT_FALSE(result);
}

TEST_F(CopyCStrToStrStringTest, TrueWhenEmptyStringAndOneMaxSize) {
    const char* src = "";
    size_t maxSize = 1;

    bool result = copyCStrToStr(src, maxSize, outStringValue);

    ASSERT_TRUE(result);
    ASSERT_EQ(outStringValue, "");
}

TEST_F(CopyCStrToStrStringTest, TrueWhenValidCopy) {
    const char* src = "test_string";
    size_t maxSize = 15;

    bool result = copyCStrToStr(src, maxSize, outStringValue);

    ASSERT_TRUE(result);
    ASSERT_EQ(outStringValue, "test_string");
}

TEST_F(CopyCStrToStrStringTest, FalseWhenNoNullTerminator) {
    char errorBuffer[256];
    ASDVGateway_Status_t status{};
    status.statusCode = ASDVGateway_StatusCode_OK;
    status.errorMessage = errorBuffer;
    status.maxErrorMessageSize = sizeof(errorBuffer);

    auto verifyFalseWhenNoNullTerminator = [&]() -> ASDVGateway_StatusCode_t {
        char src[] = {'a', 'b', 'c'};
        MY_CSTR_TO_STR(src, outStringValue, &status);
        return ASDVGateway_StatusCode_OK;
    };

    ASDVGateway_StatusCode_t result = verifyFalseWhenNoNullTerminator();

    ASSERT_EQ(result, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(errorBuffer, "src too long");
}

class CopyCStrToStrOptionalStringTest : public ::testing::Test {
protected:
    void SetUp() override { outOptionalValue = std::make_optional("initial_optional_value"); }

    std::optional<std::string> outOptionalValue;
};

TEST_F(CopyCStrToStrOptionalStringTest, FalseWhenSrcIsNullOptional) {
    bool result = copyCStrToStr(nullptr, 5, outOptionalValue);

    ASSERT_FALSE(result);
    ASSERT_TRUE(outOptionalValue.has_value());
    ASSERT_EQ(outOptionalValue, std::make_optional("initial_optional_value"));
}

TEST_F(CopyCStrToStrOptionalStringTest, FalseWhenSrcLengthExceedsMaxSizeOptional) {
    const char* src = "optional_test";
    size_t maxSize = 10;

    bool result = copyCStrToStr(src, maxSize, outOptionalValue);

    ASSERT_FALSE(result);
    ASSERT_TRUE(outOptionalValue.has_value());
    ASSERT_EQ(outOptionalValue, std::make_optional("initial_optional_value"));
}

TEST_F(CopyCStrToStrOptionalStringTest, FalseWhenSrcLengthExceedsZeroMaxSizeOptional) {
    const char* src = "x";
    size_t maxSize = 0;

    bool result = copyCStrToStr(src, maxSize, outOptionalValue);

    ASSERT_FALSE(result);
    ASSERT_TRUE(outOptionalValue.has_value());
    ASSERT_EQ(outOptionalValue, std::make_optional("initial_optional_value"));
}

TEST_F(CopyCStrToStrOptionalStringTest, TrueWhenEmptyStringOptional) {
    const char* src = "";
    size_t maxSize = 10;

    bool result = copyCStrToStr(src, maxSize, outOptionalValue);

    ASSERT_TRUE(result);
    ASSERT_FALSE(outOptionalValue.has_value());
}

TEST_F(CopyCStrToStrOptionalStringTest, FalseWhenEmptyStringAndZeroMaxSizeOptional) {
    const char* src = "";
    size_t maxSize = 0;

    bool result = copyCStrToStr(src, maxSize, outOptionalValue);

    ASSERT_FALSE(result);
}

TEST_F(CopyCStrToStrOptionalStringTest, TrueWhenEmptyStringAndOneMaxSizeOptional) {
    const char* src = "";
    size_t maxSize = 1;

    bool result = copyCStrToStr(src, maxSize, outOptionalValue);

    ASSERT_TRUE(result);
    ASSERT_EQ(outOptionalValue, std::nullopt);
}

TEST_F(CopyCStrToStrOptionalStringTest, TrueWhenValidCopyOptional) {
    const char* src = "another_string";
    size_t maxSize = 20;

    bool result = copyCStrToStr(src, maxSize, outOptionalValue);

    ASSERT_TRUE(result);
    ASSERT_TRUE(outOptionalValue.has_value());
    ASSERT_EQ(outOptionalValue.value(), "another_string");
}

TEST_F(CopyCStrToStrOptionalStringTest, FalseWhenNoNullTerminatorOptional) {
    char errorBuffer[256];
    ASDVGateway_Status_t status{};
    status.statusCode = ASDVGateway_StatusCode_OK;
    status.errorMessage = errorBuffer;
    status.maxErrorMessageSize = sizeof(errorBuffer);

    auto verifyFalseWhenNoNullTerminatorOptional = [&]() -> ASDVGateway_StatusCode_t {
        char src[] = {'a', 'b', 'c'};
        MY_CSTR_TO_STR(src, outOptionalValue, &status);
        return ASDVGateway_StatusCode_OK;
    };

    ASDVGateway_StatusCode_t result = verifyFalseWhenNoNullTerminatorOptional();

    ASSERT_EQ(result, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(errorBuffer, "src too long");
}

class ParseHostAndPortTest : public ::testing::Test {
protected:
    void SetUp() override {
        status.statusCode = ASDVGateway_StatusCode_OK;
        status.errorMessage = errorMessageBuffer;
        status.maxErrorMessageSize = sizeof(errorMessageBuffer);
        memset(&socketAddress, 0, sizeof(socketAddress));
    }

    ASDVGateway_Status_t status;
    char errorMessageBuffer[256];
    ASDVGateway_SocketAddress_t socketAddress;
};

TEST_F(ParseHostAndPortTest, SucceedsWithValidHostAndPort) {
    std::string hostAndPort = "192.168.1.1:8080";

    ASDVGateway_StatusCode_t result = parseHostAndPort(hostAndPort, &socketAddress, &status);

    ASSERT_EQ(result, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(socketAddress.host, "192.168.1.1");
    ASSERT_EQ(socketAddress.port, 8080);
}

TEST_F(ParseHostAndPortTest, FailsWhenNoColon) {
    std::string hostAndPort = "192.168.1.1";

    ASDVGateway_StatusCode_t result = parseHostAndPort(hostAndPort, &socketAddress, &status);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_STREQ(status.errorMessage, "Failed to parse host/port: 192.168.1.1");
}

TEST_F(ParseHostAndPortTest, FailsWhenColonAtStart) {
    std::string hostAndPort = ":8080";

    ASDVGateway_StatusCode_t result = parseHostAndPort(hostAndPort, &socketAddress, &status);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_STREQ(status.errorMessage, "Failed to parse host/port: :8080");
}

TEST_F(ParseHostAndPortTest, FailsWhenColonAtEnd) {
    std::string hostAndPort = "192.168.1.1:";

    ASDVGateway_StatusCode_t result = parseHostAndPort(hostAndPort, &socketAddress, &status);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_STREQ(status.errorMessage, "Failed to parse host/port: 192.168.1.1:");
}

TEST_F(ParseHostAndPortTest, FailsWhenHostTooLong) {
    std::string host(ASDVGATEWAY_HOST_MAX_SIZE_INCLUDING_NUL, 'a');
    std::string hostAndPort = host + ":8080";

    ASDVGateway_StatusCode_t result = parseHostAndPort(hostAndPort, &socketAddress, &status);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(status.errorMessage, "Host name too long");
}

TEST_F(ParseHostAndPortTest, FailsWhenPortInvalid) {
    std::string hostAndPort = "192.168.1.1:abc";

    ASDVGateway_StatusCode_t result = parseHostAndPort(hostAndPort, &socketAddress, &status);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_STREQ(status.errorMessage, "Failed to parse port number: 192.168.1.1:abc");
}

class CopyStrToCStrTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Reset status and buffer for each test
        status.statusCode = ASDVGateway_StatusCode_OK;
        status.errorMessage = errorMessageBuffer;
        status.maxErrorMessageSize = sizeof(errorMessageBuffer);
        // Initialize buffer with a known pattern to easily detect changes
        memset(buffer, 'Z', sizeof(buffer));
        buffer[sizeof(buffer) - 1] = '\0';  // Ensure it's null-terminated by default
    }

    ASDVGateway_Status_t status;
    // A reasonably sized buffer for testing.
    // Max FQIN size is 256, so a buffer of 300 should be sufficient for most tests.
    static const size_t MAX_TEST_BUFFER_SIZE = 300;
    char buffer[MAX_TEST_BUFFER_SIZE];
    char errorMessageBuffer[256];
};

TEST_F(CopyStrToCStrTest, ReturnsErrorWhenDestCStrIsNull) {
    const std::string src = "hello";

    ASDVGateway_StatusCode_t result = copyStrToCStr(src, nullptr, MAX_TEST_BUFFER_SIZE, &status);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(status.statusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_STREQ(status.errorMessage, "Null destination not allowed");
}

TEST_F(CopyStrToCStrTest, ReturnsErrorWhenDestCStrSizeIsZero) {
    const std::string src = "hello";

    ASDVGateway_StatusCode_t result = copyStrToCStr(src, buffer, 0, &status);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(status.statusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_STREQ(status.errorMessage, "Zero-sized destination not allowed");
    ASSERT_EQ(buffer[0], 'Z');
}

TEST_F(CopyStrToCStrTest, ReturnsErrorWhenDestBufferTooSmallExactFit) {
    const std::string src = "abcdefghij";
    size_t destSize = src.length();

    ASDVGateway_StatusCode_t result = copyStrToCStr(src, buffer, destSize, &status);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(status.statusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_STREQ(status.errorMessage, "Destination buffer too small");
    ASSERT_EQ(buffer[0], 'Z');
}

TEST_F(CopyStrToCStrTest, ReturnsErrorWhenDestBufferTooSmallByOne) {
    const std::string src = "aBcDeFg";
    size_t destSize = src.length();

    ASDVGateway_StatusCode_t result = copyStrToCStr(src, buffer, destSize, &status);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(status.statusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_STREQ(status.errorMessage, "Destination buffer too small");
    ASSERT_EQ(buffer[0], 'Z');
}

TEST_F(CopyStrToCStrTest, ReturnsErrorWhenDestBufferSignificantlyTooSmall) {
    const std::string src = "longstring_to_test_buffer_size";
    size_t destSize = 5;

    ASDVGateway_StatusCode_t result = copyStrToCStr(src, buffer, destSize, &status);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(status.statusCode, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_STREQ(status.errorMessage, "Destination buffer too small");
    ASSERT_EQ(buffer[0], 'Z');
}

class FillStatusIfFirstErrorTest : public ::testing::Test {};

TEST_F(FillStatusIfFirstErrorTest, DoNothingIfNotTheFirstError) {
    char errorMessageBuffer[32] = "test error message";
    ASDVGateway_Status_t status = {
            .statusCode = ASDVGateway_StatusCode_UNIMPLEMENTED,
            .errorMessage = errorMessageBuffer,
            .maxErrorMessageSize = sizeof(errorMessageBuffer),
    };

    auto result =
            fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL, "some other error", &status);

    ASSERT_EQ(result, ASDVGateway_StatusCode_UNIMPLEMENTED);
    ASSERT_STREQ(status.errorMessage, "test error message");
    ASSERT_EQ(status.statusCode, ASDVGateway_StatusCode_UNIMPLEMENTED);
}

struct ServiceFqinParseParams {
    std::string fqinString;
    ASDVGateway_StatusCode_t expectedCode;
    std::string expectedMessage;
    std::string name;

    // Constructor for cases expecting failure with a specific message
    ServiceFqinParseParams(std::string name, std::string fqin, ASDVGateway_StatusCode_t code,
                           std::string message) :
          fqinString(std::move(fqin)),
          expectedCode(code),
          expectedMessage(std::move(message)),
          name(name) {}
};

class ParseServiceFqinFromCStrParameterizedTest :
      public ::testing::TestWithParam<ServiceFqinParseParams> {
protected:
    void SetUp() override {
        status.statusCode = ASDVGateway_StatusCode_OK;
        status.errorMessage = errorMessageBuffer;
        status.maxErrorMessageSize = sizeof(errorMessageBuffer);
        aidlServiceFqin = {};
    }

    ASDVGateway_Status_t status;
    char errorMessageBuffer[512];
    aidl::google::sdv::identity::ServiceFqin aidlServiceFqin;
};

TEST_P(ParseServiceFqinFromCStrParameterizedTest, TestCases) {
    const ServiceFqinParseParams& param = GetParam();
    const char* fqinCStr = param.fqinString.c_str();
    size_t size = param.fqinString.length();

    ASDVGateway_StatusCode_t result =
            parseServiceFqinFromCStr(fqinCStr, size, &aidlServiceFqin, &status);

    ASSERT_EQ(result, param.expectedCode);
    ASSERT_EQ(status.statusCode, param.expectedCode);
    ASSERT_EQ(status.errorMessage, param.expectedMessage);
}

// Define the test data for the parameterized test
INSTANTIATE_TEST_SUITE_P(
        ParseServiceFqinTests, ParseServiceFqinFromCStrParameterizedTest,
        ::testing::Values(
                // outAidlServiceFqin is nullptr (can't be parameterized directly due to call
                // signature, keeping original structure for clarity if desired, but this is
                // conceptually a distinct test) Note: The nullptr for outAidlServiceFqin cannot be
                // tested within the current parameterized setup as it would require passing a
                // nullptr directly to the test function, which is not supported by TEST_P. It would
                // need a separate TEST_F. For the sake of demonstrating the parameterized approach,
                // this specific case is omitted from the parameter list, but remember it still
                // needs a dedicated test if not already present. I will re-add it as a separate
                // TEST_F below.

                ServiceFqinParseParams(
                        "StringTooLong",
                        std::string(ASDVGATEWAY_SERVICE_FQIN_NAME_MAX_SIZE_BYTES_INCLUDING_NUL,
                                    'a') +
                                ":a.b/c",
                        ASDVGateway_StatusCode_INVALID_ARGUMENT,
                        "serviceFqinSize is more than max size allowed"),
                ServiceFqinParseParams(
                        "NoColons", "vm.pkg.sub.svc/inst", ASDVGateway_StatusCode_INVALID_ARGUMENT,
                        "serviceFqin is malformed. It contains incorrect number of colons"),
                ServiceFqinParseParams(
                        "TwoColons", "vm:pkg:sub.svc/inst", ASDVGateway_StatusCode_INVALID_ARGUMENT,
                        "serviceFqin is malformed. It contains incorrect number of colons"),
                ServiceFqinParseParams("NoDots", "vm:pkg/inst",
                                       ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                       "serviceFqin is malformed. It contains less than 2 dots"),
                ServiceFqinParseParams("OnlyOneDot", "vm:pkg.svc/inst",
                                       ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                       "serviceFqin is malformed. It contains less than 2 dots"),
                ServiceFqinParseParams("NoSlashes", "vm:pkg.sub.svcinst",
                                       ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                       "serviceFqin is malformed. It contains incorrect number of "
                                       "forward slashes"),
                ServiceFqinParseParams("TwoSlashes", "vm:pkg.sub.svc/inst/extra",
                                       ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                       "serviceFqin is malformed. It contains incorrect number of "
                                       "forward slashes"),
                ServiceFqinParseParams("ColonAfterDot", "vm.pkg:sub.svc/inst",
                                       ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                       "serviceFqin is malformed. Colon can not come after dot"),
                ServiceFqinParseParams(
                        "DotAfterSlash", "vm:pkg/sub.svc.inst",
                        ASDVGateway_StatusCode_INVALID_ARGUMENT,
                        "serviceFqin is malformed. Last dot can not come after forward slash"),
                ServiceFqinParseParams("NoCharsAfterSlash", "vm:pkg.sub.svc/",
                                       ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                       "serviceFqin is malformed. Slash can not be the last char"),
                ServiceFqinParseParams("SdvVmNameTooLong",
                                       "abcdefghijabcdefghijabcdefghijab:pkg.sub.svc/inst",
                                       ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                       "serviceFqin is malformed. sdvVmName exceeds max size"),
                ServiceFqinParseParams(
                        "PackageNameTooLong",
                        "vm:"
                        "abcdefghijabcdefghijabcdefghijabcdefghijabcdefghijabcdefghijabcdefghijabcd"
                        "efghijabcdefghijabcdefghijabcdefghijabcdefghijabcdefgh.sub.svc/inst",
                        ASDVGateway_StatusCode_INVALID_ARGUMENT,
                        "serviceFqin is malformed. sdvPackageName exceeds max size"),
                ServiceFqinParseParams(
                        "ServiceBundleNameTooLong",
                        "vm:pkg.sub.abcdefghijabcdefghijabcdefghijabcdefghijabcdefgh/inst",
                        ASDVGateway_StatusCode_INVALID_ARGUMENT,
                        "serviceFqin is malformed. serviceBundleName exceeds max size"),
                ServiceFqinParseParams(
                        "ServiceInstancenameTooLong",
                        "vm:pkg.sub.svc/abcdefghijabcdefghijabcdefghijabcdefghijabcdefgh",
                        ASDVGateway_StatusCode_INVALID_ARGUMENT,
                        "serviceFqin is malformed. serviceInstanceNameSize exceeds max size")),
        [](const testing::TestParamInfo<ParseServiceFqinFromCStrParameterizedTest::ParamType>&
                   info) { return info.param.name; });

class ParseServiceFqinFromCStrTest : public ::testing::TestWithParam<ServiceFqinParseParams> {
protected:
    void SetUp() override {
        status.statusCode = ASDVGateway_StatusCode_OK;
        status.errorMessage = errorMessageBuffer;
        status.maxErrorMessageSize = sizeof(errorMessageBuffer);
        aidlServiceFqin = {};
    }

    ASDVGateway_Status_t status;
    char errorMessageBuffer[512];
    aidl::google::sdv::identity::ServiceFqin aidlServiceFqin;
};

TEST_F(ParseServiceFqinFromCStrTest, ReturnsErrorWhenInputIsNull) {
    ASDVGateway_StatusCode_t result =
            parseServiceFqinFromCStr(nullptr, 0, &aidlServiceFqin, &status);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(status.errorMessage, "serviceFqin is null ");
}

TEST_F(ParseServiceFqinFromCStrTest, ReturnsErrorWhenOutputIsNull) {
    const char* inputStr = "some:ran.dom.string/fqid";
    ASDVGateway_StatusCode_t result =
            parseServiceFqinFromCStr(inputStr, strlen(inputStr), nullptr, &status);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    ASSERT_STREQ(status.errorMessage, "outAidlServiceFqin is null ");
}

TEST(CharBufferToStringTest, TrueWhenValidNullTerminatedBuffer) {
    char buffer[] = "hello";
    std::string out;
    ASSERT_TRUE(charBufferToString(buffer, out));
    EXPECT_EQ(out, "hello");
}

TEST(CharBufferToStringTest, TrueWhenEmptyBuffer) {
    char buffer[] = "";
    std::string out;
    ASSERT_TRUE(charBufferToString(buffer, out));
    EXPECT_EQ(out, "");
}

TEST(CharBufferToStringTest, TrueWhenNullTerminatorInMiddle) {
    char buffer[] = {'a', 'b', '\0', 'c', 'd'};
    std::string out;
    ASSERT_TRUE(charBufferToString(buffer, out));
    EXPECT_EQ(out, "ab");
}

TEST(CharBufferToStringTest, FalseWhenNoNullTerminator) {
    char buffer[] = {'a', 'b', 'c'};
    std::string out;
    ASSERT_FALSE(charBufferToString(buffer, out));
}

TEST(StringViewToCharBufferTest, TrueWhenBufferIsLargeEnough) {
    char buffer[10];
    memset(buffer, 'Z', sizeof(buffer));
    std::string_view sv = "hello";
    ASSERT_TRUE(stringViewToCharBuffer(sv, buffer));
    EXPECT_STREQ(buffer, "hello");
    EXPECT_EQ(buffer[5], '\0');
}

TEST(StringViewToCharBufferTest, TrueWhenBufferIsExactlyLargeEnough) {
    char buffer[6];
    memset(buffer, 'Z', sizeof(buffer));
    std::string_view sv = "hello";
    ASSERT_TRUE(stringViewToCharBuffer(sv, buffer));
    EXPECT_STREQ(buffer, "hello");
    EXPECT_EQ(buffer[5], '\0');
}

TEST(StringViewToCharBufferTest, FalseWhenBufferIsTooSmallByOne) {
    char buffer[5];
    memset(buffer, 'Z', sizeof(buffer));
    std::string_view sv = "hello";
    ASSERT_FALSE(stringViewToCharBuffer(sv, buffer));
}

TEST(StringViewToCharBufferTest, FalseWhenBufferIsWayTooSmall) {
    char buffer[3];
    memset(buffer, 'Z', sizeof(buffer));
    std::string_view sv = "hello";
    ASSERT_FALSE(stringViewToCharBuffer(sv, buffer));
}

}  // namespace test
}  // namespace android::sdv::gateway::client
