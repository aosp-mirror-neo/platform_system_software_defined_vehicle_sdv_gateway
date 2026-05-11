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

using aidl::google::sdv::gateway::SdvGatewayStatusCode;
using ::testing::_;
using ::testing::AtMost;
using ::testing::ByMove;
using ::testing::DoAll;
using ::testing::Eq;
using ::testing::Field;
using ::testing::FieldsAre;
using ::testing::IsEmpty;
using ::testing::IsNull;
using ::testing::MockFunction;
using ::testing::NotNull;
using ::testing::Optional;
using ::testing::Pointer;
using ::testing::Return;
using ::testing::SetArgPointee;
using ::testing::StrEq;
using ::testing::StrictMock;

namespace android::sdv::gateway::client {

extern ASDVGateway_Client* gSdvGatewayClient;
SdvGatewayStatusCode lastExceptionCode;
std::string lastException;

JniClasses JniClasses::gInstance;

// Mock for the helper functions that are not part of JNIEnv or ASDVGateway API
class MockJniConversionHelperFunctions {
public:
    MOCK_METHOD(void, setObjectFieldAndReleaseLocal,
                (JNIEnv * env, jobject valueToSet, jclass targetClass, const char* fieldName,
                 const char* fieldSignature, jobject targetObj),
                ());

    // Mocks for Jni*ToJobject functions
    MOCK_METHOD(jobject, jniServiceUnitIdentifierToJobject,
                (JNIEnv * env, const JniServiceUnitIdentifier& identifier), ());
    MOCK_METHOD(jobject, jniUnitTypeToJobject, (JNIEnv * env, const JniUnitType& unitType), ());
    MOCK_METHOD(jobject, jniRpcServerUnitMetadataToJobject,
                (JNIEnv * env, const JniRpcServerUnitMetadata& metadata), ());
    MOCK_METHOD(jobject, jniPublisherUnitMetadataToJobject,
                (JNIEnv * env, const JniPublisherUnitMetadata& metadata), ());

    // Mocks for Jni*FromJobject functions
    MOCK_METHOD(std::unique_ptr<JniServiceBundleIdentifier>, jniServiceBundleIdentifierFromJobject,
                (JNIEnv * env, jobject jBundleIdentifier), ());
    MOCK_METHOD(std::unique_ptr<JniServiceUnitIdentifier>, jniServiceUnitIdentifierFromJobject,
                (JNIEnv * env, jobject jIdentifier), ());
    MOCK_METHOD(std::unique_ptr<JniServiceUnitDefinition>, jniServiceUnitDefinitionFromJobject,
                (JNIEnv * env, jobject jDefinition), ());
    MOCK_METHOD(std::unique_ptr<JniUnitType>, jniUnitTypeFromJobject,
                (JNIEnv * env, jobject jUnitType), ());
};

std::unique_ptr<MockJniConversionHelperFunctions> gMockJniConversionHelperFunctions;

namespace helper {
bool setObjectFieldAndReleaseLocal(JNIEnv* env, jobject valueToSet, jclass targetClass,
                                   const char* fieldName, const char* fieldSignature,
                                   jobject targetObj) {
    gMockJniConversionHelperFunctions->setObjectFieldAndReleaseLocal(env, valueToSet, targetClass,
                                                                     fieldName, fieldSignature,
                                                                     targetObj);
    return true;
}
}  // namespace helper

jstring gmockJString = reinterpret_cast<jstring>(static_cast<uintptr_t>(0x1001));
jobject gmockJObject = reinterpret_cast<jobject>(static_cast<uintptr_t>(0x2001));
jclass gmockJClass = reinterpret_cast<jclass>(static_cast<uintptr_t>(0x3001));
jfieldID gmockJFieldID = reinterpret_cast<jfieldID>(static_cast<uintptr_t>(0x4001));
jmethodID gmockJMethodID = reinterpret_cast<jmethodID>(static_cast<uintptr_t>(0x5001));

// We'll use unique objects for specific arguments if needed for strict matching.
jobject gmockThizObject = reinterpret_cast<jobject>(static_cast<uintptr_t>(0x2002));
jstring gmockInputJString = reinterpret_cast<jstring>(static_cast<uintptr_t>(0x1002));
jstring gmockOutputJString = reinterpret_cast<jstring>(static_cast<uintptr_t>(0x1003));
jobject gmockServiceUnitDefJObject = reinterpret_cast<jobject>(static_cast<uintptr_t>(0x2003));
jobject gmockServiceBundleIdJObject = reinterpret_cast<jobject>(static_cast<uintptr_t>(0x2004));
jobject gmockServiceUnitIdJObject = reinterpret_cast<jobject>(static_cast<uintptr_t>(0x2005));
jobject gmockUnitTypeJObject = reinterpret_cast<jobject>(static_cast<uintptr_t>(0x2006));
jobject gmockRpcServerMetadataJObject = reinterpret_cast<jobject>(static_cast<uintptr_t>(0x2007));
jobject gmockPublisherMetadataJObject = reinterpret_cast<jobject>(static_cast<uintptr_t>(0x2008));

// Test-specific implementations of the Jni*FromJobject and Jni*ToJobject functions
std::unique_ptr<JniServiceBundleIdentifier> jniServiceBundleIdentifierFromJobject(
        JNIEnv* env, jobject jBundleIdentifier) {
    return gMockJniConversionHelperFunctions
            ->jniServiceBundleIdentifierFromJobject(env, jBundleIdentifier);
}
std::unique_ptr<JniServiceUnitIdentifier> jniServiceUnitIdentifierFromJobject(JNIEnv* env,
                                                                              jobject jIdentifier) {
    return gMockJniConversionHelperFunctions->jniServiceUnitIdentifierFromJobject(env, jIdentifier);
}
std::unique_ptr<JniServiceUnitDefinition> jniServiceUnitDefinitionFromJobject(JNIEnv* env,
                                                                              jobject jDefinition) {
    return gMockJniConversionHelperFunctions->jniServiceUnitDefinitionFromJobject(env, jDefinition);
}
std::unique_ptr<JniUnitType> jniUnitTypeFromJobject(JNIEnv* env, jobject jUnitType) {
    return gMockJniConversionHelperFunctions->jniUnitTypeFromJobject(env, jUnitType);
}

jobject jniServiceUnitIdentifierToJobject(JNIEnv* env, const JniServiceUnitIdentifier& identifier) {
    return gMockJniConversionHelperFunctions->jniServiceUnitIdentifierToJobject(env, identifier);
}
jobject jniUnitTypeToJobject(JNIEnv* env, const JniUnitType& unitType) {
    return gMockJniConversionHelperFunctions->jniUnitTypeToJobject(env, unitType);
}
jobject jniRpcServerUnitMetadataToJobject(JNIEnv* env, const JniRpcServerUnitMetadata& metadata) {
    return gMockJniConversionHelperFunctions->jniRpcServerUnitMetadataToJobject(env, metadata);
}
jobject jniPublisherUnitMetadataToJobject(JNIEnv* env, const JniPublisherUnitMetadata& metadata) {
    return gMockJniConversionHelperFunctions->jniPublisherUnitMetadataToJobject(env, metadata);
}

namespace test {

// --- Test Fixture ---
// A test fixture sets up common objects and state for multiple tests.
class JNIConversionFunctionsTest : public testing::Test {
protected:
    // We use a StrictMock to ensure all expected calls are made and no
    // unexpected calls occur.
    StrictMock<MockJNIEnv> mockEnv;

