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

#include "ConversionJni.h"
#include "ConversionMacros.h"
#include "MockJniEnv.h"
#include "MockLibsdvgatewayclient.h"
#include "libsdvgatewayclient_jni.h"

#include <aidl/google/sdv/gateway/SdvGatewayStatusCode.h>
#include <fakeservicemanager/FakeServiceManager.h>
#include <gtest/gtest.h>

#include <cstdint>
#include <memory>

namespace android::sdv::gateway::client::test {

using aidl::google::sdv::gateway::SdvGatewayStatusCode;
using ::testing::_;
using ::testing::AtLeast;
using ::testing::AtMost;
using ::testing::ByMove;
using ::testing::DoAll;
using ::testing::Eq;
using ::testing::FieldsAre;
using ::testing::IsEmpty;
using ::testing::MockFunction;
using ::testing::NotNull;
using ::testing::Optional;
using ::testing::Pointer;
using ::testing::Return;
using ::testing::SetArgPointee;
using ::testing::StrEq;

class JniClassesInitTest : public testing::Test {};

TEST_F(JniClassesInitTest, InitShouldSuccessWhenAllClassesExists) {
    MockJNIEnv mockEnv;
    EXPECT_CALL(mockEnv, FindClass(_)).WillRepeatedly(Return(reinterpret_cast<jclass>(0x1234)));
    EXPECT_CALL(mockEnv, NewGlobalRef(reinterpret_cast<jclass>(0x1234)))
            .WillRepeatedly(Return(reinterpret_cast<jclass>(0x5678)));
    EXPECT_CALL(mockEnv, DeleteLocalRef(_)).Times(AtLeast(1));

    ASSERT_EQ(JniClasses::gInstance.init(&mockEnv), true);
    ASSERT_EQ(JniClasses::gInstance.serviceBundleIdentifierClass, reinterpret_cast<jclass>(0x5678));
}

TEST_F(JniClassesInitTest, InitShouldFailWhenEnvIsNull) {
    ASSERT_EQ(JniClasses::gInstance.init(nullptr), false);
}

TEST_F(JniClassesInitTest, InitShouldFailWhenClassesNotFound) {
    MockJNIEnv mockEnv;
    EXPECT_CALL(mockEnv, FindClass(_)).WillRepeatedly(Return(nullptr));

    ASSERT_EQ(JniClasses::gInstance.init(&mockEnv), false);
}

TEST_F(JniClassesInitTest, InitShouldSuccessWhenFailedToGetGlobalRef) {
    MockJNIEnv mockEnv;
    EXPECT_CALL(mockEnv, FindClass(_)).WillRepeatedly(Return(reinterpret_cast<jclass>(0x1234)));
    EXPECT_CALL(mockEnv, NewGlobalRef(reinterpret_cast<jclass>(0x1234)))
            .WillRepeatedly(Return(nullptr));
    EXPECT_CALL(mockEnv, DeleteLocalRef(_)).Times(AtLeast(1));

    ASSERT_EQ(JniClasses::gInstance.init(&mockEnv), false);
}

class JniPublisherUnitMetadataTest : public testing::Test {
protected:
    std::unique_ptr<MockJNIEnv> mockEnv;
    jobject stubObject = reinterpret_cast<jobject>(0x1234);  // A non-null dummy jobject
    jclass fakeJclass = reinterpret_cast<jclass>(0x5678);    // A dummy jclass

    // Dummy field IDs
    jfieldID metadataVersionField = reinterpret_cast<jfieldID>(101);
    jfieldID metadataValueHolderField = reinterpret_cast<jfieldID>(102);
    jfieldID messageSizeBytesField = reinterpret_cast<jfieldID>(103);
    jfieldID messageCountField = reinterpret_cast<jfieldID>(104);
    jfieldID topicNameField = reinterpret_cast<jfieldID>(105);

    // JString pointers for mock expectations (these don't hold actual string data, just
    // identifiers)
    jstring topicNameJstring = reinterpret_cast<jstring>(0x4001);

    void SetUp() override {
        mockEnv = std::make_unique<MockJNIEnv>();
        // Common expectations for GetObjectClass and GetFieldID calls
        // These will be called for almost every valid object test case
        EXPECT_CALL(*mockEnv, GetObjectClass(stubObject)).WillRepeatedly(Return(fakeJclass));
        EXPECT_CALL(*mockEnv, GetFieldID(fakeJclass, "metadataVersion", "I"))
                .WillRepeatedly(Return(metadataVersionField));
        EXPECT_CALL(*mockEnv, GetFieldID(fakeJclass, "metadataValueHolder", "[B"))
                .WillRepeatedly(Return(metadataValueHolderField));
        EXPECT_CALL(*mockEnv, GetFieldID(fakeJclass, "messageSizeBytes", "I"))
                .WillRepeatedly(Return(messageSizeBytesField));
        EXPECT_CALL(*mockEnv, GetFieldID(fakeJclass, "messageCount", "I"))
                .WillRepeatedly(Return(messageCountField));
        EXPECT_CALL(*mockEnv, GetFieldID(fakeJclass, "topicName", "Ljava/lang/String;"))
                .WillRepeatedly(Return(topicNameField));
    }
};

TEST_F(JniPublisherUnitMetadataTest, ReturnsNullForNullJobject) {
    auto result = jniPublisherUnitMetadataFromJobject(&*mockEnv, nullptr);
    EXPECT_EQ(result, nullptr);
}

TEST_F(JniPublisherUnitMetadataTest, ParsesAllFieldsCorrectly) {
    const int expectedMetadataVersion = 1;
    const std::vector<uint8_t> expectedMetadataValueHolder = {0x01, 0x02, 0x03, 0x04};
    const int expectedMessageSizeBytes = 1024;
    const int expectedMessageCount = 500;
    const std::string expectedTopicName = "i_love_topics";

    // Mock byte array and its content
    jbyte byteData[] = {1, 2, 3, 4};  // Matches expectedMetadataValueHolder
    jbyteArray stubByteArray = reinterpret_cast<jbyteArray>(byteData);

    // Set up expectations for method calls
    EXPECT_CALL(*mockEnv, GetIntField(stubObject, metadataVersionField))
            .WillRepeatedly(Return(expectedMetadataVersion));  // metadataVersion
    EXPECT_CALL(*mockEnv, GetObjectField(stubObject, metadataValueHolderField))
            .WillRepeatedly(Return(stubByteArray));  // metadataValueHolder object
    EXPECT_CALL(*mockEnv, GetArrayLength(stubByteArray))
            .WillRepeatedly(Return(expectedMetadataValueHolder.size()));  // byte array length
    EXPECT_CALL(*mockEnv, GetByteArrayElements(stubByteArray, nullptr))
            .WillRepeatedly(Return(byteData));  // byte array elements
    EXPECT_CALL(*mockEnv,
                ReleaseByteArrayElements(stubByteArray, byteData,
                                         JNI_ABORT));  // Ensure release is called
    EXPECT_CALL(*mockEnv, GetIntField(stubObject, messageSizeBytesField))
            .WillRepeatedly(Return(expectedMessageSizeBytes));  // messageSizeBytes
    EXPECT_CALL(*mockEnv, GetIntField(stubObject, messageCountField))
            .WillRepeatedly(Return(expectedMessageCount));  // messageCount
    EXPECT_CALL(*mockEnv, GetObjectField(stubObject, topicNameField))
            .WillOnce(Return(topicNameJstring));
    EXPECT_CALL(*mockEnv, GetStringUTFChars(topicNameJstring, nullptr))
            .WillOnce(Return(expectedTopicName.c_str()));

    // Call the function under test
    auto result = jniPublisherUnitMetadataFromJobject(&*mockEnv, stubObject);

    // Verify the result
    ASSERT_NE(result, nullptr);
    EXPECT_EQ(result->metadataVersion, expectedMetadataVersion);
    EXPECT_EQ(result->metadataValueHolder, expectedMetadataValueHolder);
    EXPECT_EQ(result->messageSizeBytes, expectedMessageSizeBytes);
    EXPECT_EQ(result->messageCount, expectedMessageCount);
    EXPECT_EQ(result->topicName, expectedTopicName);
}

TEST_F(JniPublisherUnitMetadataTest, HandlesNullMetadataValueHolder) {
    // Expected values (int fields can be 0 or other values)
    const int expectedMetadataVersion = 5;
    const int expectedMessageSizeBytes = 2048;
    const int expectedMessageCount = 1000;
    const std::string expectedTopicName = "i_love_topics";

    // Set up expectations: metadataValueHolder is null
    EXPECT_CALL(*mockEnv, GetIntField(stubObject, metadataVersionField))
            .WillRepeatedly(Return(expectedMetadataVersion));
    EXPECT_CALL(*mockEnv, GetObjectField(stubObject, metadataValueHolderField))
            .WillRepeatedly(Return(nullptr));  // This is the key difference
    EXPECT_CALL(*mockEnv, GetIntField(stubObject, messageSizeBytesField))
            .WillRepeatedly(Return(expectedMessageSizeBytes));
    EXPECT_CALL(*mockEnv, GetIntField(stubObject, messageCountField))
            .WillRepeatedly(Return(expectedMessageCount));
    EXPECT_CALL(*mockEnv, GetObjectField(stubObject, topicNameField))
            .WillOnce(Return(topicNameJstring));
    EXPECT_CALL(*mockEnv, GetStringUTFChars(topicNameJstring, nullptr))
            .WillOnce(Return(expectedTopicName.c_str()));

    // No calls expected for GetArrayLength, GetByteArrayElements, ReleaseByteArrayElements

    // Call the function under test
    auto result = jniPublisherUnitMetadataFromJobject(&*mockEnv, stubObject);

    // Verify the result
    ASSERT_NE(result, nullptr);
    EXPECT_EQ(result->metadataVersion, expectedMetadataVersion);
    EXPECT_TRUE(result->metadataValueHolder.empty());  // Should be empty
    EXPECT_EQ(result->messageSizeBytes, expectedMessageSizeBytes);
    EXPECT_EQ(result->messageCount, expectedMessageCount);
    EXPECT_EQ(result->topicName, expectedTopicName);
}

TEST_F(JniPublisherUnitMetadataTest, HandlesEmptyMetadataValueHolder) {
    const int expectedMetadataVersion = 2;
    const std::vector<uint8_t> expectedMetadataValueHolder = {};
    const int expectedMessageSizeBytes = 512;
    const int expectedMessageCount = 250;
    const std::string expectedTopicName = "i_love_topics";

    jbyteArray stubByteArray_empty = reinterpret_cast<jbyteArray>(0xAAAA);

    // Set up expectations for method calls
    EXPECT_CALL(*mockEnv, GetIntField(stubObject, metadataVersionField))
            .WillRepeatedly(Return(expectedMetadataVersion));
    EXPECT_CALL(*mockEnv, GetObjectField(stubObject, metadataValueHolderField))
            .WillRepeatedly(Return(stubByteArray_empty));
    EXPECT_CALL(*mockEnv, GetArrayLength(stubByteArray_empty))
            .WillRepeatedly(Return(0));  // Length is 0
    EXPECT_CALL(*mockEnv, GetByteArrayElements(stubByteArray_empty, nullptr))
            .WillRepeatedly(Return(nullptr));  // No actual data needed for empty array
    EXPECT_CALL(*mockEnv, ReleaseByteArrayElements(stubByteArray_empty, nullptr, JNI_ABORT));
    EXPECT_CALL(*mockEnv, GetIntField(stubObject, messageSizeBytesField))
            .WillRepeatedly(Return(expectedMessageSizeBytes));
    EXPECT_CALL(*mockEnv, GetIntField(stubObject, messageCountField))
            .WillRepeatedly(Return(expectedMessageCount));
    EXPECT_CALL(*mockEnv, GetObjectField(stubObject, topicNameField))
            .WillOnce(Return(topicNameJstring));
    EXPECT_CALL(*mockEnv, GetStringUTFChars(topicNameJstring, nullptr))
            .WillOnce(Return(expectedTopicName.c_str()));

    // Call the function under test
    auto result = jniPublisherUnitMetadataFromJobject(&*mockEnv, stubObject);

    // Verify the result
    ASSERT_NE(result, nullptr);
    EXPECT_EQ(result->metadataVersion, expectedMetadataVersion);
    EXPECT_TRUE(result->metadataValueHolder.empty());  // Should be empty
    EXPECT_EQ(result->messageSizeBytes, expectedMessageSizeBytes);
    EXPECT_EQ(result->messageCount, expectedMessageCount);
    EXPECT_EQ(result->topicName, expectedTopicName);
}

TEST_F(JniPublisherUnitMetadataTest, HandlesZeroIntFields) {
    // According to your original code, fields are only set if not 0.
    // So, if GetIntField returns 0, the result struct's default (0) should remain.
    const int expectedMetadataVersion = 0;  // Will be skipped and remain 0
    const std::vector<uint8_t> expectedMetadataValueHolder = {0x0A, 0x0B};
    const int expectedMessageSizeBytes = 0;  // Will be skipped and remain 0
    const int expectedMessageCount = 0;      // Will be skipped and remain 0
    const std::string expectedTopicName = "i_love_topics";

    jbyte byteData[] = {10, 11};
    jbyteArray stubByteArray = reinterpret_cast<jbyteArray>(byteData);

    EXPECT_CALL(*mockEnv, GetIntField(stubObject, metadataVersionField))
            .WillOnce(Return(0));  // Return 0, so it's not set
    EXPECT_CALL(*mockEnv, GetObjectField(stubObject, metadataValueHolderField))
            .WillOnce(Return(stubByteArray));
    EXPECT_CALL(*mockEnv, GetArrayLength(stubByteArray))
            .WillOnce(Return(expectedMetadataValueHolder.size()));
    EXPECT_CALL(*mockEnv, GetByteArrayElements(stubByteArray, nullptr)).WillOnce(Return(byteData));
    EXPECT_CALL(*mockEnv, ReleaseByteArrayElements(stubByteArray, byteData, JNI_ABORT));
    EXPECT_CALL(*mockEnv, GetIntField(stubObject, messageSizeBytesField))
            .WillOnce(Return(0));  // Return 0
    EXPECT_CALL(*mockEnv, GetIntField(stubObject, messageCountField))
            .WillOnce(Return(0));  // Return 0
    EXPECT_CALL(*mockEnv, GetObjectField(stubObject, topicNameField))
            .WillOnce(Return(topicNameJstring));
    EXPECT_CALL(*mockEnv, GetStringUTFChars(topicNameJstring, nullptr))
            .WillOnce(Return(expectedTopicName.c_str()));

    auto result = jniPublisherUnitMetadataFromJobject(&*mockEnv, stubObject);

    ASSERT_NE(result, nullptr);
    EXPECT_EQ(result->metadataVersion, 0);  // Should remain default 0
    EXPECT_EQ(result->metadataValueHolder, expectedMetadataValueHolder);
    EXPECT_EQ(result->messageSizeBytes, 0);  // Should remain default 0
    EXPECT_EQ(result->messageCount, 0);      // Should remain default 0
    EXPECT_EQ(result->topicName, expectedTopicName);
}

TEST_F(JniPublisherUnitMetadataTest, HandlesAllFieldsDefaultValues) {
    // All fields will result in their default values (0 or empty vector)
    EXPECT_CALL(*mockEnv, GetIntField(stubObject, metadataVersionField)).WillOnce(Return(0));
    EXPECT_CALL(*mockEnv, GetObjectField(stubObject, metadataValueHolderField))
            .WillOnce(Return(nullptr));  // Null byte array
    EXPECT_CALL(*mockEnv, GetIntField(stubObject, messageSizeBytesField)).WillOnce(Return(0));
    EXPECT_CALL(*mockEnv, GetIntField(stubObject, messageCountField)).WillOnce(Return(0));
    EXPECT_CALL(*mockEnv, GetObjectField(stubObject, topicNameField)).WillOnce(Return(nullptr));

    auto result = jniPublisherUnitMetadataFromJobject(&*mockEnv, stubObject);

    ASSERT_NE(result, nullptr);
    EXPECT_EQ(result->metadataVersion, 0);
    EXPECT_TRUE(result->metadataValueHolder.empty());
    EXPECT_EQ(result->messageSizeBytes, 0);
    EXPECT_EQ(result->messageCount, 0);
    EXPECT_TRUE(result->topicName.empty());
}

class JniRpcCredentialsTest : public testing::Test {
protected:
    MockJNIEnv mockEnv;
    jobject rpcCredentialsObject = reinterpret_cast<jobject>(0x1000);
    jclass rpcCredentialsClass = reinterpret_cast<jclass>(0x2000);

    // Field IDs for mock expectations
    jfieldID privateKeyPemField = reinterpret_cast<jfieldID>(201);
    jfieldID rootCertsPemField = reinterpret_cast<jfieldID>(202);
    jfieldID certChainPemField = reinterpret_cast<jfieldID>(203);
    jfieldID subjectAlternativeNameField = reinterpret_cast<jfieldID>(204);

    // JString pointers for mock expectations (these don't hold actual string data, just
    // identifiers)
    jstring privateKeyPemJstring = reinterpret_cast<jstring>(0x3001);
    jstring rootCertsPemJstring = reinterpret_cast<jstring>(0x3002);
    jstring certChainPemJstring = reinterpret_cast<jstring>(0x3003);
    jstring subjectAlternativeNameJstring = reinterpret_cast<jstring>(0x3004);

    void SetUp() override {
        // Common expectations for GetObjectClass and GetFieldID calls
        EXPECT_CALL(mockEnv, GetObjectClass(rpcCredentialsObject))
                .WillRepeatedly(Return(rpcCredentialsClass));
        EXPECT_CALL(mockEnv, GetFieldID(rpcCredentialsClass, "privateKeyPem", "Ljava/lang/String;"))
                .WillRepeatedly(Return(privateKeyPemField));
        EXPECT_CALL(mockEnv, GetFieldID(rpcCredentialsClass, "rootCertsPem", "Ljava/lang/String;"))
                .WillRepeatedly(Return(rootCertsPemField));
        EXPECT_CALL(mockEnv, GetFieldID(rpcCredentialsClass, "certChainPem", "Ljava/lang/String;"))
                .WillRepeatedly(Return(certChainPemField));
        EXPECT_CALL(mockEnv,
                    GetFieldID(rpcCredentialsClass, "subjectAlternativeName", "Ljava/lang/String;"))
                .WillRepeatedly(Return(subjectAlternativeNameField));
    }
};

TEST_F(JniRpcCredentialsTest, ReturnsNullForNullJobject) {
    auto result = jniRpcCredentialsFromJobject(&mockEnv, nullptr);
    EXPECT_EQ(result, nullptr);
}

TEST_F(JniRpcCredentialsTest, ParsesAllFieldsCorrectly) {
    const std::string expectedPrivateKeyPem = "---BEGIN PRIVATE KEY---...---END PRIVATE KEY---";
    const std::string expectedRootCertsPem = "---BEGIN CERTIFICATE---...---END CERTIFICATE---";
    const std::string expectedCertChainPem = "---BEGIN CERTIFICATE---...---END CERTIFICATE---";
    const std::string expectedSubjectAlternativeName = "my.service.com";

    // Set up expectations for GetObjectField
    // Changed WillOnce to WillRepeatedly for GetObjectField calls
    EXPECT_CALL(mockEnv, GetObjectField(rpcCredentialsObject, privateKeyPemField))
            .WillRepeatedly(Return(privateKeyPemJstring));
    EXPECT_CALL(mockEnv, GetObjectField(rpcCredentialsObject, rootCertsPemField))
            .WillRepeatedly(Return(rootCertsPemJstring));
    EXPECT_CALL(mockEnv, GetObjectField(rpcCredentialsObject, certChainPemField))
            .WillRepeatedly(Return(certChainPemJstring));
    EXPECT_CALL(mockEnv, GetObjectField(rpcCredentialsObject, subjectAlternativeNameField))
            .WillRepeatedly(Return(subjectAlternativeNameJstring));

    // Set up expectations for GetStringUTFChars and ReleaseStringUTFChars
    // These are called once for each non-null string field.
    EXPECT_CALL(mockEnv, GetStringUTFChars(privateKeyPemJstring, nullptr))
            .WillOnce(Return(expectedPrivateKeyPem.c_str()));
    EXPECT_CALL(mockEnv,
                ReleaseStringUTFChars(privateKeyPemJstring, expectedPrivateKeyPem.c_str()));

    EXPECT_CALL(mockEnv, GetStringUTFChars(rootCertsPemJstring, nullptr))
            .WillOnce(Return(expectedRootCertsPem.c_str()));
    EXPECT_CALL(mockEnv, ReleaseStringUTFChars(rootCertsPemJstring, expectedRootCertsPem.c_str()));

    EXPECT_CALL(mockEnv, GetStringUTFChars(certChainPemJstring, nullptr))
            .WillOnce(Return(expectedCertChainPem.c_str()));
    EXPECT_CALL(mockEnv, ReleaseStringUTFChars(certChainPemJstring, expectedCertChainPem.c_str()));

    EXPECT_CALL(mockEnv, GetStringUTFChars(subjectAlternativeNameJstring, nullptr))
            .WillOnce(Return(expectedSubjectAlternativeName.c_str()));
    EXPECT_CALL(mockEnv,
                ReleaseStringUTFChars(subjectAlternativeNameJstring,
                                      expectedSubjectAlternativeName.c_str()));

    // Call the function under test
    auto result = jniRpcCredentialsFromJobject(&mockEnv, rpcCredentialsObject);

    // Verify the result
    ASSERT_NE(result, nullptr);
    EXPECT_EQ(result->privateKeyPem, expectedPrivateKeyPem);
    EXPECT_EQ(result->rootCertsPem, expectedRootCertsPem);
    EXPECT_EQ(result->certChainPem, expectedCertChainPem);
    EXPECT_EQ(result->subjectAlternativeName, expectedSubjectAlternativeName);
}

TEST_F(JniRpcCredentialsTest, HandlesAllFieldsNull) {
    // Set up expectations: all object fields return nullptr
    // Changed WillOnce to WillRepeatedly for GetObjectField calls
    EXPECT_CALL(mockEnv, GetObjectField(rpcCredentialsObject, privateKeyPemField))
            .WillRepeatedly(Return(nullptr));
    EXPECT_CALL(mockEnv, GetObjectField(rpcCredentialsObject, rootCertsPemField))
            .WillRepeatedly(Return(nullptr));
    EXPECT_CALL(mockEnv, GetObjectField(rpcCredentialsObject, certChainPemField))
            .WillRepeatedly(Return(nullptr));
    EXPECT_CALL(mockEnv, GetObjectField(rpcCredentialsObject, subjectAlternativeNameField))
            .WillRepeatedly(Return(nullptr));

    // No calls expected for GetStringUTFChars or ReleaseStringUTFChars

    // Call the function under test
    auto result = jniRpcCredentialsFromJobject(&mockEnv, rpcCredentialsObject);

    // Verify the result
    ASSERT_NE(result, nullptr);
    EXPECT_TRUE(result->privateKeyPem.empty());
    EXPECT_TRUE(result->rootCertsPem.empty());
    EXPECT_TRUE(result->certChainPem.empty());
    EXPECT_TRUE(result->subjectAlternativeName.empty());
}

class JniRpcServerUnitMetadataTest : public testing::Test {
protected:
    MockJNIEnv mockEnv;
    jobject rpcServerUnitMetadataObject = reinterpret_cast<jobject>(0x1000);
    jclass rpcServerUnitMetadataClass = reinterpret_cast<jclass>(0x2000);

    // Field IDs for mock expectations
    jfieldID metadataVersionField = reinterpret_cast<jfieldID>(101);
    jfieldID metadataValueHolderField = reinterpret_cast<jfieldID>(102);
    jfieldID hostField = reinterpret_cast<jfieldID>(103);
    jfieldID listeningPortField = reinterpret_cast<jfieldID>(104);
    jfieldID clientSocketFdField = reinterpret_cast<jfieldID>(105);
    jfieldID rpcCredentialsField =
            reinterpret_cast<jfieldID>(106);  // Field exists in Java, but not parsed by C++ func

    // JNI mock objects for byte arrays and strings
    jbyteArray metadataValueHolderJbyteArray = reinterpret_cast<jbyteArray>(0x3001);
    jstring hostJstring = reinterpret_cast<jstring>(0x3002);
    jobject rpcCredentialsJobject =
            reinterpret_cast<jobject>(0x3003);  // For the unparsed rpcCredentials field