    void SetUp() override {
        // Initialize the global mock helper instances before each test
        gMockJniConversionHelperFunctions =
                std::make_unique<StrictMock<MockJniConversionHelperFunctions>>();
        MockLibSdvgatewayClient::reset();

        // Initialize the JniClasses::gInstance with our mock class
        JniClasses::gInstance.serviceUnitDefinitionClass = gmockJClass;
    }

    void TearDown() override {
        // Clean up the global mock helper instances after each test
        gMockJniConversionHelperFunctions.reset();

        // Reset JniClasses::gInstance
        JniClasses::gInstance.serviceUnitDefinitionClass =
                reinterpret_cast<jclass>(static_cast<uintptr_t>(0));
    }
};

// --- Test Cases for jniServiceUnitDefinitionToJobject ---
TEST_F(JNIConversionFunctionsTest, JniServiceUnitDefinitionToJobjectPopulatesAllFields) {
    JniServiceUnitDefinition inputDef;
    inputDef.identifier =
            JniServiceUnitIdentifier{.serviceBundleIdentifier = {.sdvVmName = "vm1",
                                                                 .packageName = "package1",
                                                                 .serviceBundleName = "bundle1",
                                                                 .instanceName = "instance1"},
                                     .serviceUnitName = "unit1"};
    inputDef.unitType = JniUnitType{.packageName = "package1",
                                    .serviceBundleName = "bundle1",
                                    .unitTypeName = "type1"};
    inputDef.rpcServerUnitMetadata = JniRpcServerUnitMetadata{.metadataVersion = 1,
                                                              .metadataValueHolder = {0x01, 0x02},
                                                              .host = "192.168.1.1",
                                                              .listeningPort = 8080};
    inputDef.publisherUnitMetadata = JniPublisherUnitMetadata{
            .metadataVersion = 2,
    };
    EXPECT_CALL(mockEnv, GetMethodID(gmockJClass, StrEq("<init>"), StrEq("()V")))
            .WillOnce(Return(gmockJMethodID));
    EXPECT_CALL(mockEnv, NewObjectV(gmockJClass, gmockJMethodID, _))
            .WillOnce(Return(gmockServiceUnitDefJObject));
    EXPECT_CALL(*gMockJniConversionHelperFunctions, jniServiceUnitIdentifierToJobject(&mockEnv, _))
            .WillOnce(Return(gmockJObject));
    EXPECT_CALL(*gMockJniConversionHelperFunctions, jniUnitTypeToJobject(&mockEnv, _))
            .WillOnce(Return(gmockJObject));
    EXPECT_CALL(*gMockJniConversionHelperFunctions, jniRpcServerUnitMetadataToJobject(&mockEnv, _))
            .WillOnce(Return(gmockJObject));
    EXPECT_CALL(*gMockJniConversionHelperFunctions, jniPublisherUnitMetadataToJobject(&mockEnv, _))
            .WillOnce(Return(gmockJObject));
    EXPECT_CALL(*gMockJniConversionHelperFunctions,
                setObjectFieldAndReleaseLocal(&mockEnv, _, gmockJClass, StrEq("identifier"),
                                              StrEq("Lgoogle/sdv/gateway/client/"
                                                    "JniServiceUnitIdentifier;"),
                                              gmockServiceUnitDefJObject));
    EXPECT_CALL(*gMockJniConversionHelperFunctions,
                setObjectFieldAndReleaseLocal(&mockEnv, _, gmockJClass, StrEq("unitType"),
                                              StrEq("Lgoogle/sdv/gateway/client/JniUnitType;"),
                                              gmockServiceUnitDefJObject));
    EXPECT_CALL(*gMockJniConversionHelperFunctions,
                setObjectFieldAndReleaseLocal(&mockEnv, _, gmockJClass,
                                              StrEq("rpcServerUnitMetadata"),
                                              StrEq("Lgoogle/sdv/gateway/client/"
                                                    "JniRpcServerUnitMetadata;"),
                                              gmockServiceUnitDefJObject));
    EXPECT_CALL(*gMockJniConversionHelperFunctions,
                setObjectFieldAndReleaseLocal(&mockEnv, _, gmockJClass,
                                              StrEq("publisherUnitMetadata"),
                                              StrEq("Lgoogle/sdv/gateway/client/"
                                                    "JniPublisherUnitMetadata;"),
                                              gmockServiceUnitDefJObject));

    jobject result = jniServiceUnitDefinitionToJobject(&mockEnv, inputDef);
    ASSERT_EQ(result, gmockServiceUnitDefJObject);
}

TEST_F(JNIConversionFunctionsTest, JniServiceUnitDefinitionToJobjectSkipsConversionForEmptyInput) {
    JniServiceUnitDefinition inputDef = {};
    EXPECT_CALL(mockEnv, GetMethodID(gmockJClass, StrEq("<init>"), StrEq("()V")))
            .WillOnce(Return(gmockJMethodID));
    EXPECT_CALL(mockEnv, NewObjectV(gmockJClass, gmockJMethodID, _))
            .WillOnce(Return(gmockServiceUnitDefJObject));

    // No calls to jni*ToJobject or setObjectFieldAndReleaseLocal expected
    // because all fields are equal to their default values.
    EXPECT_CALL(*gMockJniConversionHelperFunctions, jniServiceUnitIdentifierToJobject(&mockEnv, _))
            .Times(0);
    EXPECT_CALL(*gMockJniConversionHelperFunctions, jniUnitTypeToJobject(&mockEnv, _)).Times(0);
    EXPECT_CALL(*gMockJniConversionHelperFunctions, jniRpcServerUnitMetadataToJobject(&mockEnv, _))
            .Times(0);
    EXPECT_CALL(*gMockJniConversionHelperFunctions, jniPublisherUnitMetadataToJobject(&mockEnv, _))
            .Times(0);
    EXPECT_CALL(*gMockJniConversionHelperFunctions,
                setObjectFieldAndReleaseLocal(&mockEnv, _, _, _, _, _))
            .Times(0);

    jobject result = jniServiceUnitDefinitionToJobject(&mockEnv, inputDef);
    ASSERT_EQ(result, gmockServiceUnitDefJObject);
}

// --- Test Cases for fillInitCommsParamsFromServiceBundleIdentifierJobject ---
TEST_F(JNIConversionFunctionsTest, FillInitCommsParamsSucceedsWithUnderlyingCalls) {
    jobject jBundleIdentifier = gmockServiceBundleIdJObject;
    ASDVGateway_InitCommsParams_t outValue = {};
    ASDVGateway_Status_t outStatus = {ASDVGateway_StatusCode_OK};

    auto mockBundleId = std::make_unique<JniServiceBundleIdentifier>();
    mockBundleId->packageName = "mock.package";
    mockBundleId->serviceBundleName = "mock.bundle";
    mockBundleId->instanceName = "mock.instance";
    EXPECT_CALL(*gMockJniConversionHelperFunctions,
                jniServiceBundleIdentifierFromJobject(&mockEnv, jBundleIdentifier))
            .WillOnce(Return(ByMove(std::move(mockBundleId))));

    ASDVGateway_StatusCode_t result =
            fillInitCommsParamsFromServiceBundleIdentifierJobject(&mockEnv, jBundleIdentifier,
                                                                  &outValue, &outStatus);

    ASSERT_EQ(result, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(outValue.packageName, "mock.package");
    ASSERT_STREQ(outValue.serviceBundleName, "mock.bundle");
    ASSERT_STREQ(outValue.serviceInstanceName, "mock.instance");
    ASSERT_EQ(outStatus.statusCode, ASDVGateway_StatusCode_OK);
}

TEST_F(JNIConversionFunctionsTest, FillInitCommsParamsReturnsErrorWhenJniConversionFails) {
    jobject jBundleIdentifier = gmockServiceBundleIdJObject;
    ASDVGateway_InitCommsParams_t outValue = {};
    ASDVGateway_Status_t outStatus = {ASDVGateway_StatusCode_OK};
    EXPECT_CALL(*gMockJniConversionHelperFunctions,
                jniServiceBundleIdentifierFromJobject(&mockEnv, jBundleIdentifier))
            .WillOnce(Return(nullptr));  // Simulate conversion failure

    ASDVGateway_StatusCode_t result =
            fillInitCommsParamsFromServiceBundleIdentifierJobject(&mockEnv, jBundleIdentifier,
                                                                  &outValue, &outStatus);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(outStatus.statusCode, ASDVGateway_StatusCode_INTERNAL);
}

// --- Test Cases for fillFindRpcServerByNameParamsFromServiceUnitIdentifierJobject ---
TEST_F(JNIConversionFunctionsTest, FillFindRpcServerByNameParamsSucceedsWithUnderlyingCalls) {
    jobject jIdentifier = gmockServiceUnitIdJObject;
    ASDVGateway_FindRpcServerByNameParams_t outValue = {};
    ASDVGateway_Status_t outStatus = {ASDVGateway_StatusCode_OK};

    auto mockIdentifier = std::make_unique<JniServiceUnitIdentifier>();
    mockIdentifier->serviceBundleIdentifier.sdvVmName = "mockVm";
    mockIdentifier->serviceBundleIdentifier.packageName = "mock.rpc.package";
    mockIdentifier->serviceBundleIdentifier.serviceBundleName = "mock.rpc.bundle";
    mockIdentifier->serviceUnitName = "mock.rpc.unit";
    EXPECT_CALL(*gMockJniConversionHelperFunctions,
                jniServiceUnitIdentifierFromJobject(&mockEnv, jIdentifier))
            .WillOnce(Return(ByMove(std::move(mockIdentifier))));

    ASDVGateway_StatusCode_t result =
            fillFindRpcServerByNameParamsFromServiceUnitIdentifierJobject(&mockEnv, jIdentifier,
                                                                          &outValue, &outStatus);

    ASSERT_EQ(result, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(outValue.sdvVmName, "mockVm");
    ASSERT_STREQ(outValue.packageName, "mock.rpc.package");
    ASSERT_STREQ(outValue.serviceBundleName, "mock.rpc.bundle");
    ASSERT_STREQ(outValue.serviceUnitName, "mock.rpc.unit");
    ASSERT_EQ(outStatus.statusCode, ASDVGateway_StatusCode_OK);
}

TEST_F(JNIConversionFunctionsTest,
       FillFindRpcServerByNameParamsReturnsErrorWhenJniConversionFails) {
    jobject jIdentifier = gmockServiceUnitIdJObject;
    ASDVGateway_FindRpcServerByNameParams_t outValue = {};
    ASDVGateway_Status_t outStatus = {ASDVGateway_StatusCode_OK};
    EXPECT_CALL(*gMockJniConversionHelperFunctions,
                jniServiceUnitIdentifierFromJobject(&mockEnv, jIdentifier))
            .WillOnce(Return(nullptr));  // Simulate conversion failure

    ASDVGateway_StatusCode_t result =
            fillFindRpcServerByNameParamsFromServiceUnitIdentifierJobject(&mockEnv, jIdentifier,
                                                                          &outValue, &outStatus);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(outStatus.statusCode, ASDVGateway_StatusCode_INTERNAL);
}

// --- Test Cases for fillSubscribeToPublicationByNameParamsFromServiceUnitIdentifierJobject ---
TEST_F(JNIConversionFunctionsTest,
       FillSubscribeToPublicationByNameParamsSucceedsWithUnderlyingCalls) {
    jobject jIdentifier = gmockServiceUnitIdJObject;
    ASDVGateway_SubscribeToPublicationByNameParams_t outValue = {};
    ASDVGateway_Status_t outStatus = {ASDVGateway_StatusCode_OK};

    auto mockIdentifier = std::make_unique<JniServiceUnitIdentifier>();
    mockIdentifier->serviceBundleIdentifier.sdvVmName = "pubVm";
    mockIdentifier->serviceBundleIdentifier.packageName = "mock.pub.package";
    mockIdentifier->serviceBundleIdentifier.serviceBundleName = "mock.pub.bundle";
    mockIdentifier->serviceUnitName = "mock.pub.unit";
    EXPECT_CALL(*gMockJniConversionHelperFunctions,
                jniServiceUnitIdentifierFromJobject(&mockEnv, jIdentifier))
            .WillOnce(Return(ByMove(std::move(mockIdentifier))));

    ASDVGateway_StatusCode_t result =
            fillSubscribeToPublicationByNameParamsFromServiceUnitIdentifierJobject(&mockEnv,
                                                                                   jIdentifier,
                                                                                   &outValue,
                                                                                   &outStatus);

    ASSERT_EQ(result, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(outValue.sdvVmName, "pubVm");
    ASSERT_STREQ(outValue.packageName, "mock.pub.package");
    ASSERT_STREQ(outValue.serviceBundleName, "mock.pub.bundle");
    ASSERT_STREQ(outValue.serviceUnitName, "mock.pub.unit");
    ASSERT_EQ(outStatus.statusCode, ASDVGateway_StatusCode_OK);
}

TEST_F(JNIConversionFunctionsTest,
       FillSubscribeToPublicationByNameParamsReturnsFailureWhenJniConversionCallFails) {
    jobject jIdentifier = gmockServiceUnitIdJObject;
    ASDVGateway_SubscribeToPublicationByNameParams_t outValue = {};
    ASDVGateway_Status_t outStatus = {ASDVGateway_StatusCode_OK};
    EXPECT_CALL(*gMockJniConversionHelperFunctions,
                jniServiceUnitIdentifierFromJobject(&mockEnv, jIdentifier))
            .WillOnce(Return(nullptr));

    ASDVGateway_StatusCode_t result =
            fillSubscribeToPublicationByNameParamsFromServiceUnitIdentifierJobject(&mockEnv,
                                                                                   jIdentifier,
                                                                                   &outValue,
                                                                                   &outStatus);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(outStatus.statusCode, ASDVGateway_StatusCode_INTERNAL);
}

// --- Test Cases for fillRegisterRpcServerParamsFromServiceUnitDefinitionJobject ---
TEST_F(JNIConversionFunctionsTest, FillRegisterRpcServerParamsSucceedsWithUnderlyingCalls) {
    jobject jDefinition = gmockServiceUnitDefJObject;
    ASDVGateway_RegisterRpcServerParams_t outValue = {};
    std::vector<uint8_t> outValueHolder;
    ASDVGateway_Status_t outStatus = {ASDVGateway_StatusCode_OK};

    auto mockDefinition = std::make_unique<JniServiceUnitDefinition>();
    mockDefinition->identifier.serviceUnitName = "server.unit";
    mockDefinition->unitType.packageName = "server.package";
    mockDefinition->unitType.serviceBundleName = "server.bundle";
    mockDefinition->unitType.unitTypeName = "server.type";
    mockDefinition->rpcServerUnitMetadata.listeningPort = 9000;
    mockDefinition->rpcServerUnitMetadata.metadataVersion = 123;
    mockDefinition->rpcServerUnitMetadata.metadataValueHolder = {0xAA, 0xBB, 0xCC};
    EXPECT_CALL(*gMockJniConversionHelperFunctions,
                jniServiceUnitDefinitionFromJobject(&mockEnv, jDefinition))
            .WillOnce(Return(ByMove(std::move(mockDefinition))));

    ASDVGateway_StatusCode_t result =
            fillRegisterRpcServerParamsFromServiceUnitDefinitionJobject(&mockEnv, jDefinition,
                                                                        &outValue, &outValueHolder,
                                                                        &outStatus);

    ASSERT_EQ(result, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(outValue.serviceUnitName, "server.unit");
    ASSERT_STREQ(outValue.unitType.sdvPackageName, "server.package");
    ASSERT_STREQ(outValue.unitType.serviceBundleName, "server.bundle");
    ASSERT_STREQ(outValue.unitType.unitTypeName, "server.type");
    ASSERT_EQ(outValue.listeningPort, 9000);
    ASSERT_EQ(outValue.serverUnitMetadata.version, 123u);
    ASSERT_EQ(outValue.applicationMetadata.valueHolderSizeBytes, 3u);
    ASSERT_EQ(outValue.applicationMetadata.valueHolder, outValueHolder.data());
    ASSERT_EQ(outValueHolder, (std::vector<uint8_t>{0xAA, 0xBB, 0xCC}));
    ASSERT_EQ(outStatus.statusCode, ASDVGateway_StatusCode_OK);
}

TEST_F(JNIConversionFunctionsTest, FillRegisterRpcServerParamsReturnsErrorWhenJniConversionFails) {
    jobject jDefinition = gmockServiceUnitDefJObject;
    ASDVGateway_RegisterRpcServerParams_t outValue = {};
    std::vector<uint8_t> outValueHolder;
    ASDVGateway_Status_t outStatus = {ASDVGateway_StatusCode_OK};
    EXPECT_CALL(*gMockJniConversionHelperFunctions,
                jniServiceUnitDefinitionFromJobject(&mockEnv, jDefinition))
            .WillOnce(Return(nullptr));  // Simulate conversion failure

    ASDVGateway_StatusCode_t result =
            fillRegisterRpcServerParamsFromServiceUnitDefinitionJobject(&mockEnv, jDefinition,
                                                                        &outValue, &outValueHolder,
                                                                        &outStatus);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(outStatus.statusCode, ASDVGateway_StatusCode_INTERNAL);
}

// --- Test Cases for fillUnregisterRpcServerParamsFromServiceUnitNameJstring ---
TEST_F(JNIConversionFunctionsTest, FillUnregisterRpcServerParamsSucceedsWithUnderlyingCalls) {
    jstring serviceUnitName = gmockInputJString;
    ASDVGateway_UnregisterRpcServerParams_t outValue = {};
    ASDVGateway_Status_t outStatus = {ASDVGateway_StatusCode_OK};

    const char* unitNameCStr = "test.unit.to.unregister";
    EXPECT_CALL(mockEnv, GetStringUTFChars(serviceUnitName, IsNull()))
            .WillOnce(Return(unitNameCStr));
    // MY_STR_TO_CSTR does the copy directly, no further mock needed for that string.
    // The macro doesn't use ReleaseStringUTFChars for `GetStringUTFChars`, assuming it's not
    // needed by the macro. If it *is* needed, then the original code needs fixing or a
    // ReleaseStringUTFChars expectation. Assuming the current MY_STR_TO_CSTR is a
    // fire-and-forget for the const char* from JNIEnv.

    ASDVGateway_StatusCode_t result =
            fillUnregisterRpcServerParamsFromServiceUnitNameJstring(&mockEnv, serviceUnitName,
                                                                    &outValue, &outStatus);

    ASSERT_EQ(result, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(outValue.serviceUnitName, unitNameCStr);
    ASSERT_EQ(outStatus.statusCode, ASDVGateway_StatusCode_OK);
}

// --- Test Cases for fillCreatePublicationParamsV2FromServiceUnitDefinitionJobject ---
TEST_F(JNIConversionFunctionsTest, FillCreatePublicationParamsSucceedsWithUnderlyingCalls) {
    jobject jDefinition = gmockServiceUnitDefJObject;
    ASDVGateway_CreatePublicationParamsV2_t outValue = {};
    std::vector<uint8_t> outValueHolder;
    ASDVGateway_Status_t outStatus = {ASDVGateway_StatusCode_OK};

    auto mockDefinition = std::make_unique<JniServiceUnitDefinition>();
    mockDefinition->identifier.serviceUnitName = "publisher.unit";
    mockDefinition->unitType.packageName = "publisher.package";
    mockDefinition->unitType.serviceBundleName = "publisher.bundle";
    mockDefinition->unitType.unitTypeName = "publisher.type";
    mockDefinition->publisherUnitMetadata.metadataVersion = 456;
    mockDefinition->publisherUnitMetadata.messageSizeBytes = 1024;
    mockDefinition->publisherUnitMetadata.messageCount = 50;
    mockDefinition->publisherUnitMetadata.metadataValueHolder = {0xDE, 0xAD, 0xBE, 0xEF};
    mockDefinition->publisherUnitMetadata.topicName = "i_love_topics";
    EXPECT_CALL(*gMockJniConversionHelperFunctions,
                jniServiceUnitDefinitionFromJobject(&mockEnv, jDefinition))
            .WillOnce(Return(ByMove(std::move(mockDefinition))));

    ASDVGateway_StatusCode_t result =
            fillCreatePublicationParamsV2FromServiceUnitDefinitionJobject(&mockEnv, jDefinition,
                                                                          &outValue,
                                                                          &outValueHolder,
                                                                          &outStatus);

    ASSERT_EQ(result, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(outValue.serviceUnitName, "publisher.unit");
    ASSERT_STREQ(outValue.unitType.sdvPackageName, "publisher.package");
    ASSERT_STREQ(outValue.unitType.serviceBundleName, "publisher.bundle");
    ASSERT_STREQ(outValue.unitType.unitTypeName, "publisher.type");
    ASSERT_EQ(outValue.publisherUnitMetadata.version, 456u);
    ASSERT_EQ(outValue.publisherUnitMetadata.messageSizeBytes, 1024u);
    ASSERT_EQ(outValue.publisherUnitMetadata.messageCount, 50u);
    ASSERT_STREQ(outValue.publisherUnitMetadata.topicName, "i_love_topics");
    ASSERT_EQ(outValue.applicationMetadata.valueHolderSizeBytes, 4u);
    ASSERT_EQ(outValue.applicationMetadata.valueHolder, outValueHolder.data());
    ASSERT_EQ(outValueHolder, (std::vector<uint8_t>{0xDE, 0xAD, 0xBE, 0xEF}));
    ASSERT_EQ(outStatus.statusCode, ASDVGateway_StatusCode_OK);
}

TEST_F(JNIConversionFunctionsTest, FillCreatePublicationParamsFailsWhenJniConversionCallFails) {
    jobject jDefinition = gmockServiceUnitDefJObject;
    ASDVGateway_CreatePublicationParamsV2_t outValue = {};
    std::vector<uint8_t> outValueHolder;
    ASDVGateway_Status_t outStatus = {ASDVGateway_StatusCode_OK};
    EXPECT_CALL(*gMockJniConversionHelperFunctions,
                jniServiceUnitDefinitionFromJobject(&mockEnv, jDefinition))
            .WillOnce(Return(nullptr));

    ASDVGateway_StatusCode_t result =
            fillCreatePublicationParamsV2FromServiceUnitDefinitionJobject(&mockEnv, jDefinition,
                                                                          &outValue,
                                                                          &outValueHolder,
                                                                          &outStatus);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(outStatus.statusCode, ASDVGateway_StatusCode_INTERNAL);
}

// --- Test Cases for fillUnitTypeFromUnitTypeJobject ---
TEST_F(JNIConversionFunctionsTest, FillUnitTypeFromUnitTypeJobjectSucceedsWithUnderlyingCalls) {
    jobject jUnitType = gmockUnitTypeJObject;
    ASDVGateway_UnitType_t outValue = {};
    ASDVGateway_Status_t outStatus = {ASDVGateway_StatusCode_OK};

    auto mockUnitType = std::make_unique<JniUnitType>();
    mockUnitType->packageName = "type.package";
    mockUnitType->serviceBundleName = "type.bundle";
    mockUnitType->unitTypeName = "type.name";
    EXPECT_CALL(*gMockJniConversionHelperFunctions, jniUnitTypeFromJobject(&mockEnv, jUnitType))
            .WillOnce(Return(ByMove(std::move(mockUnitType))));

    ASDVGateway_StatusCode_t result =
            fillUnitTypeFromUnitTypeJobject(&mockEnv, jUnitType, &outValue, &outStatus);

    ASSERT_EQ(result, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(outValue.sdvPackageName, "type.package");
    ASSERT_STREQ(outValue.serviceBundleName, "type.bundle");
    ASSERT_STREQ(outValue.unitTypeName, "type.name");
    ASSERT_EQ(outStatus.statusCode, ASDVGateway_StatusCode_OK);
}

TEST_F(JNIConversionFunctionsTest,
       FillUnitTypeFromUnitTypeJobjectReturnsErrorWhenJniConversionFails) {
    jobject jUnitType = gmockUnitTypeJObject;
    ASDVGateway_UnitType_t outValue = {};
    ASDVGateway_Status_t outStatus = {ASDVGateway_StatusCode_OK};
    EXPECT_CALL(*gMockJniConversionHelperFunctions, jniUnitTypeFromJobject(&mockEnv, jUnitType))
            .WillOnce(Return(nullptr));  // Simulate failure

    ASDVGateway_StatusCode_t result =
            fillUnitTypeFromUnitTypeJobject(&mockEnv, jUnitType, &outValue, &outStatus);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(outStatus.statusCode, ASDVGateway_StatusCode_INTERNAL);
}

// --- Test Cases for fillUnitNameDiscoveryArgsFromServiceUnitIdentifierJobject ---
TEST_F(JNIConversionFunctionsTest, FillUnitNameDiscoveryArgsSucceedsWithUnderlyingCalls) {
    jobject jIdentifier = gmockServiceUnitIdJObject;
    ASDVGateway_UnitNameDiscoveryArgs_t outValue = {};
    ASDVGateway_Status_t outStatus = {ASDVGateway_StatusCode_OK};

    auto mockIdentifier = std::make_unique<JniServiceUnitIdentifier>();
    mockIdentifier->serviceBundleIdentifier.sdvVmName = "discoveryVm";
    mockIdentifier->serviceBundleIdentifier.packageName = "discovery.package";
    mockIdentifier->serviceBundleIdentifier.serviceBundleName = "discovery.bundle";
    mockIdentifier->serviceUnitName = "discovery.unit";
    EXPECT_CALL(*gMockJniConversionHelperFunctions,
                jniServiceUnitIdentifierFromJobject(&mockEnv, jIdentifier))
            .WillOnce(Return(ByMove(std::move(mockIdentifier))));

    ASDVGateway_StatusCode_t result =
            fillUnitNameDiscoveryArgsFromServiceUnitIdentifierJobject(&mockEnv, jIdentifier,
                                                                      &outValue, &outStatus);

    ASSERT_EQ(result, ASDVGateway_StatusCode_OK);
    ASSERT_STREQ(outValue.sdvVmName, "discoveryVm");
    ASSERT_STREQ(outValue.packageName, "discovery.package");
    ASSERT_STREQ(outValue.serviceBundleName, "discovery.bundle");
    ASSERT_STREQ(outValue.serviceUnitName, "discovery.unit");
    ASSERT_EQ(outStatus.statusCode, ASDVGateway_StatusCode_OK);
}

TEST_F(JNIConversionFunctionsTest,
       FillUnitNameDiscoveryArgsReturnsFailureWhenJniConversionCallFails) {
    jobject jIdentifier = gmockServiceUnitIdJObject;
    ASDVGateway_UnitNameDiscoveryArgs_t outValue = {};
    ASDVGateway_Status_t outStatus = {ASDVGateway_StatusCode_OK};
    EXPECT_CALL(*gMockJniConversionHelperFunctions,
                jniServiceUnitIdentifierFromJobject(&mockEnv, jIdentifier))
            .WillOnce(Return(nullptr));

    ASDVGateway_StatusCode_t result =
            fillUnitNameDiscoveryArgsFromServiceUnitIdentifierJobject(&mockEnv, jIdentifier,
                                                                      &outValue, &outStatus);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(outStatus.statusCode, ASDVGateway_StatusCode_INTERNAL);
}

// --- Test Cases for fillJniServiceUnitDefinition ---
TEST_F(JNIConversionFunctionsTest, FillJniServiceUnitDefinitionSucceedsForRpcMetadata) {
    ASDVGateway_Client* client = reinterpret_cast<ASDVGateway_Client*>(0x4242);
    ASDVGateway_ServiceUnitDefinition* fakeServiceUnitDefinition =
            reinterpret_cast<ASDVGateway_ServiceUnitDefinition*>(0x4243);
    JniServiceUnitDefinition outValue = {};
    ASDVGateway_Status_t outStatus = {ASDVGateway_StatusCode_OK};

    // Prepare mock data for internal API calls
    ASDVGateway_ServiceUnitIdentifier_t mockIdentifier = {
            .serviceFqin =
                    ASDVGateway_ServiceFqin_t{
                            .sdvVmName = "vmA",
                            .packageName = "packA",
                            .serviceBundleName = "bundleA",
                            .serviceInstanceName = "instA",
                    },
            .serviceUnitName = "unitA",
    };

    ASDVGateway_UnitType_t mockUnitType = {.sdvPackageName = "sdvPackA",
                                           .serviceBundleName = "sdvBundleA",
                                           .unitTypeName = "sdvTypeA"};

    ASDVGateway_ServerUnitMetadata_t mockRpcMetadata = {100};
    uint32_t valueHolderSize = 2;
    std::vector<uint8_t> valueHolderBuffer = {0xFE, 0xED};
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(
                        client, fakeServiceUnitDefinition, _, &outStatus))
            .WillOnce(DoAll(SetArgPointee<2>(mockIdentifier), Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getUnitType(client, fakeServiceUnitDefinition, _,
                                                              &outStatus))
            .WillOnce(DoAll(SetArgPointee<2>(mockUnitType), Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getValueHolderSizeBytes(client,
                                                                          fakeServiceUnitDefinition,
                                                                          _, &outStatus))
            .WillOnce(DoAll(SetArgPointee<2>(valueHolderSize), Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getValueHolderBuffer(client,
                                                                       fakeServiceUnitDefinition,
                                                                       valueHolderSize, _,
                                                                       &outStatus))
            .WillOnce([&](const ASDVGateway_Client*, const ASDVGateway_ServiceUnitDefinition*,
                          uint32_t, uint8_t* outValueHolder, ASDVGateway_Status_t*) {
                std::copy(valueHolderBuffer.begin(), valueHolderBuffer.end(), outValueHolder);
                return ASDVGateway_StatusCode_OK;
            });
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata(client,
                                                                        fakeServiceUnitDefinition))
            .WillOnce(Return(true));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getServerUnitMetadata(client,
                                                                        fakeServiceUnitDefinition,
                                                                        _, &outStatus))
            .WillOnce(DoAll(SetArgPointee<2>(mockRpcMetadata), Return(ASDVGateway_StatusCode_OK)));

    ASDVGateway_StatusCode_t result =
            fillJniServiceUnitDefinition(client, fakeServiceUnitDefinition, &outValue, &outStatus);

    ASSERT_EQ(result, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(outStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(outValue.identifier.serviceBundleIdentifier.sdvVmName, "vmA");
    ASSERT_EQ(outValue.identifier.serviceBundleIdentifier.packageName, "packA");
    ASSERT_EQ(outValue.identifier.serviceBundleIdentifier.serviceBundleName, "bundleA");
    ASSERT_EQ(outValue.identifier.serviceBundleIdentifier.instanceName, "instA");
    ASSERT_EQ(outValue.identifier.serviceUnitName, "unitA");
    ASSERT_EQ(outValue.unitType.packageName, "sdvPackA");
    ASSERT_EQ(outValue.unitType.serviceBundleName, "sdvBundleA");
    ASSERT_EQ(outValue.unitType.unitTypeName, "sdvTypeA");
    ASSERT_EQ(outValue.rpcServerUnitMetadata.metadataVersion, 100);
    ASSERT_EQ(outValue.rpcServerUnitMetadata.metadataValueHolder,
              (std::vector<uint8_t>{0xFE, 0xED}));
    ASSERT_EQ(outValue.publisherUnitMetadata, JniPublisherUnitMetadata{});
}

TEST_F(JNIConversionFunctionsTest, FillJniServiceUnitDefinitionSucceedsForPublisherMetadata) {
    ASDVGateway_Client* client = reinterpret_cast<ASDVGateway_Client*>(0x4242);
    ASDVGateway_ServiceUnitDefinition* fakeServiceUnitDefinition =
            reinterpret_cast<ASDVGateway_ServiceUnitDefinition*>(0x4243);
    JniServiceUnitDefinition outValue = {};
    ASDVGateway_Status_t outStatus = {ASDVGateway_StatusCode_OK};

    ASDVGateway_ServiceUnitIdentifier_t mockIdentifier = {
            .serviceUnitName = "pubUnit",
    };
    ASDVGateway_UnitType_t mockUnitType = {
            .unitTypeName = "pubType",
    };

    ASDVGateway_PublisherUnitMetadataV2_t mockPubMetadata =
            {200, 10, 5, "i-love-topics"};  // version, messageSizeBytes, messageCount, topicName
    uint32_t valueHolderSize = 3;
    std::vector<uint8_t> valueHolderBuffer = {0x11, 0x22, 0x33};
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(
                        client, fakeServiceUnitDefinition, _, &outStatus))
            .WillOnce(DoAll(SetArgPointee<2>(mockIdentifier), Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getUnitType(client, fakeServiceUnitDefinition, _,
                                                              &outStatus))
            .WillOnce(DoAll(SetArgPointee<2>(mockUnitType), Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getValueHolderSizeBytes(client,
                                                                          fakeServiceUnitDefinition,
                                                                          _, &outStatus))
            .WillOnce(DoAll(SetArgPointee<2>(valueHolderSize), Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getValueHolderBuffer(client,
                                                                       fakeServiceUnitDefinition,
                                                                       valueHolderSize, _,
                                                                       &outStatus))
            .WillOnce([&](const ASDVGateway_Client*, const ASDVGateway_ServiceUnitDefinition*,
                          uint32_t, uint8_t* outValueHolder, ASDVGateway_Status_t*) {
                std::copy(valueHolderBuffer.begin(), valueHolderBuffer.end(), outValueHolder);
                return ASDVGateway_StatusCode_OK;
            });
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata(client,
                                                                        fakeServiceUnitDefinition))
            .WillOnce(Return(false));  // No RPC metadata
    EXPECT_CALL(
            *MockLibSdvgatewayClient::instance,
            ASDVGateway_ServiceUnitDefinition_hasPublisherUnitMetadata(client,
                                                                       fakeServiceUnitDefinition))
            .WillOnce(Return(true));  // Has publisher metadata
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadataV2(
                        client, fakeServiceUnitDefinition, _, &outStatus))
            .WillOnce(DoAll(SetArgPointee<2>(mockPubMetadata), Return(ASDVGateway_StatusCode_OK)));

    ASDVGateway_StatusCode_t result =
            fillJniServiceUnitDefinition(client, fakeServiceUnitDefinition, &outValue, &outStatus);

    ASSERT_EQ(result, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(outStatus.statusCode, ASDVGateway_StatusCode_OK);
    ASSERT_EQ(outValue.publisherUnitMetadata.metadataVersion, 200);
    ASSERT_EQ(outValue.publisherUnitMetadata.messageSizeBytes, 10);
    ASSERT_EQ(outValue.publisherUnitMetadata.messageCount, 5);
    ASSERT_EQ(outValue.publisherUnitMetadata.topicName, "i-love-topics");
    ASSERT_EQ(outValue.publisherUnitMetadata.metadataValueHolder,
              (std::vector<uint8_t>{0x11, 0x22, 0x33}));
    ASSERT_EQ(outValue.rpcServerUnitMetadata, JniRpcServerUnitMetadata{});
}

TEST_F(JNIConversionFunctionsTest,
       FillJniServiceUnitDefinitionReturnsFailureWhenGetServiceUnitIdentifierFails) {
    ASDVGateway_Client* client = reinterpret_cast<ASDVGateway_Client*>(0x4242);
    ASDVGateway_ServiceUnitDefinition* fakeServiceUnitDefinition =
            reinterpret_cast<ASDVGateway_ServiceUnitDefinition*>(0x4243);
    JniServiceUnitDefinition outValue = {};
    ASDVGateway_Status_t outStatus = {ASDVGateway_StatusCode_OK};
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(
                        client, fakeServiceUnitDefinition, _,
                        &outStatus))
            .WillOnce(Return(ASDVGateway_StatusCode_INTERNAL));  // Simulate failure

    ASDVGateway_StatusCode_t result =
            fillJniServiceUnitDefinition(client, fakeServiceUnitDefinition, &outValue, &outStatus);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(outStatus.statusCode,
              ASDVGateway_StatusCode_OK);  // Status is not updated by
                                           // fillJniServiceUnitDefinition on API call failure
}

TEST_F(JNIConversionFunctionsTest, FillJniServiceUnitDefinitionReturnsFailureWhenGetUnitTypeFails) {
    ASDVGateway_Client* client = reinterpret_cast<ASDVGateway_Client*>(0x4242);
    ASDVGateway_ServiceUnitDefinition* fakeServiceUnitDefinition =
            reinterpret_cast<ASDVGateway_ServiceUnitDefinition*>(0x4243);
    JniServiceUnitDefinition outValue = {};
    ASDVGateway_Status_t outStatus = {ASDVGateway_StatusCode_OK};

    // Success for first call
    ASDVGateway_ServiceUnitIdentifier_t mockIdentifier = {};
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(
                        client, fakeServiceUnitDefinition, _, &outStatus))
            .WillOnce(DoAll(SetArgPointee<2>(mockIdentifier), Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getUnitType(client, fakeServiceUnitDefinition, _,
                                                              &outStatus))
            .WillOnce(Return(ASDVGateway_StatusCode_INTERNAL));

    ASDVGateway_StatusCode_t result =
            fillJniServiceUnitDefinition(client, fakeServiceUnitDefinition, &outValue, &outStatus);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INTERNAL);
}

TEST_F(JNIConversionFunctionsTest,
       FillJniServiceUnitDefinitionReturnsFailureWhenGetValueHolderSizeFails) {
    ASDVGateway_Client* client = reinterpret_cast<ASDVGateway_Client*>(0x4242);
    ASDVGateway_ServiceUnitDefinition* fakeServiceUnitDefinition =
            reinterpret_cast<ASDVGateway_ServiceUnitDefinition*>(0x4243);
    JniServiceUnitDefinition outValue = {};
    ASDVGateway_Status_t outStatus = {ASDVGateway_StatusCode_OK};

    ASDVGateway_ServiceUnitIdentifier_t mockIdentifier = {};
    ASDVGateway_UnitType_t mockUnitType = {};
    ASDVGateway_ServerUnitMetadata_t mockRpcMetadata = {100};
    uint32_t valueHolderSize = 2;
    std::vector<uint8_t> valueHolderBuffer = {0xFE, 0xED};
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(
                        client, fakeServiceUnitDefinition, _, &outStatus))
            .WillOnce(DoAll(SetArgPointee<2>(mockIdentifier), Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getUnitType(client, fakeServiceUnitDefinition, _,
                                                              &outStatus))
            .WillOnce(DoAll(SetArgPointee<2>(mockUnitType), Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getValueHolderSizeBytes(client,
                                                                          fakeServiceUnitDefinition,
                                                                          _, &outStatus))
            .WillOnce([](const ASDVGateway_Client*, const ASDVGateway_ServiceUnitDefinition*,
                         uint32_t*, ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });

    ASDVGateway_StatusCode_t result =
            fillJniServiceUnitDefinition(client, fakeServiceUnitDefinition, &outValue, &outStatus);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(outStatus.statusCode, ASDVGateway_StatusCode_INTERNAL);
}

TEST_F(JNIConversionFunctionsTest,
       FillJniServiceUnitDefinitionReturnsFailureWhenGetValueHolderBufferFails) {
    ASDVGateway_Client* client = reinterpret_cast<ASDVGateway_Client*>(0x4242);
    ASDVGateway_ServiceUnitDefinition* fakeServiceUnitDefinition =
            reinterpret_cast<ASDVGateway_ServiceUnitDefinition*>(0x4243);
    JniServiceUnitDefinition outValue = {};
    ASDVGateway_Status_t outStatus = {ASDVGateway_StatusCode_OK};

    ASDVGateway_ServiceUnitIdentifier_t mockIdentifier = {};
    ASDVGateway_UnitType_t mockUnitType = {};
    ASDVGateway_ServerUnitMetadata_t mockRpcMetadata = {100};
    uint32_t valueHolderSize = 2;
    std::vector<uint8_t> valueHolderBuffer = {0xFE, 0xED};
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(
                        client, fakeServiceUnitDefinition, _, &outStatus))
            .WillOnce(DoAll(SetArgPointee<2>(mockIdentifier), Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getUnitType(client, fakeServiceUnitDefinition, _,
                                                              &outStatus))
            .WillOnce(DoAll(SetArgPointee<2>(mockUnitType), Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getValueHolderSizeBytes(client,
                                                                          fakeServiceUnitDefinition,
                                                                          _, &outStatus))
            .WillOnce(DoAll(SetArgPointee<2>(valueHolderSize), Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getValueHolderBuffer(client,
                                                                       fakeServiceUnitDefinition,
                                                                       valueHolderSize, _,
                                                                       &outStatus))
            .WillOnce([&](const ASDVGateway_Client*, const ASDVGateway_ServiceUnitDefinition*,
                          uint32_t, uint8_t*, ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });
    ASDVGateway_StatusCode_t result =
            fillJniServiceUnitDefinition(client, fakeServiceUnitDefinition, &outValue, &outStatus);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(outStatus.statusCode, ASDVGateway_StatusCode_INTERNAL);
}

TEST_F(JNIConversionFunctionsTest,
       FillJniServiceUnitDefinitionReturnsFailureWhenGetServiceUnitMetadataFails) {
    ASDVGateway_Client* client = reinterpret_cast<ASDVGateway_Client*>(0x4242);
    ASDVGateway_ServiceUnitDefinition* fakeServiceUnitDefinition =
            reinterpret_cast<ASDVGateway_ServiceUnitDefinition*>(0x4243);
    JniServiceUnitDefinition outValue = {};
    ASDVGateway_Status_t outStatus = {ASDVGateway_StatusCode_OK};

    ASDVGateway_ServiceUnitIdentifier_t mockIdentifier = {};
    ASDVGateway_UnitType_t mockUnitType = {};
    ASDVGateway_ServerUnitMetadata_t mockRpcMetadata = {100};
    uint32_t valueHolderSize = 2;
    std::vector<uint8_t> valueHolderBuffer = {0xFE, 0xED};
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(
                        client, fakeServiceUnitDefinition, _, &outStatus))
            .WillOnce(DoAll(SetArgPointee<2>(mockIdentifier), Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getUnitType(client, fakeServiceUnitDefinition, _,
                                                              &outStatus))
            .WillOnce(DoAll(SetArgPointee<2>(mockUnitType), Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getValueHolderSizeBytes(client,
                                                                          fakeServiceUnitDefinition,
                                                                          _, &outStatus))
            .WillOnce(DoAll(SetArgPointee<2>(valueHolderSize), Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getValueHolderBuffer(client,
                                                                       fakeServiceUnitDefinition,
                                                                       valueHolderSize, _,
                                                                       &outStatus))
            .WillOnce([&](const ASDVGateway_Client*, const ASDVGateway_ServiceUnitDefinition*,
                          uint32_t, uint8_t* outValueHolder, ASDVGateway_Status_t*) {
                std::copy(valueHolderBuffer.begin(), valueHolderBuffer.end(), outValueHolder);
                return ASDVGateway_StatusCode_OK;
            });
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata(client,
                                                                        fakeServiceUnitDefinition))
            .WillOnce(Return(true));  // Has RPC metadata
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getServerUnitMetadata(client,
                                                                        fakeServiceUnitDefinition,
                                                                        _, &outStatus))
            .WillOnce([](const ASDVGateway_Client*, const ASDVGateway_ServiceUnitDefinition*,
                         ASDVGateway_ServerUnitMetadata*, ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });

    ASDVGateway_StatusCode_t result =
            fillJniServiceUnitDefinition(client, fakeServiceUnitDefinition, &outValue, &outStatus);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(outStatus.statusCode, ASDVGateway_StatusCode_INTERNAL);
}

TEST_F(JNIConversionFunctionsTest,
       FillJniServiceUnitDefinitionReturnsFailureWhenGetPublisherMetadataFails) {
    ASDVGateway_Client* client = reinterpret_cast<ASDVGateway_Client*>(0x4242);
    ASDVGateway_ServiceUnitDefinition* fakeServiceUnitDefinition =
            reinterpret_cast<ASDVGateway_ServiceUnitDefinition*>(0x4243);
    JniServiceUnitDefinition outValue = {};
    ASDVGateway_Status_t outStatus = {ASDVGateway_StatusCode_OK};

    ASDVGateway_ServiceUnitIdentifier_t mockIdentifier = {
            .serviceUnitName = "pubUnit",
    };
    ASDVGateway_UnitType_t mockUnitType = {
            .unitTypeName = "pubType",
    };

    ASDVGateway_PublisherUnitMetadataV2_t mockPubMetadata =
            {200, 10, 5, "i-love-topics"};  // version, messageSizeBytes, messageCount, topicName
    uint32_t valueHolderSize = 3;
    std::vector<uint8_t> valueHolderBuffer = {0x11, 0x22, 0x33};
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(
                        client, fakeServiceUnitDefinition, _, &outStatus))
            .WillOnce(DoAll(SetArgPointee<2>(mockIdentifier), Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getUnitType(client, fakeServiceUnitDefinition, _,
                                                              &outStatus))
            .WillOnce(DoAll(SetArgPointee<2>(mockUnitType), Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getValueHolderSizeBytes(client,
                                                                          fakeServiceUnitDefinition,
                                                                          _, &outStatus))
            .WillOnce(DoAll(SetArgPointee<2>(valueHolderSize), Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getValueHolderBuffer(client,
                                                                       fakeServiceUnitDefinition,
                                                                       valueHolderSize, _,
                                                                       &outStatus))
            .WillOnce([&](const ASDVGateway_Client*, const ASDVGateway_ServiceUnitDefinition*,
                          uint32_t, uint8_t* outValueHolder, ASDVGateway_Status_t*) {
                std::copy(valueHolderBuffer.begin(), valueHolderBuffer.end(), outValueHolder);
                return ASDVGateway_StatusCode_OK;
            });
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata(client,
                                                                        fakeServiceUnitDefinition))
            .WillOnce(Return(false));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_hasPublisherUnitMetadata(
                        client, fakeServiceUnitDefinition))
            .WillOnce(Return(true));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadataV2(
                        client, fakeServiceUnitDefinition, _, &outStatus))
            .WillOnce([](const ASDVGateway_Client*, const ASDVGateway_ServiceUnitDefinition*,
                         ASDVGateway_PublisherUnitMetadataV2_t*, ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });

    ASDVGateway_StatusCode_t result =
            fillJniServiceUnitDefinition(client, fakeServiceUnitDefinition, &outValue, &outStatus);

    ASSERT_EQ(result, ASDVGateway_StatusCode_INTERNAL);
    ASSERT_EQ(outStatus.statusCode, ASDVGateway_StatusCode_INTERNAL);
}

}  // namespace test
}  // namespace android::sdv::gateway::client