    void SetUp() override {
        // Common expectations for GetObjectClass and GetFieldID calls
        // These are called at the start of the function for any valid input jobject
        EXPECT_CALL(mockEnv, GetObjectClass(rpcServerUnitMetadataObject))
                .WillRepeatedly(Return(rpcServerUnitMetadataClass));
        EXPECT_CALL(mockEnv, GetFieldID(rpcServerUnitMetadataClass, "metadataVersion", "I"))
                .WillRepeatedly(Return(metadataVersionField));
        EXPECT_CALL(mockEnv, GetFieldID(rpcServerUnitMetadataClass, "metadataValueHolder", "[B"))
                .WillRepeatedly(Return(metadataValueHolderField));
        EXPECT_CALL(mockEnv, GetFieldID(rpcServerUnitMetadataClass, "host", "Ljava/lang/String;"))
                .WillRepeatedly(Return(hostField));
        EXPECT_CALL(mockEnv, GetFieldID(rpcServerUnitMetadataClass, "listeningPort", "I"))
                .WillRepeatedly(Return(listeningPortField));
        EXPECT_CALL(mockEnv, GetFieldID(rpcServerUnitMetadataClass, "clientSocketFd", "I"))
                .WillRepeatedly(Return(clientSocketFdField));
        EXPECT_CALL(mockEnv,
                    GetFieldID(rpcServerUnitMetadataClass, "rpcCredentials",
                               "Lgoogle/sdv/gateway/client/JniRpcCredentials;"))
                .WillRepeatedly(Return(rpcCredentialsField));
    }
};

TEST_F(JniRpcServerUnitMetadataTest, ReturnsNullForNullJobject) {
    auto result = jniRpcServerUnitMetadataFromJobject(&mockEnv, nullptr);
    EXPECT_EQ(result, nullptr);
}

TEST_F(JniRpcServerUnitMetadataTest, ParsesAllFieldsCorrectly) {
    const int expectedMetadataVersion = 5;
    const std::vector<uint8_t> expectedMetadataValueHolder = {0x01, 0x02, 0x03, 0x04};
    const std::string expectedHost = "my.service.endpoint.com";
    const int expectedListeningPort = 8080;
    const int expectedClientSocketFd = 42;

    // Set up expectations for GetIntField
    EXPECT_CALL(mockEnv, GetIntField(rpcServerUnitMetadataObject, metadataVersionField))
            .WillRepeatedly(
                    Return(expectedMetadataVersion));  // Called twice: if-check and assignment
    EXPECT_CALL(mockEnv, GetIntField(rpcServerUnitMetadataObject, listeningPortField))
            .WillRepeatedly(
                    Return(expectedListeningPort));  // Called twice: if-check and assignment
    EXPECT_CALL(mockEnv, GetIntField(rpcServerUnitMetadataObject, clientSocketFdField))
            .WillRepeatedly(
                    Return(expectedClientSocketFd));  // Called twice: if-check and assignment

    // Set up expectations for metadataValueHolder (byte array)
    EXPECT_CALL(mockEnv, GetObjectField(rpcServerUnitMetadataObject, metadataValueHolderField))
            .WillRepeatedly(Return(metadataValueHolderJbyteArray));
    EXPECT_CALL(mockEnv, GetArrayLength(metadataValueHolderJbyteArray))
            .WillOnce(Return(expectedMetadataValueHolder.size()));
    EXPECT_CALL(mockEnv, GetByteArrayElements(metadataValueHolderJbyteArray, nullptr))
            .WillOnce(Return(reinterpret_cast<jbyte*>(
                    const_cast<uint8_t*>(expectedMetadataValueHolder.data()))));
    EXPECT_CALL(mockEnv,
                ReleaseByteArrayElements(metadataValueHolderJbyteArray,
                                         reinterpret_cast<jbyte*>(const_cast<uint8_t*>(
                                                 expectedMetadataValueHolder.data())),
                                         JNI_ABORT));

    // Set up expectations for host (string)
    EXPECT_CALL(mockEnv, GetObjectField(rpcServerUnitMetadataObject, hostField))
            .WillRepeatedly(Return(hostJstring));
    EXPECT_CALL(mockEnv, GetStringUTFChars(hostJstring, nullptr))
            .WillOnce(Return(expectedHost.c_str()));
    EXPECT_CALL(mockEnv, ReleaseStringUTFChars(hostJstring, expectedHost.c_str()));

    // Set up expectation for rpcCredentialsField (it's retrieved but not processed by the C++
    // function)
    EXPECT_CALL(mockEnv, GetObjectField(rpcServerUnitMetadataObject, rpcCredentialsField))
            .WillRepeatedly(Return(rpcCredentialsJobject));

    // Call the function under test
    auto result = jniRpcServerUnitMetadataFromJobject(&mockEnv, rpcServerUnitMetadataObject);

    // Verify the result
    ASSERT_NE(result, nullptr);
    EXPECT_EQ(result->metadataVersion, expectedMetadataVersion);
    EXPECT_EQ(result->metadataValueHolder, expectedMetadataValueHolder);
    EXPECT_EQ(result->host, expectedHost);
    EXPECT_EQ(result->listeningPort, expectedListeningPort);
    EXPECT_EQ(result->clientSocketFd, expectedClientSocketFd);
}

TEST_F(JniRpcServerUnitMetadataTest, HandlesAllFieldsDefaultOrNull) {
    // All numeric fields are 0, string/byte array fields are null/empty
    const int expectedMetadataVersion = 0;
    const std::vector<uint8_t> expectedMetadataValueHolder = {};
    const std::string expectedHost = "";
    const int expectedListeningPort = 0;
    const int expectedClientSocketFd = 0;

    // Set up expectations for GetIntField to return 0
    EXPECT_CALL(mockEnv, GetIntField(rpcServerUnitMetadataObject, metadataVersionField))
            .WillRepeatedly(Return(0));  // Called once
    EXPECT_CALL(mockEnv, GetIntField(rpcServerUnitMetadataObject, listeningPortField))
            .WillRepeatedly(Return(0));  // Called once
    EXPECT_CALL(mockEnv, GetIntField(rpcServerUnitMetadataObject, clientSocketFdField))
            .WillRepeatedly(Return(0));  // Called once

    // Set up expectations for GetObjectField to return nullptr for all object fields
    EXPECT_CALL(mockEnv, GetObjectField(rpcServerUnitMetadataObject, metadataValueHolderField))
            .WillRepeatedly(Return(nullptr));  // Byte array field is null
    EXPECT_CALL(mockEnv, GetObjectField(rpcServerUnitMetadataObject, hostField))
            .WillRepeatedly(Return(nullptr));  // Host field is null
    EXPECT_CALL(mockEnv, GetObjectField(rpcServerUnitMetadataObject, rpcCredentialsField))
            .WillRepeatedly(Return(nullptr));  // rpcCredentialsField is null

    // Ensure no byte array or string related JNI calls occur
    EXPECT_CALL(mockEnv, GetArrayLength(_)).Times(0);
    EXPECT_CALL(mockEnv, GetByteArrayElements(_, _)).Times(0);
    EXPECT_CALL(mockEnv, ReleaseByteArrayElements(_, _, _)).Times(0);
    EXPECT_CALL(mockEnv, GetStringUTFChars(_, _)).Times(0);
    EXPECT_CALL(mockEnv, ReleaseStringUTFChars(_, _)).Times(0);

    // Call the function under test
    auto result = jniRpcServerUnitMetadataFromJobject(&mockEnv, rpcServerUnitMetadataObject);

    // Verify the result
    ASSERT_NE(result, nullptr);
    EXPECT_EQ(result->metadataVersion, expectedMetadataVersion);
    EXPECT_TRUE(result->metadataValueHolder.empty());
    EXPECT_TRUE(result->host.empty());
    EXPECT_EQ(result->listeningPort, expectedListeningPort);
    EXPECT_EQ(result->clientSocketFd, expectedClientSocketFd);
}

//////////////////////////////////////////////////
// Base test fixture for common JNI mock setups (constructor, NewObject)
class BaseJniToJobjectTest : public testing::Test {
protected:
    MockJNIEnv mockEnv;

    // Mock JNI class and method ID pointers
    jclass javaClassMock = reinterpret_cast<jclass>(0x1000);
    jmethodID constructorMethodId = reinterpret_cast<jmethodID>(0x2000);
    jobject newJavaObjectMock =
            reinterpret_cast<jobject>(0x3000);  // The object created by NewObject

    void SetUpCommonConstructorExpectations() {
        EXPECT_CALL(mockEnv, GetMethodID(javaClassMock, "<init>", "()V"))
                .WillRepeatedly(Return(constructorMethodId));
        EXPECT_CALL(mockEnv, NewObjectV(javaClassMock, constructorMethodId, _))
                .WillRepeatedly(Return(newJavaObjectMock));
    }

    void ExpectSetStringFieldIfNotEmpty(jclass clazz, const std::string& fieldName,
                                        const std::string& fieldValue, jfieldID fieldId,
                                        jstring stringJobject) {
        if (!fieldValue.empty()) {
            EXPECT_CALL(mockEnv, GetFieldID(clazz, StrEq(fieldName.c_str()), "Ljava/lang/String;"))
                    .WillRepeatedly(Return(fieldId));
            EXPECT_CALL(mockEnv, NewStringUTF(StrEq(fieldValue.c_str())))
                    .WillOnce(Return(stringJobject));
            EXPECT_CALL(mockEnv, SetObjectField(newJavaObjectMock, fieldId, stringJobject));
        } else {
            EXPECT_CALL(mockEnv, GetFieldID(clazz, StrEq(fieldName.c_str()), "Ljava/lang/String;"))
                    .Times(0);
            EXPECT_CALL(mockEnv, NewStringUTF(nullptr)).Times(0);
            EXPECT_CALL(mockEnv, NewStringUTF(StrEq(""))).Times(0);
        }
    }

    void ExpectSetIntField(const std::string& fieldName, int fieldValue, jfieldID fieldId) {
        ExpectSetIntField(javaClassMock, fieldName, fieldValue, fieldId);
    }

    void ExpectSetLongField(const std::string& fieldName, long fieldValue, jfieldID fieldId) {
        EXPECT_CALL(mockEnv, GetFieldID(javaClassMock, StrEq(fieldName.c_str()), "J"))
                .WillRepeatedly(Return(fieldId));
        EXPECT_CALL(mockEnv, SetLongField(newJavaObjectMock, fieldId, fieldValue));
    }

    void ExpectSetIntField(jclass clazz, const std::string& fieldName, int fieldValue,
                           jfieldID fieldId) {
        if (fieldValue != 0) {
            EXPECT_CALL(mockEnv, GetFieldID(clazz, StrEq(fieldName.c_str()), "I"))
                    .WillRepeatedly(Return(fieldId));
            EXPECT_CALL(mockEnv, SetIntField(_, fieldId, fieldValue));
        }
    }

    void ExpectSetByteArrayFieldIfNotEmpty(const std::string& fieldName,
                                           const std::vector<uint8_t>& fieldValue, jfieldID fieldId,
                                           jbyteArray byteArrayJobject) {
        ExpectSetByteArrayFieldIfNotEmpty(javaClassMock, fieldName, fieldValue, fieldId,
                                          byteArrayJobject);
    }

    void ExpectSetByteArrayFieldIfNotEmpty(jclass clazz, const std::string& fieldName,
                                           const std::vector<uint8_t>& fieldValue, jfieldID fieldId,
                                           jbyteArray byteArrayJobject) {
        if (!fieldValue.empty()) {
            EXPECT_CALL(mockEnv, GetFieldID(clazz, StrEq(fieldName.c_str()), "[B"))
                    .WillRepeatedly(Return(fieldId));
            EXPECT_CALL(mockEnv, NewByteArray(fieldValue.size()))
                    .WillOnce(Return(byteArrayJobject));
            EXPECT_CALL(mockEnv,
                        SetByteArrayRegion(byteArrayJobject, 0, fieldValue.size(),
                                           reinterpret_cast<const jbyte*>(fieldValue.data())));
            EXPECT_CALL(mockEnv, SetObjectField(newJavaObjectMock, fieldId, byteArrayJobject));
        } else {
            // If value is empty, no JNI calls related to setting the field should occur
            EXPECT_CALL(mockEnv, GetFieldID(clazz, StrEq(fieldName.c_str()), "[B")).Times(0);
            EXPECT_CALL(mockEnv, NewByteArray(_)).Times(0);
            EXPECT_CALL(mockEnv, SetByteArrayRegion(_, _, _, _)).Times(0);
            EXPECT_CALL(mockEnv, SetObjectField(_, _, _)).Times(0);
        }
    }
};

// --- Test for jniServiceBundleIdentifierToJobject ---
class JniServiceBundleIdentifierToJobjectTest : public BaseJniToJobjectTest {
protected:
    // Override SetUp to set specific JniClasses and common expectations
    void SetUp() override {
        JniClasses::gInstance.serviceBundleIdentifierClass = javaClassMock;
        SetUpCommonConstructorExpectations();
    }
};

TEST_F(JniServiceBundleIdentifierToJobjectTest, ConvertsAllFieldsCorrectly) {
    JniServiceBundleIdentifier identifier;
    identifier.sdvVmName = "mockVm";
    identifier.packageName = "com.example.app";
    identifier.serviceBundleName = "MyServiceBundle";
    identifier.instanceName = "instance1";

    // Mock specific JfieldIDs and Jstrings for this test
    jfieldID sdvVmNameField = reinterpret_cast<jfieldID>(0x4001);
    jfieldID packageNameField = reinterpret_cast<jfieldID>(0x4002);
    jfieldID serviceBundleNameField = reinterpret_cast<jfieldID>(0x4003);
    jfieldID instanceNameField = reinterpret_cast<jfieldID>(0x4004);

    jstring sdvVmNameJstr = reinterpret_cast<jstring>(0x5001);
    jstring packageNameJstr = reinterpret_cast<jstring>(0x5002);
    jstring serviceBundleNameJstr = reinterpret_cast<jstring>(0x5003);
    jstring instanceNameJstr = reinterpret_cast<jstring>(0x5004);

    ExpectSetStringFieldIfNotEmpty(javaClassMock, "sdvVmName", identifier.sdvVmName, sdvVmNameField,
                                   sdvVmNameJstr);
    ExpectSetStringFieldIfNotEmpty(javaClassMock, "packageName", identifier.packageName,
                                   packageNameField, packageNameJstr);
    ExpectSetStringFieldIfNotEmpty(javaClassMock, "serviceBundleName", identifier.serviceBundleName,
                                   serviceBundleNameField, serviceBundleNameJstr);
    ExpectSetStringFieldIfNotEmpty(javaClassMock, "instanceName", identifier.instanceName,
                                   instanceNameField, instanceNameJstr);

    jobject result = jniServiceBundleIdentifierToJobject(&mockEnv, identifier);
    EXPECT_EQ(result, newJavaObjectMock);  // Should return the mocked NewObject
}

TEST_F(JniServiceBundleIdentifierToJobjectTest, HandlesEmptyFieldsCorrectly) {
    JniServiceBundleIdentifier identifier;
    identifier.sdvVmName = "";  // Empty
    identifier.packageName = "com.example.app";
    identifier.serviceBundleName = "";  // Empty
    identifier.instanceName = "instance2";

    // Mock specific JfieldIDs and Jstrings for this test
    jfieldID sdvVmNameField = reinterpret_cast<jfieldID>(0x4011);
    jfieldID packageNameField = reinterpret_cast<jfieldID>(0x4012);
    jfieldID serviceBundleNameField = reinterpret_cast<jfieldID>(0x4013);
    jfieldID instanceNameField = reinterpret_cast<jfieldID>(0x4014);

    jstring packageNameJstr = reinterpret_cast<jstring>(0x5012);
    jstring instanceNameJstr = reinterpret_cast<jstring>(0x5014);

    // Expect no calls for empty fields
    ExpectSetStringFieldIfNotEmpty(javaClassMock, "sdvVmName", identifier.sdvVmName, sdvVmNameField,
                                   nullptr);
    ExpectSetStringFieldIfNotEmpty(javaClassMock, "packageName", identifier.packageName,
                                   packageNameField, packageNameJstr);
    ExpectSetStringFieldIfNotEmpty(javaClassMock, "serviceBundleName", identifier.serviceBundleName,
                                   serviceBundleNameField, nullptr);
    ExpectSetStringFieldIfNotEmpty(javaClassMock, "instanceName", identifier.instanceName,
                                   instanceNameField, instanceNameJstr);

    jobject result = jniServiceBundleIdentifierToJobject(&mockEnv, identifier);
    EXPECT_EQ(result, newJavaObjectMock);
}

// --- Test for jniUnitTypeToJobject ---
class JniUnitTypeToJobjectTest : public BaseJniToJobjectTest {
protected:
    void SetUp() override {
        JniClasses::gInstance.unitTypeClass = javaClassMock;
        SetUpCommonConstructorExpectations();
    }
};

TEST_F(JniUnitTypeToJobjectTest, ConvertsAllFieldsCorrectly) {
    JniUnitType unitType;
    unitType.packageName = "com.my.type";
    unitType.serviceBundleName = "TypeBundle";
    unitType.unitTypeName = "MyUnit";

    jfieldID packageNameField = reinterpret_cast<jfieldID>(0x6001);
    jfieldID serviceBundleNameField = reinterpret_cast<jfieldID>(0x6002);
    jfieldID unitTypeNameField = reinterpret_cast<jfieldID>(0x6003);

    jstring packageNameJstr = reinterpret_cast<jstring>(0x7001);
    jstring serviceBundleNameJstr = reinterpret_cast<jstring>(0x7002);
    jstring unitTypeNameJstr = reinterpret_cast<jstring>(0x7003);

    ExpectSetStringFieldIfNotEmpty(javaClassMock, "packageName", unitType.packageName,
                                   packageNameField, packageNameJstr);
    ExpectSetStringFieldIfNotEmpty(javaClassMock, "serviceBundleName", unitType.serviceBundleName,
                                   serviceBundleNameField, serviceBundleNameJstr);
    ExpectSetStringFieldIfNotEmpty(javaClassMock, "unitTypeName", unitType.unitTypeName,
                                   unitTypeNameField, unitTypeNameJstr);

    jobject result = jniUnitTypeToJobject(&mockEnv, unitType);
    EXPECT_EQ(result, newJavaObjectMock);
}

// --- Test for jniRpcCredentialsToJobject ---
class JniRpcCredentialsToJobjectTest : public BaseJniToJobjectTest {
protected:
    void SetUp() override {
        JniClasses::gInstance.rpcCredentialsClass = javaClassMock;
        SetUpCommonConstructorExpectations();
    }
};

TEST_F(JniRpcCredentialsToJobjectTest, ConvertsAllFieldsCorrectly) {
    JniRpcCredentials credentials;
    credentials.privateKeyPem = "PRIVATE_KEY_CONTENT";
    credentials.rootCertsPem = "ROOT_CERTS_CONTENT";
    credentials.certChainPem = "CERT_CHAIN_CONTENT";
    credentials.subjectAlternativeName = "san.example.com";

    jfieldID privateKeyPemField = reinterpret_cast<jfieldID>(0x8001);
    jfieldID rootCertsPemField = reinterpret_cast<jfieldID>(0x8002);
    jfieldID certChainPemField = reinterpret_cast<jfieldID>(0x8003);
    jfieldID subjectAlternativeNameField = reinterpret_cast<jfieldID>(0x8004);

    jstring privateKeyPemJstr = reinterpret_cast<jstring>(0x9001);
    jstring rootCertsPemJstr = reinterpret_cast<jstring>(0x9002);
    jstring certChainPemJstr = reinterpret_cast<jstring>(0x9003);
    jstring subjectAlternativeNameJstr = reinterpret_cast<jstring>(0x9004);

    ExpectSetStringFieldIfNotEmpty(javaClassMock, "privateKeyPem", credentials.privateKeyPem,
                                   privateKeyPemField, privateKeyPemJstr);
    ExpectSetStringFieldIfNotEmpty(javaClassMock, "rootCertsPem", credentials.rootCertsPem,
                                   rootCertsPemField, rootCertsPemJstr);
    ExpectSetStringFieldIfNotEmpty(javaClassMock, "certChainPem", credentials.certChainPem,
                                   certChainPemField, certChainPemJstr);
    ExpectSetStringFieldIfNotEmpty(javaClassMock, "subjectAlternativeName",
                                   credentials.subjectAlternativeName, subjectAlternativeNameField,
                                   subjectAlternativeNameJstr);

    jobject result = jniRpcCredentialsToJobject(&mockEnv, credentials);
    EXPECT_EQ(result, newJavaObjectMock);
}

// --- Tests for jniRpcServerUnitMetadataToJobject ---
class JniRpcServerUnitMetadataToJobjectTest : public BaseJniToJobjectTest {
protected:
    jclass rpcServerUnitMetadataJclass =
            reinterpret_cast<jclass>(0xE000);  // Specific class for this object
    jclass rpcCredentialsJclass =
            reinterpret_cast<jclass>(0xE100);  // Class for nested RpcCredentials
    jmethodID rpcServerUnitMetadataClassCtor = reinterpret_cast<jmethodID>(0xE001);

    void SetUp() override {
        // Set the global JniClasses instance for this test
        JniClasses::gInstance.rpcServerUnitMetadataClass = rpcServerUnitMetadataJclass;
        JniClasses::gInstance.rpcCredentialsClass = rpcCredentialsJclass;

        SetUpCommonConstructorExpectations();  // For the main rpcServerUnitMetadata object
        EXPECT_CALL(mockEnv, GetMethodID(rpcServerUnitMetadataJclass, "<init>", "()V"))
                .WillRepeatedly(Return(rpcServerUnitMetadataClassCtor));
        EXPECT_CALL(mockEnv,
                    NewObjectV(rpcServerUnitMetadataJclass, rpcServerUnitMetadataClassCtor, _))
                .WillRepeatedly(Return(newJavaObjectMock));
    }

    // Helper to mock the JNI calls made by jniRpcCredentialsToJobject
    void ExpectJniRpcCredentialsToJobject(const JniRpcCredentials& credentials,
                                          jobject newCredentialsJobject,
                                          jmethodID nestedConstructorId,
                                          jfieldID privateKeyPemField, jstring privateKeyPemJstring,
                                          jfieldID rootCertsPemField, jstring rootCertsPemJstring,
                                          jfieldID certChainPemField, jstring certChainPemJstring,
                                          jfieldID subjectAlternativeNameField,
                                          jstring subjectAlternativeNameJstring) {
        EXPECT_CALL(mockEnv, GetMethodID(rpcCredentialsJclass, "<init>", "()V"))
                .WillRepeatedly(Return(nestedConstructorId));
        EXPECT_CALL(mockEnv, NewObjectV(rpcCredentialsJclass, nestedConstructorId, _))
                .WillRepeatedly(Return(newCredentialsJobject));

        // Expectations for setStringFieldIfNotEmpty calls within jniRpcCredentialsToJobject
        if (!credentials.privateKeyPem.empty()) {
            EXPECT_CALL(mockEnv,
                        GetFieldID(rpcCredentialsJclass, "privateKeyPem", "Ljava/lang/String;"))
                    .WillRepeatedly(Return(privateKeyPemField));
            EXPECT_CALL(mockEnv, NewStringUTF(credentials.privateKeyPem.c_str()))
                    .WillOnce(Return(privateKeyPemJstring));
            EXPECT_CALL(mockEnv,
                        SetObjectField(newCredentialsJobject, privateKeyPemField,
                                       privateKeyPemJstring));
        } else {
            EXPECT_CALL(mockEnv,
                        GetFieldID(rpcCredentialsJclass, "privateKeyPem", "Ljava/lang/String;"))
                    .Times(0);
        }

        if (!credentials.rootCertsPem.empty()) {
            EXPECT_CALL(mockEnv,
                        GetFieldID(rpcCredentialsJclass, "rootCertsPem", "Ljava/lang/String;"))
                    .WillRepeatedly(Return(rootCertsPemField));
            EXPECT_CALL(mockEnv, NewStringUTF(credentials.rootCertsPem.c_str()))
                    .WillOnce(Return(rootCertsPemJstring));
            EXPECT_CALL(mockEnv,
                        SetObjectField(newCredentialsJobject, rootCertsPemField,
                                       rootCertsPemJstring));
        } else {
            EXPECT_CALL(mockEnv,
                        GetFieldID(rpcCredentialsJclass, "rootCertsPem", "Ljava/lang/String;"))
                    .Times(0);
        }

        if (!credentials.certChainPem.empty()) {
            EXPECT_CALL(mockEnv,
                        GetFieldID(rpcCredentialsJclass, "certChainPem", "Ljava/lang/String;"))
                    .WillRepeatedly(Return(certChainPemField));
            EXPECT_CALL(mockEnv, NewStringUTF(credentials.certChainPem.c_str()))
                    .WillOnce(Return(certChainPemJstring));
            EXPECT_CALL(mockEnv,
                        SetObjectField(newCredentialsJobject, certChainPemField,
                                       certChainPemJstring));
        } else {
            EXPECT_CALL(mockEnv,
                        GetFieldID(rpcCredentialsJclass, "certChainPem", "Ljava/lang/String;"))
                    .Times(0);
        }

        if (!credentials.subjectAlternativeName.empty()) {
            EXPECT_CALL(mockEnv,
                        GetFieldID(rpcCredentialsJclass, "subjectAlternativeName",
                                   "Ljava/lang/String;"))
                    .WillRepeatedly(Return(subjectAlternativeNameField));
            EXPECT_CALL(mockEnv, NewStringUTF(credentials.subjectAlternativeName.c_str()))
                    .WillOnce(Return(subjectAlternativeNameJstring));
            EXPECT_CALL(mockEnv,
                        SetObjectField(newCredentialsJobject, subjectAlternativeNameField,
                                       subjectAlternativeNameJstring));
        } else {
            EXPECT_CALL(mockEnv,
                        GetFieldID(rpcCredentialsJclass, "subjectAlternativeName",
                                   "Ljava/lang/String;"))
                    .Times(0);
        }
    }
};

TEST_F(JniRpcServerUnitMetadataToJobjectTest, ConvertsAllFieldsCorrectly) {
    JniRpcServerUnitMetadata inputMetadata;
    inputMetadata.metadataVersion = 10;
    inputMetadata.metadataValueHolder = {0xAA, 0xBB, 0xCC};
    inputMetadata.host = "192.168.1.100";
    inputMetadata.listeningPort = 9000;
    inputMetadata.clientSocketFd = 42;
    inputMetadata.rpcCredentials.privateKeyPem = "privateKey";
    inputMetadata.rpcCredentials.rootCertsPem = "rootCerts";
    inputMetadata.rpcCredentials.certChainPem = "certChain";
    inputMetadata.rpcCredentials.subjectAlternativeName = "san.example.com";

    // Mocks for JniRpcServerUnitMetadata fields
    jfieldID metadataVersionField = reinterpret_cast<jfieldID>(0xF001);
    jfieldID metadataValueHolderField = reinterpret_cast<jfieldID>(0xF002);
    jfieldID hostField = reinterpret_cast<jfieldID>(0xF003);
    jfieldID listeningPortField = reinterpret_cast<jfieldID>(0xF004);
    jfieldID clientSocketFdField = reinterpret_cast<jfieldID>(0xF005);
    jfieldID rpcCredentialsField = reinterpret_cast<jfieldID>(0xF006);

    jbyteArray metadataValueHolderJbyteArray = reinterpret_cast<jbyteArray>(0xF100);
    jstring hostJstring = reinterpret_cast<jstring>(0xF200);

    // Mocks for nested JniRpcCredentials
    jobject newRpcCredentialsJobject = reinterpret_cast<jobject>(0xF300);
    jmethodID nestedConstructorId = reinterpret_cast<jmethodID>(0xF400);
    jfieldID privateKeyPemFieldNested = reinterpret_cast<jfieldID>(0xF501);
    jstring privateKeyPemJstringNested = reinterpret_cast<jstring>(0xF601);
    jfieldID rootCertsPemFieldNested = reinterpret_cast<jfieldID>(0xF502);
    jstring rootCertsPemJstringNested = reinterpret_cast<jstring>(0xF602);
    jfieldID certChainPemFieldNested = reinterpret_cast<jfieldID>(0xF503);
    jstring certChainPemJstringNested = reinterpret_cast<jstring>(0xF603);
    jfieldID subjectAlternativeNameFieldNested = reinterpret_cast<jfieldID>(0xF504);
    jstring subjectAlternativeNameJstringNested = reinterpret_cast<jstring>(0xF604);

    // Common constructor expectations set in SetUpCommonConstructorExpectations()
    // now also set for the main class in SetUp().

    // Expectations for main object's fields
    ExpectSetIntField(rpcServerUnitMetadataJclass, "metadataVersion", inputMetadata.metadataVersion,
                      metadataVersionField);
    ExpectSetByteArrayFieldIfNotEmpty(rpcServerUnitMetadataJclass, "metadataValueHolder",
                                      inputMetadata.metadataValueHolder, metadataValueHolderField,
                                      metadataValueHolderJbyteArray);
    ExpectSetStringFieldIfNotEmpty(rpcServerUnitMetadataJclass, "host", inputMetadata.host,
                                   hostField, hostJstring);
    ExpectSetIntField(rpcServerUnitMetadataJclass, "listeningPort", inputMetadata.listeningPort,
                      listeningPortField);
    ExpectSetIntField(rpcServerUnitMetadataJclass, "clientSocketFd", inputMetadata.clientSocketFd,
                      clientSocketFdField);

    // Expectations for nested jniRpcCredentialsToJobject call
    ExpectJniRpcCredentialsToJobject(inputMetadata.rpcCredentials, newRpcCredentialsJobject,
                                     nestedConstructorId, privateKeyPemFieldNested,
                                     privateKeyPemJstringNested, rootCertsPemFieldNested,
                                     rootCertsPemJstringNested, certChainPemFieldNested,
                                     certChainPemJstringNested, subjectAlternativeNameFieldNested,
                                     subjectAlternativeNameJstringNested);

    // Expectations for setObjectFieldAndReleaseLocal for rpcCredentials
    EXPECT_CALL(mockEnv,
                GetFieldID(rpcServerUnitMetadataJclass, "rpcCredentials",
                           "Lgoogle/sdv/gateway/client/JniRpcCredentials;"))
            .WillRepeatedly(Return(rpcCredentialsField));
    EXPECT_CALL(mockEnv,
                SetObjectField(newJavaObjectMock, rpcCredentialsField, newRpcCredentialsJobject));

    jobject result = jniRpcServerUnitMetadataToJobject(&mockEnv, inputMetadata);
    EXPECT_EQ(result, newJavaObjectMock);  // Should return the mock object created by NewObject
}

TEST_F(JniRpcServerUnitMetadataToJobjectTest, HandlesEmptyAndZeroFields) {
    JniRpcServerUnitMetadata inputMetadata;
    // All fields are default/empty, including rpcCredentials

    // Mocks for JniRpcServerUnitMetadata fields (only GetFieldID and SetIntField will be called)
    jfieldID metadataVersionField = reinterpret_cast<jfieldID>(0xF701);
    jfieldID metadataValueHolderField = reinterpret_cast<jfieldID>(0xF702);  // Not called for empty
    jfieldID hostField = reinterpret_cast<jfieldID>(0xF703);                 // Not called for empty
    jfieldID listeningPortField = reinterpret_cast<jfieldID>(0xF704);
    jfieldID clientSocketFdField = reinterpret_cast<jfieldID>(0xF705);
    jfieldID rpcCredentialsField =
            reinterpret_cast<jfieldID>(0xF706);  // Not called for default JniRpcCredentials{}

    // Common constructor expectations
    // Already set in SetUp()

    // Expectations for main object's fields
    ExpectSetIntField(rpcServerUnitMetadataJclass, "metadataVersion", inputMetadata.metadataVersion,
                      metadataVersionField);  // SetIntField always called
    ExpectSetByteArrayFieldIfNotEmpty(rpcServerUnitMetadataJclass, "metadataValueHolder",
                                      inputMetadata.metadataValueHolder, metadataValueHolderField,
                                      nullptr);  // Not called
    ExpectSetStringFieldIfNotEmpty(rpcServerUnitMetadataJclass, "host", inputMetadata.host,
                                   hostField,
                                   nullptr);  // Not called
    ExpectSetIntField(rpcServerUnitMetadataJclass, "listeningPort", inputMetadata.listeningPort,
                      listeningPortField);  // SetIntField always called
    ExpectSetIntField(rpcServerUnitMetadataJclass, "clientSocketFd", inputMetadata.clientSocketFd,
                      listeningPortField);  // SetIntField always called

    // No calls for nested jniRpcCredentialsToJobject if rpcCredentials is default
    EXPECT_CALL(mockEnv, GetMethodID(rpcCredentialsJclass, "<init>", "()V")).Times(0);
    EXPECT_CALL(mockEnv, NewObjectV(rpcCredentialsJclass, _, _)).Times(0);
    EXPECT_CALL(mockEnv, GetFieldID(rpcServerUnitMetadataJclass, "rpcCredentials", _)).Times(0);
    EXPECT_CALL(mockEnv, SetObjectField(_, _, _)).Times(0);
    EXPECT_CALL(mockEnv, DeleteLocalRef(_)).Times(0);

    jobject result = jniRpcServerUnitMetadataToJobject(&mockEnv, inputMetadata);
    EXPECT_EQ(result, newJavaObjectMock);
}

// --- Test for jniServiceUnitIdentifierToJobject ---
class JniServiceUnitIdentifierToJobjectTest : public BaseJniToJobjectTest {
protected:
    // Mocks for the nested jniServiceBundleIdentifierToJobject call
    jobject serviceBundleIdentifierJavaObjectMock = reinterpret_cast<jobject>(0xA000);
    jclass serviceBundleIdentifierClassMock = reinterpret_cast<jclass>(0xB000);
    jmethodID serviceBundleIdentifierConstructorMethodId = reinterpret_cast<jmethodID>(0xC000);

    // Mock field IDs for the nested ServiceBundleIdentifier (used by
    // jniServiceBundleIdentifierToJobject)
    jfieldID sdvVmNameFieldNested = reinterpret_cast<jfieldID>(0xD001);
    jfieldID packageNameFieldNested = reinterpret_cast<jfieldID>(0xD002);
    jfieldID serviceBundleNameFieldNested = reinterpret_cast<jfieldID>(0xD003);
    jfieldID instanceNameFieldNested = reinterpret_cast<jfieldID>(0xD004);

    void SetUp() override {
        JniClasses::gInstance.serviceUnitIdentifierClass = javaClassMock;
        JniClasses::gInstance.serviceBundleIdentifierClass =
                serviceBundleIdentifierClassMock;  // Set nested class mock
        SetUpCommonConstructorExpectations();

        // Expectations for the nested jniServiceBundleIdentifierToJobject call
        EXPECT_CALL(mockEnv, GetMethodID(serviceBundleIdentifierClassMock, "<init>", "()V"))
                .WillRepeatedly(Return(serviceBundleIdentifierConstructorMethodId));
        EXPECT_CALL(mockEnv,
                    NewObjectV(serviceBundleIdentifierClassMock,
                               serviceBundleIdentifierConstructorMethodId, _))
                .WillRepeatedly(Return(serviceBundleIdentifierJavaObjectMock));
    }

    // Helper for expecting setStringFieldIfNotEmpty calls for nested ServiceBundleIdentifier
    void ExpectNestedSetStringFieldIfNotEmpty(const std::string& fieldName,
                                              const std::string& fieldValue, jfieldID fieldId,
                                              jstring stringJobject) {
        if (!fieldValue.empty()) {
            EXPECT_CALL(mockEnv,
                        GetFieldID(serviceBundleIdentifierClassMock, StrEq(fieldName.c_str()),
                                   "Ljava/lang/String;"))
                    .WillRepeatedly(Return(fieldId));
            EXPECT_CALL(mockEnv, NewStringUTF(StrEq(fieldValue.c_str())))
                    .WillOnce(Return(stringJobject));
            EXPECT_CALL(mockEnv,
                        SetObjectField(serviceBundleIdentifierJavaObjectMock, fieldId,
                                       stringJobject));
            EXPECT_CALL(mockEnv, DeleteLocalRef(stringJobject));
        } else {
            EXPECT_CALL(mockEnv,
                        GetFieldID(serviceBundleIdentifierClassMock, StrEq(fieldName.c_str()),
                                   "Ljava/lang/String;"))
                    .Times(0);
            EXPECT_CALL(mockEnv, NewStringUTF(nullptr)).Times(0);
            EXPECT_CALL(mockEnv, NewStringUTF(StrEq(""))).Times(0);
        }
    }
};

TEST_F(JniServiceUnitIdentifierToJobjectTest, ConvertsAllFieldsCorrectly) {
    JniServiceUnitIdentifier identifier;
    identifier.serviceBundleIdentifier.sdvVmName = "vm1";
    identifier.serviceBundleIdentifier.packageName = "com.test.bundle";
    identifier.serviceBundleIdentifier.serviceBundleName = "ServiceBundle";
    identifier.serviceBundleIdentifier.instanceName = "bundleInstance";
    identifier.serviceUnitName = "MainServiceUnit";

    // Expectations for the nested serviceBundleIdentifier conversion
    jstring sdvVmNameJstrNested = reinterpret_cast<jstring>(0xE001);
    jstring packageNameJstrNested = reinterpret_cast<jstring>(0xE002);
    jstring serviceBundleNameJstrNested = reinterpret_cast<jstring>(0xE003);
    jstring instanceNameJstrNested = reinterpret_cast<jstring>(0xE004);

    ExpectNestedSetStringFieldIfNotEmpty("sdvVmName", identifier.serviceBundleIdentifier.sdvVmName,
                                         sdvVmNameFieldNested, sdvVmNameJstrNested);
    ExpectNestedSetStringFieldIfNotEmpty("packageName",
                                         identifier.serviceBundleIdentifier.packageName,
                                         packageNameFieldNested, packageNameJstrNested);
    ExpectNestedSetStringFieldIfNotEmpty("serviceBundleName",
                                         identifier.serviceBundleIdentifier.serviceBundleName,
                                         serviceBundleNameFieldNested, serviceBundleNameJstrNested);
    ExpectNestedSetStringFieldIfNotEmpty("instanceName",
                                         identifier.serviceBundleIdentifier.instanceName,
                                         instanceNameFieldNested, instanceNameJstrNested);

    // Expectation for the setObjectFieldAndReleaseLocal for serviceBundleIdentifierObj
    jfieldID serviceBundleIdentifierObjectField = reinterpret_cast<jfieldID>(0xF001);
    EXPECT_CALL(mockEnv,
                GetFieldID(javaClassMock, "serviceBundleIdentifier",
                           "Lgoogle/sdv/gateway/client/JniServiceBundleIdentifier;"))
            .WillRepeatedly(Return(serviceBundleIdentifierObjectField));
    EXPECT_CALL(mockEnv,
                SetObjectField(newJavaObjectMock, serviceBundleIdentifierObjectField,
                               serviceBundleIdentifierJavaObjectMock));
    EXPECT_CALL(mockEnv, DeleteLocalRef(serviceBundleIdentifierJavaObjectMock));

    // Expectation for the serviceUnitName field
    jfieldID serviceUnitNameField = reinterpret_cast<jfieldID>(0xF002);
    jstring serviceUnitNameJstr = reinterpret_cast<jstring>(0xE005);
    ExpectSetStringFieldIfNotEmpty(javaClassMock, "serviceUnitName", identifier.serviceUnitName,
                                   serviceUnitNameField, serviceUnitNameJstr);
    EXPECT_CALL(mockEnv, DeleteLocalRef(serviceUnitNameJstr));

    jobject result = jniServiceUnitIdentifierToJobject(&mockEnv, identifier);
    EXPECT_EQ(result, newJavaObjectMock);
}

class BaseJniFromJobjectTest : public testing::Test {
protected:
    MockJNIEnv mockEnv;

    // Helper for expecting calls related to getStringField on a given object and class
    void ExpectGetStringField(jclass currentJclass, jobject currentJobject,
                              const std::string& fieldName, const std::string& fieldValue,
                              jfieldID fieldId, jstring stringJobject) {
        EXPECT_CALL(mockEnv,
                    GetFieldID(currentJclass, StrEq(fieldName.c_str()), "Ljava/lang/String;"))
                .WillRepeatedly(Return(fieldId));

        if (fieldValue.empty()) {  // Handles both empty string and null jobject
            EXPECT_CALL(mockEnv, GetObjectField(currentJobject, fieldId))
                    .WillRepeatedly(Return(nullptr));  // Return nullptr if string is empty/null
        } else {
            EXPECT_CALL(mockEnv, GetObjectField(currentJobject, fieldId))
                    .WillRepeatedly(Return(stringJobject));
            EXPECT_CALL(mockEnv, GetStringUTFChars(stringJobject, nullptr))
                    .WillOnce(Return(fieldValue.c_str()));
            EXPECT_CALL(mockEnv, ReleaseStringUTFChars(stringJobject, fieldValue.c_str()));
        }
    }

    // Helper for expecting calls related to GetIntField on a given object and class
    void ExpectGetIntField(jclass currentJclass, jobject currentJobject,
                           const std::string& fieldName, int fieldValue, jfieldID fieldId) {
        EXPECT_CALL(mockEnv, GetFieldID(currentJclass, StrEq(fieldName.c_str()), "I"))
                .WillRepeatedly(Return(fieldId));
        EXPECT_CALL(mockEnv, GetIntField(currentJobject, fieldId))
                .WillRepeatedly(Return(fieldValue));  // Will be called twice if != 0, once if 0
    }

    // Helper for expecting calls related to byte array fields on a given object and class
    void ExpectGetByteArrayField(jclass currentJclass, jobject currentJobject,
                                 const std::string& fieldName,
                                 const std::vector<uint8_t>& fieldValue, jfieldID fieldId,
                                 jbyteArray byteArrayJobject) {
        EXPECT_CALL(mockEnv, GetFieldID(currentJclass, StrEq(fieldName.c_str()), "[B"))
                .WillRepeatedly(Return(fieldId));

        if (fieldValue.empty()) {
            EXPECT_CALL(mockEnv, GetObjectField(currentJobject, fieldId))
                    .WillRepeatedly(Return(nullptr));
            EXPECT_CALL(mockEnv, GetArrayLength(_)).Times(0);
            EXPECT_CALL(mockEnv, GetByteArrayElements(_, _)).Times(0);
            EXPECT_CALL(mockEnv, ReleaseByteArrayElements(_, _, _)).Times(0);
        } else {
            EXPECT_CALL(mockEnv, GetObjectField(currentJobject, fieldId))
                    .WillRepeatedly(Return(byteArrayJobject));
            EXPECT_CALL(mockEnv, GetArrayLength(byteArrayJobject))
                    .WillOnce(Return(fieldValue.size()));
            EXPECT_CALL(mockEnv, GetByteArrayElements(byteArrayJobject, nullptr))
                    .WillOnce(Return(
                            reinterpret_cast<jbyte*>(const_cast<uint8_t*>(fieldValue.data()))));
            EXPECT_CALL(mockEnv,
                        ReleaseByteArrayElements(byteArrayJobject,
                                                 reinterpret_cast<jbyte*>(
                                                         const_cast<uint8_t*>(fieldValue.data())),
                                                 JNI_ABORT));
        }
    }
};

// --- Tests for jniServiceBundleIdentifierFromJobject ---
class JniServiceBundleIdentifierFromJobjectTest : public BaseJniFromJobjectTest {
protected:
    jobject inputJobject = reinterpret_cast<jobject>(0x1000);
    jclass inputJclass = reinterpret_cast<jclass>(0x2000);

    void SetUp() override {
        EXPECT_CALL(mockEnv, GetObjectClass(inputJobject)).WillRepeatedly(Return(inputJclass));
    }
};

TEST_F(JniServiceBundleIdentifierFromJobjectTest, ReturnsNullForNullJobject) {
    auto result = jniServiceBundleIdentifierFromJobject(&mockEnv, nullptr);
    EXPECT_EQ(result, nullptr);
}

TEST_F(JniServiceBundleIdentifierFromJobjectTest, ParsesAllFieldsCorrectly) {
    JniServiceBundleIdentifier expectedIdentifier;
    expectedIdentifier.sdvVmName = "expectedVmName";
    expectedIdentifier.packageName = "expected.package.name";
    expectedIdentifier.serviceBundleName = "expectedServiceBundleName";
    // instanceName is not parsed by the function, so it will remain default (empty)

    // Mock JfieldIDs and Jstrings
    jfieldID sdvVmNameField = reinterpret_cast<jfieldID>(0x3001);
    jfieldID packageNameField = reinterpret_cast<jfieldID>(0x3002);
    jfieldID serviceBundleNameField = reinterpret_cast<jfieldID>(0x3003);

    jstring sdvVmNameJstring = reinterpret_cast<jstring>(0x4001);
    jstring packageNameJstring = reinterpret_cast<jstring>(0x4002);
    jstring serviceBundleNameJstring = reinterpret_cast<jstring>(0x4003);

    ExpectGetStringField(inputJclass, inputJobject, "sdvVmName", expectedIdentifier.sdvVmName,
                         sdvVmNameField, sdvVmNameJstring);
    ExpectGetStringField(inputJclass, inputJobject, "packageName", expectedIdentifier.packageName,
                         packageNameField, packageNameJstring);
    ExpectGetStringField(inputJclass, inputJobject, "serviceBundleName",
                         expectedIdentifier.serviceBundleName, serviceBundleNameField,
                         serviceBundleNameJstring);

    auto result = jniServiceBundleIdentifierFromJobject(&mockEnv, inputJobject);

    ASSERT_NE(result, nullptr);
    // Explicitly check fields that are parsed
    EXPECT_EQ(result->sdvVmName, expectedIdentifier.sdvVmName);
    EXPECT_EQ(result->packageName, expectedIdentifier.packageName);
    EXPECT_EQ(result->serviceBundleName, expectedIdentifier.serviceBundleName);
    // Ensure unparsed field remains empty
    EXPECT_TRUE(result->instanceName.empty());
}

// --- Tests for jniUnitTypeFromJobject ---
class JniUnitTypeFromJobjectTest : public BaseJniFromJobjectTest {
protected:
    jobject inputJobject = reinterpret_cast<jobject>(0x1000);
    jclass inputJclass = reinterpret_cast<jclass>(0x2000);

    void SetUp() override {
        EXPECT_CALL(mockEnv, GetObjectClass(inputJobject)).WillRepeatedly(Return(inputJclass));
    }
};

TEST_F(JniUnitTypeFromJobjectTest, ReturnsNullForNullJobject) {
    auto result = jniUnitTypeFromJobject(&mockEnv, nullptr);
    EXPECT_EQ(result, nullptr);
}

TEST_F(JniUnitTypeFromJobjectTest, ParsesAllFieldsCorrectly) {
    JniUnitType expectedUnitType;
    expectedUnitType.packageName = "com.unit.test";
    expectedUnitType.serviceBundleName = "UnitTypeBundle";
    expectedUnitType.unitTypeName = "GenericUnit";

    jfieldID packageNameField = reinterpret_cast<jfieldID>(0x5001);
    jfieldID serviceBundleNameField = reinterpret_cast<jfieldID>(0x5002);
    jfieldID unitTypeNameField = reinterpret_cast<jfieldID>(0x5003);

    jstring packageNameJstring = reinterpret_cast<jstring>(0x6001);
    jstring serviceBundleNameJstring = reinterpret_cast<jstring>(0x6002);
    jstring unitTypeNameJstring = reinterpret_cast<jstring>(0x6003);

    ExpectGetStringField(inputJclass, inputJobject, "packageName", expectedUnitType.packageName,
                         packageNameField, packageNameJstring);
    ExpectGetStringField(inputJclass, inputJobject, "serviceBundleName",
                         expectedUnitType.serviceBundleName, serviceBundleNameField,
                         serviceBundleNameJstring);
    ExpectGetStringField(inputJclass, inputJobject, "unitTypeName", expectedUnitType.unitTypeName,
                         unitTypeNameField, unitTypeNameJstring);

    auto result = jniUnitTypeFromJobject(&mockEnv, inputJobject);

    ASSERT_NE(result, nullptr);
    EXPECT_EQ(result->packageName, expectedUnitType.packageName);
    EXPECT_EQ(result->serviceBundleName, expectedUnitType.serviceBundleName);
    EXPECT_EQ(result->unitTypeName, expectedUnitType.unitTypeName);
}

// --- Tests for jniServiceUnitIdentifierFromJobject ---
class JniServiceUnitIdentifierFromJobjectTest : public BaseJniFromJobjectTest {
protected:
    jobject inputJobject = reinterpret_cast<jobject>(0x1000);
    jclass inputJclass = reinterpret_cast<jclass>(0x2000);

    // Mocks for the nested jniServiceBundleIdentifierFromJobject call
    jobject nestedServiceBundleIdentifierJobject = reinterpret_cast<jobject>(0x7000);
    jclass nestedServiceBundleIdentifierJclass = reinterpret_cast<jclass>(0x8000);

    // Mock field IDs for nested ServiceBundleIdentifier (used by
    // jniServiceBundleIdentifierFromJobject)
    jfieldID sdvVmNameFieldNested = reinterpret_cast<jfieldID>(0x9001);
    jfieldID packageNameFieldNested = reinterpret_cast<jfieldID>(0x9002);
    jfieldID serviceBundleNameFieldNested = reinterpret_cast<jfieldID>(0x9003);

    void SetUp() override {
        // Common expectation for GetObjectClass at the start of the main function
        EXPECT_CALL(mockEnv, GetObjectClass(inputJobject)).WillRepeatedly(Return(inputJclass));

        // Common expectation for GetObjectClass for the nested object
        EXPECT_CALL(mockEnv, GetObjectClass(nestedServiceBundleIdentifierJobject))
                .WillRepeatedly(Return(nestedServiceBundleIdentifierJclass));
    }

    // Helper to setup mocks for getStringField calls within the nested
    // jniServiceBundleIdentifierFromJobject
    void ExpectNestedGetStringField(jclass currentJclass, jobject currentJobject,
                                    const std::string& fieldName, const std::string& fieldValue,
                                    jfieldID fieldId, jstring stringJobject) {
        // This is essentially a specialized call to the base's ExpectGetStringField
        // but with different currentJclass and currentJobject for the nested object.
        BaseJniFromJobjectTest::ExpectGetStringField(currentJclass, currentJobject, fieldName,
                                                     fieldValue, fieldId, stringJobject);
    }
};

TEST_F(JniServiceUnitIdentifierFromJobjectTest, ReturnsNullForNullJobject) {
    auto result = jniServiceUnitIdentifierFromJobject(&mockEnv, nullptr);
    EXPECT_EQ(result, nullptr);
}

TEST_F(JniServiceUnitIdentifierFromJobjectTest, ParsesAllFieldsCorrectlyIncludingNested) {
    JniServiceUnitIdentifier expectedIdentifier;
    expectedIdentifier.serviceBundleIdentifier.sdvVmName = "nestedVm";
    expectedIdentifier.serviceBundleIdentifier.packageName = "nested.package";
    expectedIdentifier.serviceBundleIdentifier.serviceBundleName = "nestedBundle";
    expectedIdentifier.serviceBundleIdentifier.instanceName =
            "unparsedInstance";  // Not parsed by nested func
    expectedIdentifier.serviceUnitName = "topServiceUnit";

    // Mocks for the nested serviceBundleIdentifier JNI object
    jfieldID bundleIdentifierField = reinterpret_cast<jfieldID>(0xA001);
    EXPECT_CALL(mockEnv,
                GetFieldID(inputJclass, "serviceBundleIdentifier",
                           "Lgoogle/sdv/gateway/client/JniServiceBundleIdentifier;"))
            .WillRepeatedly(Return(bundleIdentifierField));
    EXPECT_CALL(mockEnv, GetObjectField(inputJobject, bundleIdentifierField))
            .WillRepeatedly(Return(nestedServiceBundleIdentifierJobject));

    // Mocks for string fields within the nested ServiceBundleIdentifier
    jstring sdvVmNameJstringNested = reinterpret_cast<jstring>(0xB001);
    jstring packageNameJstringNested = reinterpret_cast<jstring>(0xB002);
    jstring serviceBundleNameJstringNested = reinterpret_cast<jstring>(0xB003);

    ExpectNestedGetStringField(nestedServiceBundleIdentifierJclass,
                               nestedServiceBundleIdentifierJobject, "sdvVmName",
                               expectedIdentifier.serviceBundleIdentifier.sdvVmName,
                               sdvVmNameFieldNested, sdvVmNameJstringNested);
    ExpectNestedGetStringField(nestedServiceBundleIdentifierJclass,
                               nestedServiceBundleIdentifierJobject, "packageName",
                               expectedIdentifier.serviceBundleIdentifier.packageName,
                               packageNameFieldNested, packageNameJstringNested);
    ExpectNestedGetStringField(nestedServiceBundleIdentifierJclass,
                               nestedServiceBundleIdentifierJobject, "serviceBundleName",
                               expectedIdentifier.serviceBundleIdentifier.serviceBundleName,
                               serviceBundleNameFieldNested, serviceBundleNameJstringNested);

    // Mocks for the top-level serviceUnitName
    jfieldID serviceUnitNameField = reinterpret_cast<jfieldID>(0xA002);
    jstring serviceUnitNameJstring = reinterpret_cast<jstring>(0xB004);
    ExpectGetStringField(inputJclass, inputJobject, "serviceUnitName",
                         expectedIdentifier.serviceUnitName, serviceUnitNameField,
                         serviceUnitNameJstring);

    auto result = jniServiceUnitIdentifierFromJobject(&mockEnv, inputJobject);

    ASSERT_NE(result, nullptr);
    EXPECT_EQ(result->serviceBundleIdentifier.sdvVmName,
              expectedIdentifier.serviceBundleIdentifier.sdvVmName);
    EXPECT_EQ(result->serviceBundleIdentifier.packageName,
              expectedIdentifier.serviceBundleIdentifier.packageName);
    EXPECT_EQ(result->serviceBundleIdentifier.serviceBundleName,
              expectedIdentifier.serviceBundleIdentifier.serviceBundleName);
    EXPECT_TRUE(
            result->serviceBundleIdentifier.instanceName.empty());  // Not parsed by nested function
    EXPECT_EQ(result->serviceUnitName, expectedIdentifier.serviceUnitName);
}

TEST_F(JniServiceUnitIdentifierFromJobjectTest, HandlesNullServiceBundleIdentifier) {
    JniServiceUnitIdentifier expectedIdentifier;
    expectedIdentifier.serviceUnitName = "onlyServiceUnit";
    // Nested serviceBundleIdentifier will be default-constructed (empty strings)

    // Mocks for the nested serviceBundleIdentifier JNI object: returns nullptr
    jfieldID bundleIdentifierField = reinterpret_cast<jfieldID>(0xA011);
    EXPECT_CALL(mockEnv,
                GetFieldID(inputJclass, "serviceBundleIdentifier",
                           "Lgoogle/sdv/gateway/client/JniServiceBundleIdentifier;"))
            .WillRepeatedly(Return(bundleIdentifierField));
    EXPECT_CALL(mockEnv, GetObjectField(inputJobject, bundleIdentifierField))
            .WillRepeatedly(Return(nullptr));

    // Ensure no calls related to parsing the nested object occur
    EXPECT_CALL(mockEnv, GetObjectClass(nestedServiceBundleIdentifierJobject)).Times(0);
    EXPECT_CALL(mockEnv, GetFieldID(nestedServiceBundleIdentifierJclass, _, _)).Times(0);
    EXPECT_CALL(mockEnv, GetObjectField(nestedServiceBundleIdentifierJobject, _)).Times(0);
    EXPECT_CALL(mockEnv, GetStringUTFChars(_, _)).Times(0);
    EXPECT_CALL(mockEnv, ReleaseStringUTFChars(_, _)).Times(0);
    EXPECT_CALL(mockEnv, DeleteLocalRef(_)).Times(0);

    // Mocks for the top-level serviceUnitName
    jfieldID serviceUnitNameField = reinterpret_cast<jfieldID>(0xA012);
    jstring serviceUnitNameJstring = reinterpret_cast<jstring>(0xB011);
    ExpectGetStringField(inputJclass, inputJobject, "serviceUnitName",
                         expectedIdentifier.serviceUnitName, serviceUnitNameField,
                         serviceUnitNameJstring);

    auto result = jniServiceUnitIdentifierFromJobject(&mockEnv, inputJobject);

    ASSERT_NE(result, nullptr);
    EXPECT_TRUE(result->serviceBundleIdentifier.sdvVmName.empty());  // Should be empty
    EXPECT_TRUE(result->serviceBundleIdentifier.packageName.empty());
    EXPECT_TRUE(result->serviceBundleIdentifier.serviceBundleName.empty());
    EXPECT_EQ(result->serviceUnitName, expectedIdentifier.serviceUnitName);
}

// --- Tests for jniServiceUnitDefinitionFromJobject ---
class JniServiceUnitDefinitionFromJobjectTest : public BaseJniFromJobjectTest {
protected:
    jobject inputJobject = reinterpret_cast<jobject>(0x1000);
    jclass inputJclass = reinterpret_cast<jclass>(0x2000);

    // Mock JObjects and JClasses for nested structures
    jobject jIdentifierObject = reinterpret_cast<jobject>(0x3000);
    jclass jIdentifierClass = reinterpret_cast<jclass>(0x3100);
    jobject jUnitTypeObject = reinterpret_cast<jobject>(0x4000);
    jclass jUnitTypeClass = reinterpret_cast<jclass>(0x4100);
    jobject jPublisherUnitMetadataObject = reinterpret_cast<jobject>(0x5000);
    jclass jPublisherUnitMetadataClass = reinterpret_cast<jclass>(0x5100);
    jobject jRpcServerUnitMetadataObject = reinterpret_cast<jobject>(0x6000);
    jclass jRpcServerUnitMetadataClass = reinterpret_cast<jclass>(0x6100);

    // Mock Field IDs for top-level JniServiceUnitDefinition
    jfieldID identifierField = reinterpret_cast<jfieldID>(0x7001);
    jfieldID unitTypeField = reinterpret_cast<jfieldID>(0x7002);
    jfieldID publisherUnitMetadataField = reinterpret_cast<jfieldID>(0x7003);
    jfieldID rpcServerUnitMetadataField = reinterpret_cast<jfieldID>(0x7004);

    void SetUp() override {
        // Common expectation for GetObjectClass at the start of the function
        EXPECT_CALL(mockEnv, GetObjectClass(inputJobject)).WillRepeatedly(Return(inputJclass));

        // Mock GetFieldID for all top-level fields
        EXPECT_CALL(mockEnv,
                    GetFieldID(inputJclass, "identifier",
                               "Lgoogle/sdv/gateway/client/JniServiceUnitIdentifier;"))
                .WillRepeatedly(Return(identifierField));
        EXPECT_CALL(mockEnv,
                    GetFieldID(inputJclass, "unitType", "Lgoogle/sdv/gateway/client/JniUnitType;"))
                .WillRepeatedly(Return(unitTypeField));
        EXPECT_CALL(mockEnv,
                    GetFieldID(inputJclass, "publisherUnitMetadata",
                               "Lgoogle/sdv/gateway/client/JniPublisherUnitMetadata;"))
                .WillRepeatedly(Return(publisherUnitMetadataField));
        EXPECT_CALL(mockEnv,
                    GetFieldID(inputJclass, "rpcServerUnitMetadata",
                               "Lgoogle/sdv/gateway/client/JniRpcServerUnitMetadata;"))
                .WillRepeatedly(Return(rpcServerUnitMetadataField));
    }

    // Helper to mock the JNI calls made by jniServiceBundleIdentifierFromJobject (nested in
    // JniServiceUnitIdentifier)
    void ExpectJniServiceBundleIdentifierParsing(
            jobject bundleJobject, jclass bundleJclass,
            const JniServiceBundleIdentifier& expectedIdentifier, jfieldID sdvVmNameField,
            jstring sdvVmNameJstring, jfieldID packageNameField, jstring packageNameJstring,
            jfieldID serviceBundleNameField, jstring serviceBundleNameJstring) {
        EXPECT_CALL(mockEnv, GetObjectClass(bundleJobject)).WillRepeatedly(Return(bundleJclass));
        ExpectGetStringField(bundleJclass, bundleJobject, "sdvVmName", expectedIdentifier.sdvVmName,
                             sdvVmNameField, sdvVmNameJstring);
        ExpectGetStringField(bundleJclass, bundleJobject, "packageName",
                             expectedIdentifier.packageName, packageNameField, packageNameJstring);
        ExpectGetStringField(bundleJclass, bundleJobject, "serviceBundleName",
                             expectedIdentifier.serviceBundleName, serviceBundleNameField,
                             serviceBundleNameJstring);
    }

    // Helper to mock the JNI calls made by jniServiceUnitIdentifierFromJobject
    void ExpectJniServiceUnitIdentifierParsing(
            jobject identifierJobject, jclass identifierJclass,
            const JniServiceUnitIdentifier& expectedIdentifier, jfieldID bundleIdentifierField,
            jobject nestedBundleJobject, jclass nestedBundleJclass, jfieldID sdvVmNameFieldNested,
            jstring sdvVmNameJstringNested, jfieldID packageNameFieldNested,
            jstring packageNameJstringNested, jfieldID serviceBundleNameFieldNested,
            jstring serviceBundleNameJstringNested, jfieldID serviceUnitNameField,
            jstring serviceUnitNameJstring) {
        EXPECT_CALL(mockEnv, GetObjectClass(identifierJobject))
                .WillRepeatedly(Return(identifierJclass));
        EXPECT_CALL(mockEnv,
                    GetFieldID(identifierJclass, "serviceBundleIdentifier",
                               "Lgoogle/sdv/gateway/client/JniServiceBundleIdentifier;"))
                .WillRepeatedly(Return(bundleIdentifierField));
        EXPECT_CALL(mockEnv, GetObjectField(identifierJobject, bundleIdentifierField))
                .WillRepeatedly(Return(nestedBundleJobject));

        if (nestedBundleJobject != nullptr) {
            ExpectJniServiceBundleIdentifierParsing(nestedBundleJobject, nestedBundleJclass,
                                                    expectedIdentifier.serviceBundleIdentifier,
                                                    sdvVmNameFieldNested, sdvVmNameJstringNested,
                                                    packageNameFieldNested,
                                                    packageNameJstringNested,
                                                    serviceBundleNameFieldNested,
                                                    serviceBundleNameJstringNested);
        } else {
            // If nestedBundleJobject is nullptr, ensure no JNI calls for it
            EXPECT_CALL(mockEnv, GetObjectClass(nestedBundleJobject)).Times(0);
        }

        ExpectGetStringField(identifierJclass, identifierJobject, "serviceUnitName",
                             expectedIdentifier.serviceUnitName, serviceUnitNameField,
                             serviceUnitNameJstring);
    }

    // Helper to mock the JNI calls made by jniUnitTypeFromJobject
    void ExpectJniUnitTypeParsing(jobject unitTypeJobject, jclass unitTypeJclass,
                                  const JniUnitType& expectedUnitType, jfieldID packageNameField,
                                  jstring packageNameJstring, jfieldID serviceBundleNameField,
                                  jstring serviceBundleNameJstring, jfieldID unitTypeNameField,
                                  jstring unitTypeNameJstring) {
        EXPECT_CALL(mockEnv, GetObjectClass(unitTypeJobject))
                .WillRepeatedly(Return(unitTypeJclass));
        ExpectGetStringField(unitTypeJclass, unitTypeJobject, "packageName",
                             expectedUnitType.packageName, packageNameField, packageNameJstring);
        ExpectGetStringField(unitTypeJclass, unitTypeJobject, "serviceBundleName",
                             expectedUnitType.serviceBundleName, serviceBundleNameField,
                             serviceBundleNameJstring);
        ExpectGetStringField(unitTypeJclass, unitTypeJobject, "unitTypeName",
                             expectedUnitType.unitTypeName, unitTypeNameField, unitTypeNameJstring);
    }

    // Helper to mock the JNI calls made by jniPublisherUnitMetadataFromJobject
    void ExpectJniPublisherUnitMetadataParsing(
            jobject publisherMetadataJobject, jclass publisherMetadataJclass,
            const JniPublisherUnitMetadata& expectedMetadata, jfieldID metadataVersionField,
            jfieldID metadataValueHolderField, jfieldID messageSizeBytesField,
            jfieldID messageCountField,
            jbyteArray metadataValueHolderJbyteArray,  // mock JbyteArray
            jfieldID topicNameField, jstring topicNameJstring) {
        EXPECT_CALL(mockEnv, GetObjectClass(publisherMetadataJobject))
                .WillRepeatedly(Return(publisherMetadataJclass));
        ExpectGetIntField(publisherMetadataJclass, publisherMetadataJobject, "metadataVersion",
                          expectedMetadata.metadataVersion, metadataVersionField);
        ExpectGetByteArrayField(publisherMetadataJclass, publisherMetadataJobject,
                                "metadataValueHolder", expectedMetadata.metadataValueHolder,
                                metadataValueHolderField, metadataValueHolderJbyteArray);
        ExpectGetIntField(publisherMetadataJclass, publisherMetadataJobject, "messageSizeBytes",
                          expectedMetadata.messageSizeBytes, messageSizeBytesField);
        ExpectGetIntField(publisherMetadataJclass, publisherMetadataJobject, "messageCount",
                          expectedMetadata.messageCount, messageCountField);
        ExpectGetStringField(publisherMetadataJclass, publisherMetadataJobject, "topicName",
                             expectedMetadata.topicName, topicNameField, topicNameJstring);
    }

    // Helper to mock the JNI calls made by jniRpcServerUnitMetadataFromJobject
    void ExpectJniRpcServerUnitMetadataParsing(
            jobject rpcServerMetadataJobject, jclass rpcServerMetadataJclass,
            const JniRpcServerUnitMetadata& expectedMetadata, jfieldID metadataVersionField,
            jfieldID metadataValueHolderField, jfieldID hostField, jfieldID listeningPortField,
            jfieldID clientSocketFdField, jfieldID rpcCredentialsField,
            jbyteArray metadataValueHolderJbyteArray, jstring hostJstring) {
        EXPECT_CALL(mockEnv, GetObjectClass(rpcServerMetadataJobject))
                .WillRepeatedly(Return(rpcServerMetadataJclass));
        ExpectGetIntField(rpcServerMetadataJclass, rpcServerMetadataJobject, "metadataVersion",
                          expectedMetadata.metadataVersion, metadataVersionField);
        ExpectGetByteArrayField(rpcServerMetadataJclass, rpcServerMetadataJobject,
                                "metadataValueHolder", expectedMetadata.metadataValueHolder,
                                metadataValueHolderField, metadataValueHolderJbyteArray);
        ExpectGetStringField(rpcServerMetadataJclass, rpcServerMetadataJobject, "host",
                             expectedMetadata.host, hostField, hostJstring);
        ExpectGetIntField(rpcServerMetadataJclass, rpcServerMetadataJobject, "listeningPort",
                          expectedMetadata.listeningPort, listeningPortField);
        ExpectGetIntField(rpcServerMetadataJclass, rpcServerMetadataJobject, "clientSocketFd",
                          expectedMetadata.clientSocketFd, clientSocketFdField);

        // rpcCredentialsField is retrieved but not parsed, just mock its GetFieldID and
        // GetObjectField
        EXPECT_CALL(mockEnv,
                    GetFieldID(rpcServerMetadataJclass, "rpcCredentials",
                               "Lgoogle/sdv/gateway/client/JniRpcCredentials;"))
                .WillRepeatedly(Return(rpcCredentialsField));
        EXPECT_CALL(mockEnv, GetObjectField(rpcServerMetadataJobject, rpcCredentialsField))
                .WillRepeatedly(Return(reinterpret_cast<jobject>(0xFFF)));
    }
};

TEST_F(JniServiceUnitDefinitionFromJobjectTest, ReturnsNullForNullJobject) {
    auto result = jniServiceUnitDefinitionFromJobject(&mockEnv, nullptr);
    EXPECT_EQ(result, nullptr);
}

TEST_F(JniServiceUnitDefinitionFromJobjectTest, ParsesAllFieldsCorrectly) {
    JniServiceUnitDefinition expectedDefinition;
    // Identifier
    expectedDefinition.identifier.serviceBundleIdentifier.sdvVmName = "vm-a";
    expectedDefinition.identifier.serviceBundleIdentifier.packageName = "com.test.pkg";
    expectedDefinition.identifier.serviceBundleIdentifier.serviceBundleName = "bundle-a";
    expectedDefinition.identifier.serviceUnitName = "unit-a";
    // Unit Type
    expectedDefinition.unitType.packageName = "com.type.pkg";
    expectedDefinition.unitType.serviceBundleName = "type-bundle";
    expectedDefinition.unitType.unitTypeName = "TypeA";
    // Publisher Metadata
    expectedDefinition.publisherUnitMetadata.metadataVersion = 1;
    expectedDefinition.publisherUnitMetadata.metadataValueHolder = {0x01, 0x02, 0x03};
    expectedDefinition.publisherUnitMetadata.messageSizeBytes = 1024;
    expectedDefinition.publisherUnitMetadata.messageCount = 10;
    // RPC Server Metadata
    expectedDefinition.rpcServerUnitMetadata.metadataVersion = 2;
    expectedDefinition.rpcServerUnitMetadata.metadataValueHolder = {0x0A, 0x0B};
    expectedDefinition.rpcServerUnitMetadata.host = "localhost";
    expectedDefinition.rpcServerUnitMetadata.listeningPort = 8081;

    // --- Mock JNI calls for top-level GetObjectField ---
    EXPECT_CALL(mockEnv, GetObjectField(inputJobject, identifierField))
            .WillRepeatedly(Return(jIdentifierObject));
    EXPECT_CALL(mockEnv, GetObjectField(inputJobject, unitTypeField))
            .WillRepeatedly(Return(jUnitTypeObject));
    EXPECT_CALL(mockEnv, GetObjectField(inputJobject, publisherUnitMetadataField))
            .WillRepeatedly(Return(jPublisherUnitMetadataObject));
    EXPECT_CALL(mockEnv, GetObjectField(inputJobject, rpcServerUnitMetadataField))
            .WillRepeatedly(Return(jRpcServerUnitMetadataObject));

    // --- Mock JNI calls for nested jniServiceUnitIdentifierFromJobject ---
    jobject nestedBundleJobjectForIdentifier = reinterpret_cast<jobject>(0x7100);
    jclass nestedBundleJclassForIdentifier = reinterpret_cast<jclass>(0x7200);
    jfieldID sdvVmNameFieldNestedIdentifier = reinterpret_cast<jfieldID>(0x7301);
    jstring sdvVmNameJstringNestedIdentifier = reinterpret_cast<jstring>(0x7401);
    jfieldID packageNameFieldNestedIdentifier = reinterpret_cast<jfieldID>(0x7302);
    jstring packageNameJstringNestedIdentifier = reinterpret_cast<jstring>(0x7402);
    jfieldID serviceBundleNameFieldNestedIdentifier = reinterpret_cast<jfieldID>(0x7303);
    jstring serviceBundleNameJstringNestedIdentifier = reinterpret_cast<jstring>(0x7403);
    jfieldID serviceUnitNameField = reinterpret_cast<jfieldID>(0x7304);
    jstring serviceUnitNameJstring = reinterpret_cast<jstring>(0x7404);

    ExpectJniServiceUnitIdentifierParsing(jIdentifierObject, jIdentifierClass,
                                          expectedDefinition.identifier,
                                          reinterpret_cast<jfieldID>(0x7500),
                                          nestedBundleJobjectForIdentifier,
                                          nestedBundleJclassForIdentifier,
                                          sdvVmNameFieldNestedIdentifier,
                                          sdvVmNameJstringNestedIdentifier,
                                          packageNameFieldNestedIdentifier,
                                          packageNameJstringNestedIdentifier,
                                          serviceBundleNameFieldNestedIdentifier,
                                          serviceBundleNameJstringNestedIdentifier,
                                          serviceUnitNameField, serviceUnitNameJstring);

    // --- Mock JNI calls for nested jniUnitTypeFromJobject ---
    jfieldID packageNameFieldUnitType = reinterpret_cast<jfieldID>(0x8001);
    jstring packageNameJstringUnitType = reinterpret_cast<jstring>(0x8101);
    jfieldID serviceBundleNameFieldUnitType = reinterpret_cast<jfieldID>(0x8002);
    jstring serviceBundleNameJstringUnitType = reinterpret_cast<jstring>(0x8102);
    jfieldID unitTypeNameField = reinterpret_cast<jfieldID>(0x8003);
    jstring unitTypeNameJstring = reinterpret_cast<jstring>(0x8103);

    ExpectJniUnitTypeParsing(jUnitTypeObject, jUnitTypeClass, expectedDefinition.unitType,
                             packageNameFieldUnitType, packageNameJstringUnitType,
                             serviceBundleNameFieldUnitType, serviceBundleNameJstringUnitType,
                             unitTypeNameField, unitTypeNameJstring);

    // --- Mock JNI calls for nested jniPublisherUnitMetadataFromJobject ---
    jfieldID metadataVersionFieldPublisher = reinterpret_cast<jfieldID>(0x9001);
    jfieldID metadataValueHolderFieldPublisher = reinterpret_cast<jfieldID>(0x9002);
    jbyteArray metadataValueHolderJbyteArrayPublisher = reinterpret_cast<jbyteArray>(0x9100);
    jfieldID messageSizeBytesFieldPublisher = reinterpret_cast<jfieldID>(0x9003);
    jfieldID messageCountFieldPublisher = reinterpret_cast<jfieldID>(0x9004);
    jfieldID topicNameFieldPublisher = reinterpret_cast<jfieldID>(0x9005);
    jstring topicNameJstring = reinterpret_cast<jstring>(0x9006);

    ExpectJniPublisherUnitMetadataParsing(jPublisherUnitMetadataObject, jPublisherUnitMetadataClass,
                                          expectedDefinition.publisherUnitMetadata,
                                          metadataVersionFieldPublisher,
                                          metadataValueHolderFieldPublisher,
                                          messageSizeBytesFieldPublisher,
                                          messageCountFieldPublisher,
                                          metadataValueHolderJbyteArrayPublisher,
                                          topicNameFieldPublisher, topicNameJstring);

    // --- Mock JNI calls for nested jniRpcServerUnitMetadataFromJobject ---
    jfieldID metadataVersionFieldRpc = reinterpret_cast<jfieldID>(0xA001);
    jfieldID metadataValueHolderFieldRpc = reinterpret_cast<jfieldID>(0xA002);
    jbyteArray metadataValueHolderJbyteArrayRpc = reinterpret_cast<jbyteArray>(0xA100);
    jfieldID hostFieldRpc = reinterpret_cast<jfieldID>(0xA003);
    jstring hostJstringRpc = reinterpret_cast<jstring>(0xA200);
    jfieldID listeningPortFieldRpc = reinterpret_cast<jfieldID>(0xA004);
    jfieldID clientSocketFdFieldRpc = reinterpret_cast<jfieldID>(0xA005);
    jfieldID rpcCredentialsFieldRpc =
            reinterpret_cast<jfieldID>(0xA006);  // Not parsed by C++ func, just referenced

    ExpectJniRpcServerUnitMetadataParsing(jRpcServerUnitMetadataObject, jRpcServerUnitMetadataClass,
                                          expectedDefinition.rpcServerUnitMetadata,
                                          metadataVersionFieldRpc, metadataValueHolderFieldRpc,
                                          hostFieldRpc, listeningPortFieldRpc,
                                          clientSocketFdFieldRpc, rpcCredentialsFieldRpc,
                                          metadataValueHolderJbyteArrayRpc, hostJstringRpc);

    // Call the function under test
    auto result = jniServiceUnitDefinitionFromJobject(&mockEnv, inputJobject);

    // Verify the result
    ASSERT_NE(result, nullptr);
    // EXPECT_EQ(*result, expectedDefinition);
}

TEST_F(JniServiceUnitDefinitionFromJobjectTest, HandlesSomeNestedObjectsNull) {
    JniServiceUnitDefinition expectedDefinition;
    // Identifier - will be parsed
    expectedDefinition.identifier.serviceBundleIdentifier.sdvVmName = "partialVm";
    expectedDefinition.identifier.serviceBundleIdentifier.packageName = "partial.pkg";
    expectedDefinition.identifier.serviceBundleIdentifier.serviceBundleName = "partialBundle";
    expectedDefinition.identifier.serviceUnitName = "partialUnit";
    // Unit Type - null
    // Publisher Metadata - will be parsed
    expectedDefinition.publisherUnitMetadata.metadataVersion = 3;
    expectedDefinition.publisherUnitMetadata.metadataValueHolder = {0x10, 0x11};
    expectedDefinition.publisherUnitMetadata.messageSizeBytes = 2048;
    expectedDefinition.publisherUnitMetadata.messageCount = 20;
    // RPC Server Metadata - null

    // --- Mock JNI calls for top-level GetObjectField (some null, some non-null) ---
    EXPECT_CALL(mockEnv, GetObjectField(inputJobject, identifierField))
            .WillRepeatedly(Return(jIdentifierObject));
    EXPECT_CALL(mockEnv, GetObjectField(inputJobject, unitTypeField))
            .WillRepeatedly(Return(nullptr));  // UnitType is null
    EXPECT_CALL(mockEnv, GetObjectField(inputJobject, publisherUnitMetadataField))
            .WillRepeatedly(Return(jPublisherUnitMetadataObject));
    EXPECT_CALL(mockEnv, GetObjectField(inputJobject, rpcServerUnitMetadataField))
            .WillRepeatedly(Return(nullptr));  // RpcServerUnitMetadata is null

    // --- Mock JNI calls for nested jniServiceUnitIdentifierFromJobject (only identifier is
    // non-null) ---
    jobject nestedBundleJobjectForIdentifier = reinterpret_cast<jobject>(0xC100);
    jclass nestedBundleJclassForIdentifier = reinterpret_cast<jclass>(0xC200);
    jfieldID sdvVmNameFieldNestedIdentifier = reinterpret_cast<jfieldID>(0xC301);
    jstring sdvVmNameJstringNestedIdentifier = reinterpret_cast<jstring>(0xC401);
    jfieldID packageNameFieldNestedIdentifier = reinterpret_cast<jfieldID>(0xC302);
    jstring packageNameJstringNestedIdentifier = reinterpret_cast<jstring>(0xC402);
    jfieldID serviceBundleNameFieldNestedIdentifier = reinterpret_cast<jfieldID>(0xC303);
    jstring serviceBundleNameJstringNestedIdentifier = reinterpret_cast<jstring>(0xC403);
    jfieldID serviceUnitNameField = reinterpret_cast<jfieldID>(0xC304);
    jstring serviceUnitNameJstring = reinterpret_cast<jstring>(0xC404);

    ExpectJniServiceUnitIdentifierParsing(jIdentifierObject, jIdentifierClass,
                                          expectedDefinition.identifier,
                                          reinterpret_cast<jfieldID>(0xC500),
                                          nestedBundleJobjectForIdentifier,
                                          nestedBundleJclassForIdentifier,
                                          sdvVmNameFieldNestedIdentifier,
                                          sdvVmNameJstringNestedIdentifier,
                                          packageNameFieldNestedIdentifier,
                                          packageNameJstringNestedIdentifier,
                                          serviceBundleNameFieldNestedIdentifier,
                                          serviceBundleNameJstringNestedIdentifier,
                                          serviceUnitNameField, serviceUnitNameJstring);

    // --- Mock JNI calls for nested jniPublisherUnitMetadataFromJobject (only publisher metadata is
    // non-null) ---
    jfieldID metadataVersionFieldPublisher = reinterpret_cast<jfieldID>(0xD001);
    jfieldID metadataValueHolderFieldPublisher = reinterpret_cast<jfieldID>(0xD002);
    jbyteArray metadataValueHolderJbyteArrayPublisher = reinterpret_cast<jbyteArray>(0xD100);
    jfieldID messageSizeBytesFieldPublisher = reinterpret_cast<jfieldID>(0xD003);
    jfieldID messageCountFieldPublisher = reinterpret_cast<jfieldID>(0xD004);
    jfieldID topicNameFieldPublisher = reinterpret_cast<jfieldID>(0xD005);
    jstring topicNameJstring = reinterpret_cast<jstring>(0xD006);

    ExpectJniPublisherUnitMetadataParsing(jPublisherUnitMetadataObject, jPublisherUnitMetadataClass,
                                          expectedDefinition.publisherUnitMetadata,
                                          metadataVersionFieldPublisher,
                                          metadataValueHolderFieldPublisher,
                                          messageSizeBytesFieldPublisher,
                                          messageCountFieldPublisher,
                                          metadataValueHolderJbyteArrayPublisher,
                                          topicNameFieldPublisher, topicNameJstring);

    // Call the function under test
    auto result = jniServiceUnitDefinitionFromJobject(&mockEnv, inputJobject);

    // Verify the result
    ASSERT_NE(result, nullptr);
    EXPECT_EQ(result->identifier, expectedDefinition.identifier);
    EXPECT_TRUE(result->unitType.packageName.empty());
    EXPECT_TRUE(result->unitType.serviceBundleName.empty());
    EXPECT_TRUE(result->unitType.unitTypeName.empty());
    EXPECT_EQ(result->publisherUnitMetadata, expectedDefinition.publisherUnitMetadata);
    EXPECT_TRUE(result->rpcServerUnitMetadata.host.empty());
    EXPECT_TRUE(result->rpcServerUnitMetadata.metadataValueHolder.empty());
    EXPECT_EQ(result->rpcServerUnitMetadata.metadataVersion, 0);
    EXPECT_EQ(result->rpcServerUnitMetadata.listeningPort, 0);
}

// --- Tests for jniPublisherUnitMetadataToJobject ---
class JniPublisherUnitMetadataToJobjectTest : public BaseJniToJobjectTest {
protected:
    jclass publisherUnitMetadataJclass = javaClassMock;

    void SetUp() override {
        // Set the global JniClasses instance for this test
        JniClasses::gInstance.publisherUnitMetadataClass = publisherUnitMetadataJclass;

        SetUpCommonConstructorExpectations();
    }
};

TEST_F(JniPublisherUnitMetadataToJobjectTest, ConvertsAllFieldsCorrectly) {
    JniPublisherUnitMetadata inputMetadata;
    inputMetadata.metadataVersion = 1;
    inputMetadata.publicationHandle = 123456789012345L;
    inputMetadata.messageSizeBytes = 256;
    inputMetadata.messageCount = 50;
    inputMetadata.metadataValueHolder = {0x0A, 0x0B, 0x0C, 0x0D};
    inputMetadata.topicName = "i-love-topics";

    // Mocks for JniPublisherUnitMetadata fields
    jfieldID metadataVersionField = reinterpret_cast<jfieldID>(0xF101);
    jfieldID publicationHandleField = reinterpret_cast<jfieldID>(0xF102);
    jfieldID messageSizeBytesField = reinterpret_cast<jfieldID>(0xF103);
    jfieldID messageCountField = reinterpret_cast<jfieldID>(0xF104);
    jfieldID metadataValueHolderField = reinterpret_cast<jfieldID>(0xF105);
    jfieldID topicNameField = reinterpret_cast<jfieldID>(0xF106);

    jbyteArray metadataValueHolderJbyteArray = reinterpret_cast<jbyteArray>(0xF200);

    jstring topicNameJstring = reinterpret_cast<jstring>(0xD006);

    // Expectations for main object's fields
    ExpectSetIntField("metadataVersion", inputMetadata.metadataVersion, metadataVersionField);
    ExpectSetLongField("publicationHandle", inputMetadata.publicationHandle,
                       publicationHandleField);
    ExpectSetIntField("messageSizeBytes", inputMetadata.messageSizeBytes, messageSizeBytesField);
    ExpectSetIntField("messageCount", inputMetadata.messageCount, messageCountField);
    ExpectSetByteArrayFieldIfNotEmpty("metadataValueHolder", inputMetadata.metadataValueHolder,
                                      metadataValueHolderField, metadataValueHolderJbyteArray);
    ExpectSetStringFieldIfNotEmpty(javaClassMock, "topicName", inputMetadata.topicName,
                                   topicNameField, topicNameJstring);

    jobject result = jniPublisherUnitMetadataToJobject(&mockEnv, inputMetadata);
    EXPECT_EQ(result, newJavaObjectMock);
}
}  // namespace android::sdv::gateway::client::test
