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
#include "MockJavaVM.h"
#include "MockJniEnv.h"
#include "MockLibsdvgatewayclient.h"
#include "libsdvgatewayclient_jni.h"

#include <aidl/google/sdv/gateway/SdvGatewayStatusCode.h>
#include <fakeservicemanager/FakeServiceManager.h>
#include <gtest/gtest.h>

#include <cstdint>
#include <memory>

namespace android::sdv::gateway::client {

using aidl::google::sdv::gateway::SdvGatewayStatusCode;
using ::testing::_;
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

extern ASDVGateway_Client* gSdvGatewayClient;
extern JavaVM* gVM;
SdvGatewayStatusCode lastExceptionCode;
std::string lastException;

JniClasses JniClasses::gInstance;

namespace internal {

// Mock implementation, to capture the exceptions.
void throwSdvGatewayRuntimeException(JNIEnv*, SdvGatewayStatusCode statusCode,
                                     const char* errorMessage) {
    lastExceptionCode = statusCode;
    lastException = std::string(errorMessage);
}

void expectByteArrayList(MockJNIEnv& env) {
    jclass fakeListClass = reinterpret_cast<jclass>(1);
    jmethodID fakeListConstructorId = reinterpret_cast<jmethodID>(2);
    jmethodID fakeListAddMethodId = reinterpret_cast<jmethodID>(3);
    jobject fakeListObject = reinterpret_cast<jobject>(4);
    jbyteArray fakeBytesObject = reinterpret_cast<jbyteArray>(5);

    EXPECT_CALL(env, FindClass(StrEq("java/util/ArrayList"))).WillOnce(Return(fakeListClass));
    EXPECT_CALL(env, GetMethodID(Pointer(fakeListClass), StrEq("<init>"), _))
            .WillOnce(Return(fakeListConstructorId));
    EXPECT_CALL(env, GetMethodID(Pointer(fakeListClass), StrEq("add"), _))
            .WillOnce(Return(fakeListAddMethodId));
    EXPECT_CALL(env, NewObjectV(Pointer(fakeListClass), Pointer(fakeListConstructorId), _))
            .WillOnce(Return(fakeListObject));
    EXPECT_CALL(env, NewByteArray(_)).WillOnce(Return(fakeBytesObject));
}
}  // namespace internal

// The following methods are totally not safe, and we are actually abusing the fact that jobject is
// an opaque pointer. But they should be enough for testing some of our logic.
template <typename T>
jobject toJObject(T* object) {
    return reinterpret_cast<jobject>(object);
}

template <typename T>
T* fromJObject(jobject object) {
    return reinterpret_cast<T*>(object);
}

class MockJniConversionHelperFunctions {
public:
    MOCK_METHOD(ASDVGateway_StatusCode_t,
                fillFindRpcServerByNameParamsFromServiceUnitIdentifierJobject,
                (JNIEnv*, jobject object, ASDVGateway_FindRpcServerByNameParams_t* outValue,
                 ASDVGateway_Status_t*),
                ());
    MOCK_METHOD(ASDVGateway_StatusCode_t,
                fillRegisterRpcServerParamsFromServiceUnitDefinitionJobject,
                (JNIEnv*, jobject object, ASDVGateway_RegisterRpcServerParams_t* outValue,
                 std::vector<uint8_t>*, ASDVGateway_Status_t*),
                ());
    MOCK_METHOD(ASDVGateway_StatusCode_t,
                fillCreatePublicationParamsV2FromServiceUnitDefinitionJobject,
                (JNIEnv*, jobject object, ASDVGateway_CreatePublicationParamsV2_t* outValue,
                 std::vector<uint8_t>*, ASDVGateway_Status_t*),
                ());
    MOCK_METHOD(ASDVGateway_StatusCode_t,
                fillSubscribeToPublicationByNameParamsFromServiceUnitIdentifierJobject,
                (JNIEnv*, jobject jidentifier,
                 ASDVGateway_SubscribeToPublicationByNameParams_t* outValue, ASDVGateway_Status_t*),
                ());
    MOCK_METHOD(ASDVGateway_StatusCode_t, fillInitCommsParamsFromServiceBundleIdentifierJobject,
                (JNIEnv * env, jobject jBundleIdentifier, ASDVGateway_InitCommsParams_t* outValue,
                 ASDVGateway_Status_t* outStatus),
                ());
    MOCK_METHOD(ASDVGateway_StatusCode_t, fillUnitTypeFromUnitTypeJobject,
                (JNIEnv*, jobject jUnitType, ASDVGateway_UnitType_t* outValue,
                 ASDVGateway_Status_t* outStatus),
                ());
    MOCK_METHOD(ASDVGateway_StatusCode_t, fillUnitNameDiscoveryArgsFromServiceUnitIdentifierJobject,
                (JNIEnv*, jobject jidentifier, ASDVGateway_UnitNameDiscoveryArgs_t* outValue,
                 ASDVGateway_Status_t* outStatus),
                ());
    MOCK_METHOD(ASDVGateway_StatusCode_t, fillJniServiceUnitDefinition,
                (const ASDVGateway_Client* client,
                 const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
                 JniServiceUnitDefinition* jniServiceUnitDefinition,
                 ASDVGateway_Status_t* outStatus),
                ());
    MOCK_METHOD(ASDVGateway_StatusCode_t, fillUnregisterRpcServerParamsFromServiceUnitNameJstring,
                (JNIEnv*, jstring jstr, ASDVGateway_UnregisterRpcServerParams_t* params,
                 ASDVGateway_Status_t* outStatus),
                ());
    MOCK_METHOD(jobject, jniServiceUnitDefinitionToJobject,
                (JNIEnv*, const JniServiceUnitDefinition& serviceUnitDefinition), ());
    MOCK_METHOD(jobject, jniRpcServerUnitMetadataToJobject,
                (JNIEnv*, const JniRpcServerUnitMetadata& metadata), ());
    MOCK_METHOD(jobject, jniPublisherUnitMetadataToJobject,
                (JNIEnv*, const JniPublisherUnitMetadata& metadata), ());
    MOCK_METHOD(jobject, jniRpcCredentialsToJobject,
                (JNIEnv*, const JniRpcCredentials& rpcCredentials), ());
    MOCK_METHOD(bool, JniClasses_gInstance_init, (JNIEnv*), ());
};

std::unique_ptr<MockJniConversionHelperFunctions> mockJniConversion;

void resetMockJniConversionHelperFunctions() {
    mockJniConversion = std::make_unique<MockJniConversionHelperFunctions>();
    ON_CALL(*mockJniConversion,
            fillFindRpcServerByNameParamsFromServiceUnitIdentifierJobject(_, _, _, _))
            .WillByDefault([](JNIEnv*, jobject object,
                              ASDVGateway_FindRpcServerByNameParams_t* outValue,
                              ASDVGateway_Status_t* outStatus) {
                *outValue = *fromJObject<ASDVGateway_FindRpcServerByNameParams_t>(object);
                return outStatus->statusCode = ASDVGateway_StatusCode_OK;
            });
    ON_CALL(*mockJniConversion, fillRegisterRpcServerParamsFromServiceUnitDefinitionJobject)
            .WillByDefault([](JNIEnv*, jobject object,
                              ASDVGateway_RegisterRpcServerParams_t* outValue,
                              std::vector<uint8_t>*, ASDVGateway_Status_t* outStatus) {
                *outValue = *fromJObject<ASDVGateway_RegisterRpcServerParams_t>(object);
                return outStatus->statusCode = ASDVGateway_StatusCode_OK;
            });
    ON_CALL(*mockJniConversion,
            fillCreatePublicationParamsV2FromServiceUnitDefinitionJobject(_, _, _, _, _))
            .WillByDefault([](JNIEnv*, jobject object,
                              ASDVGateway_CreatePublicationParamsV2_t* outValue,
                              std::vector<uint8_t>*, ASDVGateway_Status_t* outStatus) {
                *outValue = *fromJObject<ASDVGateway_CreatePublicationParamsV2_t>(object);
                return outStatus->statusCode = ASDVGateway_StatusCode_OK;
            });
    ON_CALL(*mockJniConversion,
            fillSubscribeToPublicationByNameParamsFromServiceUnitIdentifierJobject(_, _, _, _))
            .WillByDefault([](JNIEnv*, jobject jidentifier,
                              ASDVGateway_SubscribeToPublicationByNameParams_t* outValue,
                              ASDVGateway_Status_t* outStatus) {
                *outValue =
                        *fromJObject<ASDVGateway_SubscribeToPublicationByNameParams_t>(jidentifier);
                return outStatus->statusCode = ASDVGateway_StatusCode_OK;
            });
    ON_CALL(*mockJniConversion, fillInitCommsParamsFromServiceBundleIdentifierJobject(_, _, _, _))
            .WillByDefault([](JNIEnv*, jobject jBundleIdentifier,
                              ASDVGateway_InitCommsParams_t* outValue,
                              ASDVGateway_Status_t* outStatus) {
                *outValue = *fromJObject<ASDVGateway_InitCommsParams_t>(jBundleIdentifier);
                return outStatus->statusCode = ASDVGateway_StatusCode_OK;
            });
    ON_CALL(*mockJniConversion, fillUnitTypeFromUnitTypeJobject(_, _, _, _))
            .WillByDefault([](JNIEnv*, jobject jUnitType, ASDVGateway_UnitType_t* outValue,
                              ASDVGateway_Status_t* outStatus) {
                *outValue = *fromJObject<ASDVGateway_UnitType_t>(jUnitType);
                return outStatus->statusCode = ASDVGateway_StatusCode_OK;
            });
    ON_CALL(*mockJniConversion,
            fillUnitNameDiscoveryArgsFromServiceUnitIdentifierJobject(_, _, _, _))
            .WillByDefault([](JNIEnv*, jobject jidentifier,
                              ASDVGateway_UnitNameDiscoveryArgs_t* outValue,
                              ASDVGateway_Status_t* outStatus) {
                *outValue = *fromJObject<ASDVGateway_UnitNameDiscoveryArgs_t>(jidentifier);
                return outStatus->statusCode = ASDVGateway_StatusCode_OK;
            });
    ON_CALL(*mockJniConversion, fillJniServiceUnitDefinition(_, _, _, _))
            .WillByDefault([](const ASDVGateway_Client*, const ASDVGateway_ServiceUnitDefinition*,
                              JniServiceUnitDefinition*, ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_OK;
            });
    ON_CALL(*mockJniConversion, fillUnregisterRpcServerParamsFromServiceUnitNameJstring(_, _, _, _))
            .WillByDefault([](JNIEnv*, jstring, ASDVGateway_UnregisterRpcServerParams_t*,
                              ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_OK;
            });
    ON_CALL(*mockJniConversion, jniServiceUnitDefinitionToJobject(_, _))
            .WillByDefault([](JNIEnv*, const JniServiceUnitDefinition& serviceUnitDefinition) {
                JniServiceUnitDefinition* leakedObject = new JniServiceUnitDefinition();
                *leakedObject = serviceUnitDefinition;
                return toJObject(leakedObject);
            });
    ON_CALL(*mockJniConversion, jniRpcServerUnitMetadataToJobject(_, _))
            .WillByDefault([](JNIEnv*, const JniRpcServerUnitMetadata& metadata) {
                // Just let it leak as we are in unit test.
                JniRpcServerUnitMetadata* leakedObject = new JniRpcServerUnitMetadata();
                *leakedObject = metadata;
                return toJObject(leakedObject);
            });
    ON_CALL(*mockJniConversion, jniPublisherUnitMetadataToJobject(_, _))
            .WillByDefault([](JNIEnv*, const JniPublisherUnitMetadata& metadata) {
                JniPublisherUnitMetadata* leakedObject = new JniPublisherUnitMetadata();
                *leakedObject = metadata;
                return toJObject(leakedObject);
            });
    ON_CALL(*mockJniConversion, jniRpcCredentialsToJobject(_, _))
            .WillByDefault([](JNIEnv*, const JniRpcCredentials& rpcCredentials) {
                JniRpcCredentials* leakedObject = new JniRpcCredentials();
                *leakedObject = rpcCredentials;
                return toJObject(leakedObject);
            });
    ON_CALL(*mockJniConversion, JniClasses_gInstance_init(_)).WillByDefault([](JNIEnv*) {
        return true;
    });
}

bool JniClasses::init(JNIEnv* env) {
    return mockJniConversion->JniClasses_gInstance_init(env);
}

ASDVGateway_StatusCode_t fillFindRpcServerByNameParamsFromServiceUnitIdentifierJobject(
        JNIEnv* env, jobject object, ASDVGateway_FindRpcServerByNameParams_t* outValue,
        ASDVGateway_Status_t* outStatus) {
    return mockJniConversion
            ->fillFindRpcServerByNameParamsFromServiceUnitIdentifierJobject(env, object, outValue,
                                                                            outStatus);
}

ASDVGateway_StatusCode_t fillRegisterRpcServerParamsFromServiceUnitDefinitionJobject(
        JNIEnv* env, jobject object, ASDVGateway_RegisterRpcServerParams_t* outValue,
        std::vector<uint8_t>* outValueHolder, ASDVGateway_Status_t* outStatus) {
    return mockJniConversion
            ->fillRegisterRpcServerParamsFromServiceUnitDefinitionJobject(env, object, outValue,
                                                                          outValueHolder,
                                                                          outStatus);
}

ASDVGateway_StatusCode_t fillCreatePublicationParamsV2FromServiceUnitDefinitionJobject(
        JNIEnv* env, jobject object, ASDVGateway_CreatePublicationParamsV2_t* outValue,
        std::vector<uint8_t>* outValueHolder, ASDVGateway_Status_t* outStatus) {
    return mockJniConversion
            ->fillCreatePublicationParamsV2FromServiceUnitDefinitionJobject(env, object, outValue,
                                                                            outValueHolder,
                                                                            outStatus);
}

ASDVGateway_StatusCode_t fillSubscribeToPublicationByNameParamsFromServiceUnitIdentifierJobject(
        JNIEnv* env, jobject jidentifier,
        ASDVGateway_SubscribeToPublicationByNameParams_t* outValue,
        ASDVGateway_Status_t* outStatus) {
    return mockJniConversion
            ->fillSubscribeToPublicationByNameParamsFromServiceUnitIdentifierJobject(env,
                                                                                     jidentifier,
                                                                                     outValue,
                                                                                     outStatus);
}

ASDVGateway_StatusCode_t fillInitCommsParamsFromServiceBundleIdentifierJobject(
        JNIEnv* env, jobject jBundleIdentifier, ASDVGateway_InitCommsParams_t* outValue,
        ASDVGateway_Status_t* outStatus) {
    return mockJniConversion
            ->fillInitCommsParamsFromServiceBundleIdentifierJobject(env, jBundleIdentifier,
                                                                    outValue, outStatus);
}

ASDVGateway_StatusCode_t fillUnitTypeFromUnitTypeJobject(JNIEnv* env, jobject jUnitType,
                                                         ASDVGateway_UnitType_t* outValue,
                                                         ASDVGateway_Status_t* outStatus) {
    return mockJniConversion->fillUnitTypeFromUnitTypeJobject(env, jUnitType, outValue, outStatus);
}

ASDVGateway_StatusCode_t fillUnitNameDiscoveryArgsFromServiceUnitIdentifierJobject(
        JNIEnv* env, jobject jidentifier, ASDVGateway_UnitNameDiscoveryArgs_t* outValue,
        ASDVGateway_Status_t* outStatus) {
    return mockJniConversion->fillUnitNameDiscoveryArgsFromServiceUnitIdentifierJobject(env,
                                                                                        jidentifier,
                                                                                        outValue,
                                                                                        outStatus);
}

ASDVGateway_StatusCode_t fillJniServiceUnitDefinition(
        const ASDVGateway_Client* client,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        JniServiceUnitDefinition* jniServiceUnitDefinition, ASDVGateway_Status_t* outStatus) {
    return mockJniConversion->fillJniServiceUnitDefinition(client, serviceUnitDefinition,
                                                           jniServiceUnitDefinition, outStatus);
}

ASDVGateway_StatusCode_t fillUnregisterRpcServerParamsFromServiceUnitNameJstring(
        JNIEnv* env, jstring jstr, ASDVGateway_UnregisterRpcServerParams_t* params,
        ASDVGateway_Status_t* outStatus) {
    return mockJniConversion->fillUnregisterRpcServerParamsFromServiceUnitNameJstring(env, jstr,
                                                                                      params,
                                                                                      outStatus);
}

jobject jniServiceUnitDefinitionToJobject(JNIEnv* env,
                                          const JniServiceUnitDefinition& serviceUnitDefinition) {
    return mockJniConversion->jniServiceUnitDefinitionToJobject(env, serviceUnitDefinition);
}

jobject jniRpcServerUnitMetadataToJobject(JNIEnv* env, const JniRpcServerUnitMetadata& metadata) {
    return mockJniConversion->jniRpcServerUnitMetadataToJobject(env, metadata);
}

jobject jniPublisherUnitMetadataToJobject(JNIEnv* env, const JniPublisherUnitMetadata& metadata) {
    return mockJniConversion->jniPublisherUnitMetadataToJobject(env, metadata);
}

jobject jniRpcCredentialsToJobject(JNIEnv* env, const JniRpcCredentials& rpcCredentials) {
    return mockJniConversion->jniRpcCredentialsToJobject(env, rpcCredentials);
}

namespace test {

class SdvGatewayJniInitTest : public ::testing::Test {
protected:
    void SetUp() override {
        resetMockJniConversionHelperFunctions();
        MockLibSdvgatewayClient::reset();
        JniClasses::gInstance.serviceUnitDefinitionClass = reinterpret_cast<jclass>(42);

        lastExceptionCode = SdvGatewayStatusCode::OK;
        lastException = "";

        gVM = &mMockVM;
        ON_CALL(mMockVM, GetEnv(_, _)).WillByDefault([this](void** penv, jint) {
            *penv = (void*)static_cast<JNIEnv*>(&mMockEnv);
            return JNI_EDETACHED;
        });
        ON_CALL(mMockVM, AttachCurrentThread(_, _)).WillByDefault([this](JNIEnv** penv, void*) {
            *penv = &mMockEnv;
            return 0;
        });
    }

    void TearDown() override {
        gVM = nullptr;
        gSdvGatewayClient = nullptr;
    }

    ASDVGateway_InitCommsParams_t mInitCommsParams = {
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceInstanceName = "default",
    };

    MockJNIEnv mMockEnv;
    MockJavaVM mMockVM;
    jobject mFakeJniClientObject = reinterpret_cast<jobject>(42);
    jclass mFakeJniClientClass = reinterpret_cast<jclass>(42);
    ASDVGateway_Client* mFakeASDVGatewayClient = reinterpret_cast<ASDVGateway_Client*>(420);
};

TEST_F(SdvGatewayJniInitTest, FirstInitShouldSucceed) {
    EXPECT_CALL(mMockEnv, GetObjectClass(_)).WillOnce(Return(reinterpret_cast<jclass>(1)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onSubscriptionNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(2)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onServiceUnitChangeListenerCallback"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(3)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onClientNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(4)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onRpcCredentialsChanged"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(5)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_new(_, _))
            .WillOnce(DoAll(SetArgPointee<0>(
                                    reinterpret_cast<ASDVGateway_Client*>(mFakeASDVGatewayClient)),
                            Return(ASDVGateway_StatusCode_OK)));

    nativeInitComms(&mMockEnv, mFakeJniClientObject, toJObject(&mInitCommsParams));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
    nativeClose(&mMockEnv, mFakeJniClientObject);
}

TEST_F(SdvGatewayJniInitTest, ThrowsExceptionWhenFailedToCreateClient) {
    EXPECT_CALL(mMockEnv, GetObjectClass(_)).WillOnce(Return(reinterpret_cast<jclass>(1)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onSubscriptionNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(2)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onServiceUnitChangeListenerCallback"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(3)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onClientNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(4)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onRpcCredentialsChanged"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(5)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_new(_, _))
            .WillOnce([](ASDVGateway_Client**, ASDVGateway_Status_t* outStatus) {
                outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
                strcpy(outStatus->errorMessage, "internal");
                return ASDVGateway_StatusCode_INTERNAL;
            });

    nativeInitComms(&mMockEnv, mFakeJniClientObject, toJObject(&mInitCommsParams));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
    ASSERT_NE(lastException, "");
}

TEST_F(SdvGatewayJniInitTest, ThrowsExceptionWhenConvertingJavaObjectArgFails) {
    EXPECT_CALL(*mockJniConversion,
                fillInitCommsParamsFromServiceBundleIdentifierJobject(_, _, _, _))
            .WillOnce([](JNIEnv*, jobject, ASDVGateway_InitCommsParams_t*,
                         ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });

    nativeInitComms(&mMockEnv, mFakeJniClientObject, toJObject(&mInitCommsParams));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
}

TEST_F(SdvGatewayJniInitTest, ThrowsExceptionWhenInitCommsFails) {
    EXPECT_CALL(mMockEnv, GetObjectClass(_)).WillOnce(Return(reinterpret_cast<jclass>(1)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onSubscriptionNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(2)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onServiceUnitChangeListenerCallback"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(3)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onClientNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(4)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onRpcCredentialsChanged"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(5)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_new(_, _))
            .WillOnce(DoAll(SetArgPointee<0>(
                                    reinterpret_cast<ASDVGateway_Client*>(mFakeASDVGatewayClient)),
                            Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_initComms(_, _, _))
            .WillOnce([](const ASDVGateway_Client*, const ASDVGateway_InitCommsParams_t*,
                         ASDVGateway_Status_t* outStatus) {
                outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
                strcpy(outStatus->errorMessage, "internal");
                return ASDVGateway_StatusCode_INTERNAL;
            });

    nativeInitComms(&mMockEnv, mFakeJniClientObject, toJObject(&mInitCommsParams));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
    ASSERT_NE(lastException, "");
}

TEST_F(SdvGatewayJniInitTest, ThrowsExceptionWhenGetRpcCredentialsFails) {
    EXPECT_CALL(mMockEnv, GetObjectClass(_)).WillOnce(Return(reinterpret_cast<jclass>(1)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onSubscriptionNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(2)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onServiceUnitChangeListenerCallback"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(3)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onClientNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(4)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onRpcCredentialsChanged"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(5)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_new(_, _))
            .WillOnce(DoAll(SetArgPointee<0>(
                                    reinterpret_cast<ASDVGateway_Client*>(mFakeASDVGatewayClient)),
                            Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_rpcCredentials(_, _, _))
            .WillRepeatedly([](const ASDVGateway_Client*, ASDVGateway_RpcCredentials_t**,
                               ASDVGateway_Status_t* outStatus) {
                outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
                strcpy(outStatus->errorMessage, "internal");
                return ASDVGateway_StatusCode_INTERNAL;
            });

    nativeInitComms(&mMockEnv, mFakeJniClientObject, toJObject(&mInitCommsParams));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
    ASSERT_NE(lastException, "");
}

TEST_F(SdvGatewayJniInitTest, ThrowsExceptionWhenCalledASecondTime) {
    EXPECT_CALL(mMockEnv, GetObjectClass(_)).WillOnce(Return(reinterpret_cast<jclass>(1)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onSubscriptionNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(2)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onServiceUnitChangeListenerCallback"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(3)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onClientNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(4)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onRpcCredentialsChanged"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(5)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_new(_, _))
            .WillOnce(DoAll(SetArgPointee<0>(
                                    reinterpret_cast<ASDVGateway_Client*>(mFakeASDVGatewayClient)),
                            Return(ASDVGateway_StatusCode_OK)));

    nativeInitComms(&mMockEnv, mFakeJniClientObject, toJObject(&mInitCommsParams));
    nativeInitComms(&mMockEnv, mFakeJniClientObject, toJObject(&mInitCommsParams));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Native SDV Gateway client instance already created");
    nativeClose(&mMockEnv, mFakeJniClientObject);
}

TEST_F(SdvGatewayJniInitTest, SucceedsWithEnabledTLS) {
    ASDVGateway_RpcCredentials_t rpcCredentials = {
            .privateKeyPem = "PRIVATE_KEY_PEM",
            .rootCertsPem = "ROOT_CERT_PEM",
            .certChainPem = "CERT_CHAIN_PEM",
            .subjectAlternativeName = "SAN",
            .vmName = "",
    };
    EXPECT_CALL(mMockEnv, GetObjectClass(_)).WillOnce(Return(reinterpret_cast<jclass>(1)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onSubscriptionNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(2)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onServiceUnitChangeListenerCallback"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(3)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onClientNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(4)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onRpcCredentialsChanged"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(5)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_new(_, _))
            .WillOnce(DoAll(SetArgPointee<0>(
                                    reinterpret_cast<ASDVGateway_Client*>(mFakeASDVGatewayClient)),
                            Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_rpcCredentials(_, _, _))
            .WillOnce(DoAll(SetArgPointee<1>(&rpcCredentials), Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_deleteRpcCredentials(_, _));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_setClientNotificationCallback(_, _, _, _));

    nativeInitComms(&mMockEnv, mFakeJniClientObject, toJObject(&mInitCommsParams));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
    nativeClose(&mMockEnv, mFakeJniClientObject);
}

TEST_F(SdvGatewayJniInitTest, RegistersClientNotificationCallbackAndHandlesRpcCredentialsUpdate) {
    ASDVGateway_RpcCredentials_t rpcCredentials = {
            .privateKeyPem = "PRIVATE_KEY_PEM",
            .rootCertsPem = "ROOT_CERT_PEM",
            .certChainPem = "CERT_CHAIN_PEM",
            .subjectAlternativeName = "SAN",
            .vmName = "",
    };
    ASDVGateway_ClientNotificationCallback capturedCallback;
    EXPECT_CALL(mMockEnv, GetObjectClass(_)).WillOnce(Return(reinterpret_cast<jclass>(1)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onSubscriptionNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(2)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onServiceUnitChangeListenerCallback"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(3)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onClientNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(4)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onRpcCredentialsChanged"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(5)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_new(_, _))
            .WillOnce(DoAll(SetArgPointee<0>(
                                    reinterpret_cast<ASDVGateway_Client*>(mFakeASDVGatewayClient)),
                            Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_rpcCredentials(_, _, _))
            .WillOnce(DoAll(SetArgPointee<1>(&rpcCredentials), Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_deleteRpcCredentials(_, _))
            .Times(2);
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_setClientNotificationCallback(_, _, _, _))
            .WillOnce([&](const ASDVGateway_Client*,
                          ASDVGateway_ClientNotificationCallback callback, void*,
                          ASDVGateway_Status_t*) {
                capturedCallback = callback;
                return ASDVGateway_StatusCode_OK;
            });

    nativeInitComms(&mMockEnv, mFakeJniClientObject, toJObject(&mInitCommsParams));
    ASSERT_NE(capturedCallback, nullptr);
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_rpcCredentials(_, _, _))
            .WillOnce(DoAll(SetArgPointee<1>(&rpcCredentials), Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(mMockEnv, CallVoidMethodV(_, _, _));
    capturedCallback(ASDVGateway_ClientNotificationType_RootCertsChanged, nullptr);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
    nativeClose(&mMockEnv, mFakeJniClientObject);
}

TEST_F(SdvGatewayJniInitTest, ThrowsExceptionWhenFailingToSetClientNotificationCallback) {
    ASDVGateway_RpcCredentials_t rpcCredentials = {
            .privateKeyPem = "PRIVATE_KEY_PEM",
            .rootCertsPem = "ROOT_CERT_PEM",
            .certChainPem = "CERT_CHAIN_PEM",
            .subjectAlternativeName = "SAN",
            .vmName = "",
    };
    EXPECT_CALL(mMockEnv, GetObjectClass(_)).WillOnce(Return(reinterpret_cast<jclass>(1)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onSubscriptionNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(2)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onServiceUnitChangeListenerCallback"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(3)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onClientNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(4)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onRpcCredentialsChanged"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(5)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_new(_, _))
            .WillOnce(DoAll(SetArgPointee<0>(
                                    reinterpret_cast<ASDVGateway_Client*>(mFakeASDVGatewayClient)),
                            Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_rpcCredentials(_, _, _))
            .WillOnce(DoAll(SetArgPointee<1>(&rpcCredentials), Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_deleteRpcCredentials(_, _));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_setClientNotificationCallback(_, _, _, _))
            .WillOnce([](const ASDVGateway_Client*, ASDVGateway_ClientNotificationCallback, void*,
                         ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });

    nativeInitComms(&mMockEnv, mFakeJniClientObject, toJObject(&mInitCommsParams));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
}

TEST_F(SdvGatewayJniInitTest, ShutdownAfterInitShouldSucceed) {
    EXPECT_CALL(mMockEnv, GetObjectClass(_)).WillOnce(Return(reinterpret_cast<jclass>(1)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onSubscriptionNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(2)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onServiceUnitChangeListenerCallback"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(3)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onClientNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(4)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onRpcCredentialsChanged"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(5)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_new(_, _))
            .WillOnce(DoAll(SetArgPointee<0>(
                                    reinterpret_cast<ASDVGateway_Client*>(mFakeASDVGatewayClient)),
                            Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_rpcCredentials(_, _, _))
            .WillRepeatedly(DoAll(SetArgPointee<1>(nullptr), Return(ASDVGateway_StatusCode_OK)));

    nativeInitComms(&mMockEnv, mFakeJniClientObject, toJObject(&mInitCommsParams));
    nativeClose(&mMockEnv, mFakeJniClientObject);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
}

TEST_F(SdvGatewayJniInitTest, ShutdownWithoutInitShouldGetException) {
    nativeClose(&mMockEnv, mFakeJniClientObject);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Native SDV Gateway client instance is not inited");
}

TEST_F(SdvGatewayJniInitTest, NativeCloseThowsExceptionWhenClientDeleteFails) {
    EXPECT_CALL(mMockEnv, GetObjectClass(_)).WillOnce(Return(reinterpret_cast<jclass>(1)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onSubscriptionNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(2)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onServiceUnitChangeListenerCallback"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(3)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onClientNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(4)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onRpcCredentialsChanged"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(5)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_new(_, _))
            .WillOnce(DoAll(SetArgPointee<0>(
                                    reinterpret_cast<ASDVGateway_Client*>(mFakeASDVGatewayClient)),
                            Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_rpcCredentials(_, _, _))
            .WillRepeatedly(DoAll(SetArgPointee<1>(nullptr), Return(ASDVGateway_StatusCode_OK)));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_delete(_, _))
            .WillOnce([](ASDVGateway_Client*, ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });

    nativeInitComms(&mMockEnv, mFakeJniClientObject, toJObject(&mInitCommsParams));
    nativeClose(&mMockEnv, mFakeJniClientObject);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
}

TEST_F(SdvGatewayJniInitTest, ThrowsExceptionWhenSdvConnectionManagerJavaClassMissing) {
    EXPECT_CALL(mMockEnv, GetObjectClass(_)).WillOnce(Return(nullptr));

    nativeInitComms(&mMockEnv, mFakeJniClientObject, toJObject(&mInitCommsParams));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
    ASSERT_EQ(lastException, "Failed to find SdvConnectionManager class");
}

TEST_F(SdvGatewayJniInitTest, MissingOnSubscriptionNotificationShouldGetException) {
    EXPECT_CALL(mMockEnv, GetObjectClass(_)).WillOnce(Return(reinterpret_cast<jclass>(1)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onSubscriptionNotification"), _))
            .WillOnce(Return(nullptr));

    nativeInitComms(&mMockEnv, mFakeJniClientObject, toJObject(&mInitCommsParams));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
    ASSERT_EQ(lastException, "Failed to find onSubscriptionNotification callback method");
}

TEST_F(SdvGatewayJniInitTest, MissingOnServiceUnitChangeListenerCallbackShouldGetException) {
    EXPECT_CALL(mMockEnv, GetObjectClass(_)).WillOnce(Return(reinterpret_cast<jclass>(1)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onSubscriptionNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(2)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onServiceUnitChangeListenerCallback"), _))
            .WillOnce(Return(nullptr));

    nativeInitComms(&mMockEnv, mFakeJniClientObject, toJObject(&mInitCommsParams));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
    ASSERT_EQ(lastException, "Failed to find onServiceUnitChangeListenerCallback callback method");
}

TEST_F(SdvGatewayJniInitTest, MissingOnClientNotificationShouldGetException) {
    EXPECT_CALL(mMockEnv, GetObjectClass(_)).WillOnce(Return(reinterpret_cast<jclass>(1)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onSubscriptionNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(2)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onServiceUnitChangeListenerCallback"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(3)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onClientNotification"), _))
            .WillOnce(Return(nullptr));

    nativeInitComms(&mMockEnv, mFakeJniClientObject, toJObject(&mInitCommsParams));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
    ASSERT_EQ(lastException, "Failed to find onClientNotification callback method");
}

TEST_F(SdvGatewayJniInitTest, MissingOnRpcCredentialsChangedCallbackShouldGetException) {
    EXPECT_CALL(mMockEnv, GetObjectClass(_)).WillOnce(Return(reinterpret_cast<jclass>(1)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onSubscriptionNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(2)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onServiceUnitChangeListenerCallback"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(3)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onClientNotification"), _))
            .WillOnce(Return(reinterpret_cast<jmethodID>(4)));
    EXPECT_CALL(mMockEnv, GetMethodID(_, StrEq("onRpcCredentialsChanged"), _))
            .WillOnce(Return(nullptr));

    nativeInitComms(&mMockEnv, mFakeJniClientObject, toJObject(&mInitCommsParams));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
    ASSERT_EQ(lastException, "Failed to find onRpcCredentialsChanged callback method");
}

class SdvGatewayJniTest : public SdvGatewayJniInitTest {
protected:
    void SetUp() override {
        SdvGatewayJniInitTest::SetUp();

        gSdvGatewayClient = mFakeASDVGatewayClient;
    }

    void TearDown() override {
        gSdvGatewayClient = nullptr;
        SdvGatewayJniInitTest::TearDown();
    }
};

TEST_F(SdvGatewayJniTest, NativeGetOwnServiceFqinAsStringReturnsFqin) {
    const jstring kFakeJstring = reinterpret_cast<jstring>(42);
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_getOwnServiceFqinAsString(_, _, _, _))
            .WillOnce([](const ASDVGateway_Client*, uint32_t maxFqinAsStringSizeBytes,
                         char* outFqinAsString, ASDVGateway_Status_t*) {
                constexpr char fqin[] = "vm1:com.android.sdv.gateway.test.BundleName/default";
                strncpy(outFqinAsString, fqin, maxFqinAsStringSizeBytes);
                return ASDVGateway_StatusCode_OK;
            });
    EXPECT_CALL(mMockEnv,
                NewStringUTF(StrEq("vm1:com.android.sdv.gateway.test.BundleName/default")))
            .WillOnce(Return(kFakeJstring));

    ASSERT_EQ(nativeGetOwnServiceFqinAsString(&mMockEnv, mFakeJniClientObject), kFakeJstring);
}

TEST_F(SdvGatewayJniTest,
       NativeGetOwnServiceFqinAsStringThrowsExceptionWhenUnderlyingFunctionFails) {
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_getOwnServiceFqinAsString(_, _, _, _))
            .WillOnce([](const ASDVGateway_Client*, uint32_t, char*,
                         ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });

    ASSERT_EQ(nativeGetOwnServiceFqinAsString(&mMockEnv, mFakeJniClientObject), nullptr);
    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
}

TEST_F(SdvGatewayJniTest, NativeVerifyRpcClientAuthorizationWhenUnderlyingCallSucceed) {
    const std::string clientFqinHeader =
            "instance1:com.sdv.oem.user_preferences.UserPreferencesServiceBundle/default";
    const std::string serviceUnitName = "com-android-sdv-user-preferences-view-change-notifier";
    const std::string clientSan = "some-san";
    jstring kClientSubjectAlternativeName = reinterpret_cast<jstring>(1);
    jstring kClientFqinHeader = reinterpret_cast<jstring>(2);
    jstring kServiceUnitName = reinterpret_cast<jstring>(3);
    EXPECT_CALL(mMockEnv, GetStringUTFChars(Pointer(kClientSubjectAlternativeName), _))
            .WillOnce(Return(clientSan.data()));
    EXPECT_CALL(mMockEnv, GetStringUTFLength(Pointer(kClientSubjectAlternativeName)))
            .WillOnce(Return(clientSan.size()));
    EXPECT_CALL(mMockEnv, GetStringUTFChars(Pointer(kClientFqinHeader), _))
            .WillOnce(Return(clientFqinHeader.data()));
    EXPECT_CALL(mMockEnv, GetStringUTFLength(Pointer(kClientFqinHeader)))
            .WillOnce(Return(clientFqinHeader.size()));
    EXPECT_CALL(mMockEnv, GetStringUTFChars(Pointer(kServiceUnitName), _))
            .WillOnce(Return(serviceUnitName.data()));
    EXPECT_CALL(mMockEnv, GetStringUTFLength(Pointer(kServiceUnitName)))
            .WillOnce(Return(serviceUnitName.size()));

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_verifyRpcClientAuthorization(_, StrEq(clientSan.c_str()), _,
                                                                StrEq(clientFqinHeader.c_str()), _,
                                                                StrEq(serviceUnitName.c_str()), _,
                                                                _))
            .WillOnce(Return(ASDVGateway_StatusCode_OK));

    const auto returnStatusCode =
            nativeVerifyRpcClientAuthorization(&mMockEnv, mFakeJniClientObject,
                                               kClientSubjectAlternativeName, kClientFqinHeader,
                                               kServiceUnitName);

    ASSERT_EQ(returnStatusCode, JNI_TRUE);
}

TEST_F(SdvGatewayJniTest,
       NativeVerifyRpcClientAuthorizationReturnsFalseWhenUnderlyingCallReturnsPermissionDenied) {
    const std::string clientFqinHeader =
            "instance1:com.sdv.oem.user_preferences.UserPreferencesServiceBundle/default";
    const std::string serviceUnitName = "com-android-sdv-user-preferences-view-change-notifier";
    const std::string clientSan = "some-san";
    jstring kClientSubjectAlternativeName = reinterpret_cast<jstring>(1);
    jstring kClientFqinHeader = reinterpret_cast<jstring>(2);
    jstring kServiceUnitName = reinterpret_cast<jstring>(3);
    EXPECT_CALL(mMockEnv, GetStringUTFChars(Pointer(kClientSubjectAlternativeName), _))
            .WillOnce(Return(clientSan.data()));
    EXPECT_CALL(mMockEnv, GetStringUTFLength(Pointer(kClientSubjectAlternativeName)))
            .WillOnce(Return(clientSan.size()));
    EXPECT_CALL(mMockEnv, GetStringUTFChars(Pointer(kClientFqinHeader), _))
            .WillOnce(Return(clientFqinHeader.data()));
    EXPECT_CALL(mMockEnv, GetStringUTFLength(Pointer(kClientFqinHeader)))
            .WillOnce(Return(clientFqinHeader.size()));
    EXPECT_CALL(mMockEnv, GetStringUTFChars(Pointer(kServiceUnitName), _))
            .WillOnce(Return(serviceUnitName.data()));
    EXPECT_CALL(mMockEnv, GetStringUTFLength(Pointer(kServiceUnitName)))
            .WillOnce(Return(serviceUnitName.size()));

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_verifyRpcClientAuthorization(_, StrEq(clientSan.c_str()), _,
                                                                StrEq(clientFqinHeader.c_str()), _,
                                                                StrEq(serviceUnitName.c_str()), _,
                                                                _))
            .WillOnce(Return(ASDVGateway_StatusCode_PERMISSION_DENIED));
    const auto returnStatusCode =
            nativeVerifyRpcClientAuthorization(&mMockEnv, mFakeJniClientObject,
                                               kClientSubjectAlternativeName, kClientFqinHeader,
                                               kServiceUnitName);

    ASSERT_EQ(returnStatusCode, JNI_FALSE);
}
TEST_F(SdvGatewayJniTest,
       NativeVerifyRpcClientAuthorizationThrowsExceptionWhenUnderlyingCallReturnsError) {
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_verifyRpcClientAuthorization(_, _, _, _, _, _, _, _))
            .WillOnce(Return(ASDVGateway_StatusCode_INTERNAL));
    const auto returnStatusCode =
            nativeVerifyRpcClientAuthorization(&mMockEnv, mFakeJniClientObject,
                                               /* jClientSubjectAlternativeName */ nullptr,
                                               /* jClientFqinHeader */ nullptr,
                                               /* jServiceUnitName */ nullptr);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
    ASSERT_EQ(returnStatusCode, JNI_FALSE);
}

TEST_F(SdvGatewayJniTest, NativeFindRpcServerReturnsRpcServer) {
    ASDVGateway_FindRpcServerByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    std::unique_ptr<ASDVGateway_RpcCredentials_t> outCredentials =
            std::make_unique<ASDVGateway_RpcCredentials_t>();
    outCredentials->privateKeyPem = "PRIVATE_KEY_PEM";
    outCredentials->rootCertsPem = "ROOT_CERT_PEM";
    outCredentials->certChainPem = "CERT_CHAIN_PEM";
    outCredentials->subjectAlternativeName = "SAN";
    outCredentials->vmName = "";

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_findRpcServerByName(_, _, _, _, _))
            .WillOnce([&](const ASDVGateway_Client*, const ASDVGateway_FindRpcServerByNameParams_t*,
                          ASDVGateway_SocketAddress_t* outSocketAddress,
                          ASDVGateway_RpcCredentials_t** outRpcCredentials, ASDVGateway_Status_t*) {
                strcpy(outSocketAddress->host, "1.2.3.4");
                outSocketAddress->port = 8080;
                *outRpcCredentials = outCredentials.get();
                return ASDVGateway_StatusCode_OK;
            });

    auto rpcServerMetadata = fromJObject<JniRpcServerUnitMetadata>(
            nativeFindRpcServer(&mMockEnv, mFakeJniClientObject, toJObject(&params)));

    ASSERT_NE(rpcServerMetadata, nullptr);
    ASSERT_EQ(rpcServerMetadata->host, "1.2.3.4");
    ASSERT_EQ(rpcServerMetadata->listeningPort, 8080);
}

TEST_F(SdvGatewayJniTest, NativeFindRpcServerThrowsExceptionWhenFailedToConvertParams) {
    ASDVGateway_FindRpcServerByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    EXPECT_CALL(*mockJniConversion,
                fillFindRpcServerByNameParamsFromServiceUnitIdentifierJobject(_, _, _, _))
            .WillOnce([](JNIEnv*, jobject, ASDVGateway_FindRpcServerByNameParams_t*,
                         ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });

    auto rpcServerMetadata = fromJObject<JniRpcServerUnitMetadata>(
            nativeFindRpcServer(&mMockEnv, mFakeJniClientObject, toJObject(&params)));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
}

TEST_F(SdvGatewayJniTest, NativeFindRpcServerThrowsExceptionWhenUnderlyingCallFails) {
    ASDVGateway_FindRpcServerByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_findRpcServerByName(_, _, _, _, _))
            .WillOnce([&](const ASDVGateway_Client*, const ASDVGateway_FindRpcServerByNameParams_t*,
                          ASDVGateway_SocketAddress_t*, ASDVGateway_RpcCredentials_t**,
                          ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });

    auto rpcServerMetadata = fromJObject<JniRpcServerUnitMetadata>(
            nativeFindRpcServer(&mMockEnv, mFakeJniClientObject, toJObject(&params)));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
}

TEST_F(SdvGatewayJniTest, NativeFindRpcServerThrowsExceptionWhenFailsToConvertReturnObject) {
    ASDVGateway_FindRpcServerByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    std::unique_ptr<ASDVGateway_RpcCredentials_t> outCredentials =
            std::make_unique<ASDVGateway_RpcCredentials_t>();
    outCredentials->privateKeyPem = "PRIVATE_KEY_PEM";
    outCredentials->rootCertsPem = "ROOT_CERT_PEM";
    outCredentials->certChainPem = "CERT_CHAIN_PEM";
    outCredentials->subjectAlternativeName = "SAN";
    outCredentials->vmName = "";

    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_findRpcServerByName(_, _, _, _, _))
            .WillOnce([&](const ASDVGateway_Client*, const ASDVGateway_FindRpcServerByNameParams_t*,
                          ASDVGateway_SocketAddress_t* outSocketAddress,
                          ASDVGateway_RpcCredentials_t** outRpcCredentials, ASDVGateway_Status_t*) {
                strcpy(outSocketAddress->host, "1.2.3.4");
                outSocketAddress->port = 8080;
                *outRpcCredentials = outCredentials.get();
                return ASDVGateway_StatusCode_OK;
            });
    EXPECT_CALL(*mockJniConversion, jniRpcServerUnitMetadataToJobject(_, _))
            .WillOnce(Return(nullptr));

    auto rpcServerMetadata = fromJObject<JniRpcServerUnitMetadata>(
            nativeFindRpcServer(&mMockEnv, mFakeJniClientObject, toJObject(&params)));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Failed to create JniRpcServerUnitMetadata result");
}

TEST_F(SdvGatewayJniTest, RegisterRpcServerSucceedWhenUnderlyingCallSucceed) {
    ASDVGateway_RegisterRpcServerParams_t params{
            .serviceUnitName = "GrpcServerImpl",
            .unitType =
                    ASDVGateway_UnitType_t{
                            .sdvPackageName = "test.package.interface.name",
                            .serviceBundleName = "TestBundleInterfaces",
                            .unitTypeName = "GrpcServerInterface",
                    },
            .listeningPort = 8080,
            .serverUnitMetadata =
                    ASDVGateway_ServerUnitMetadata_t{
                            .version = 2,
                    },
    };
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_registerRpcServer(_, _, _))
            .WillOnce(Return(ASDVGateway_StatusCode_OK));

    nativeRegisterRpcServer(&mMockEnv, mFakeJniClientObject, toJObject(&params));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
}

TEST_F(SdvGatewayJniTest, RegisterRpcServerThrowsExceptionWhenFailedToConvertInputParams) {
    ASDVGateway_RegisterRpcServerParams_t params{};
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_registerRpcServer(_, _, _))
            .Times(0);
    EXPECT_CALL(*mockJniConversion, fillRegisterRpcServerParamsFromServiceUnitDefinitionJobject)
            .WillOnce([](JNIEnv*, jobject, ASDVGateway_RegisterRpcServerParams_t*,
                         std::vector<uint8_t>*, ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });

    nativeRegisterRpcServer(&mMockEnv, mFakeJniClientObject, toJObject(&params));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
}

TEST_F(SdvGatewayJniTest, NativeCreatePublicationSucceedWhenUnderlyingCallSucceed) {
    constexpr int32_t kPublicationId = 123456;
    ASDVGateway_CreatePublicationParamsV2_t params{
            .serviceUnitName = "mirror-position-adjust-impl-1",
            .unitType =
                    ASDVGateway_UnitType_t{
                            .sdvPackageName = "test.package.interface.name",
                            .serviceBundleName = "TestPublisher",
                            .unitTypeName = "MirrorPositionAdjust",
                    },
            .publisherUnitMetadata =
                    ASDVGateway_PublisherUnitMetadataV2_t{
                            .version = 1,
                            .messageSizeBytes = 64,
                            .messageCount = 16,
                            .topicName = "i_love_topics",
                    },
    };
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_createPublicationV2(_, _, _, _))
            .WillOnce([](const ASDVGateway_Client*, const ASDVGateway_CreatePublicationParamsV2_t*,
                         ASDVGateway_PublicationMetadata_t* outPublicationMetadata,
                         ASDVGateway_Status_t*) {
                outPublicationMetadata->publicationId = kPublicationId;
                return ASDVGateway_StatusCode_OK;
            });

    auto publicationId =
            nativeCreatePublication(&mMockEnv, mFakeJniClientObject, toJObject(&params));

    ASSERT_EQ(publicationId, kPublicationId);
}

TEST_F(SdvGatewayJniTest, NativeCreatePublicationThrowsExceptionWhenFailedToConvertParams) {
    ASDVGateway_CreatePublicationParamsV2_t params{};
    EXPECT_CALL(*mockJniConversion,
                fillCreatePublicationParamsV2FromServiceUnitDefinitionJobject(_, _, _, _, _))
            .WillOnce([](JNIEnv*, jobject, ASDVGateway_CreatePublicationParamsV2_t*,
                         std::vector<uint8_t>*, ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });

    auto publicationId =
            nativeCreatePublication(&mMockEnv, mFakeJniClientObject, toJObject(&params));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
}

TEST_F(SdvGatewayJniTest, NativeCreatePublicationThrowsExceptionWhenUnderlyingCallReturnsError) {
    ASDVGateway_CreatePublicationParamsV2_t params{};
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_createPublicationV2(_, _, _, _))
            .WillOnce([](const ASDVGateway_Client*, const ASDVGateway_CreatePublicationParamsV2_t*,
                         ASDVGateway_PublicationMetadata_t*, ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });

    nativeCreatePublication(&mMockEnv, mFakeJniClientObject, toJObject(&params));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
}

TEST_F(SdvGatewayJniTest, NativePublishMessageSucceedWhenUnderlyingCallSucceed) {
    constexpr int32_t kPublicationId = 123456;
    int8_t messageBytes[] = {0, 1, 2, 3, 4, 5, 6, 7};
    jbyteArray fakeArray = reinterpret_cast<jbyteArray>(1);
    EXPECT_CALL(mMockEnv, GetArrayLength(Pointer(fakeArray))).WillOnce(Return(8));
    EXPECT_CALL(mMockEnv, GetByteArrayElements(Pointer(fakeArray), _))
            .WillOnce(Return(messageBytes));
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_publishMessages(_, _, Eq(8), Eq(kPublicationId), _))
            .WillOnce(Return(ASDVGateway_StatusCode_OK));

    nativePublishMessage(&mMockEnv, mFakeJniClientObject, kPublicationId, fakeArray, 8);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
}

TEST_F(SdvGatewayJniTest, NativeDestroyPublicationSucceedWhenUnderlyingCallSucceed) {
    constexpr int32_t kPublicationId = 123456;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_destroyPublication(_, Eq(kPublicationId), _))
            .WillOnce(Return(ASDVGateway_StatusCode_OK));

    nativeDestroyPublication(&mMockEnv, mFakeJniClientClass, kPublicationId);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
}

TEST_F(SdvGatewayJniTest,
       NativeSubscribeToPublicationWithNotificationsShouldSucceedWhenUnderlyingCallSucceed) {
    constexpr int32_t kPublicationId = 123456;
    constexpr int32_t kMessageSizeBytes = 32;
    constexpr int32_t kMessageCount = 16;
    ASDVGateway_SubscriptionNotificationCallback capturedCallback = nullptr;
    ASDVGateway_SubscriptionNotificationData_t subscriptionData = {
            .notificationType = ASDVGateway_SubscriptionNotificationType_DataAvailable,
    };
    ASDVGateway_SubscriptionNotificationData_t subscriptionDestroyedData = {
            .notificationType = ASDVGateway_SubscriptionNotificationType_PublicationDestroyed,
    };
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_subscribeToPublicationByName(_, _, _,
                                                                /*notificationCallback*/ NotNull(),
                                                                _, _, _))
            .WillOnce([&, this](const ASDVGateway_Client*,
                                const ASDVGateway_SubscribeToPublicationByNameParams_t*,
                                const ASDVGateway_Subscriber_Options_t*,
                                ASDVGateway_SubscriptionNotificationCallback callback, void*,
                                ASDVGateway_PublicationMetadata_t* outPublicationMetadata,
                                ASDVGateway_Status_t*) {
                capturedCallback = callback;
                outPublicationMetadata->publicationId = kPublicationId;
                outPublicationMetadata->messageSizeBytes = kMessageSizeBytes;
                outPublicationMetadata->messageCount = kMessageCount;
                subscriptionData.publication = *outPublicationMetadata;
                subscriptionDestroyedData.publication = *outPublicationMetadata;
                return ASDVGateway_StatusCode_OK;
            });
    ASDVGateway_SubscribeToPublicationByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    EXPECT_CALL(mMockEnv, CallVoidMethodV(_, _, _)).Times(2);
    auto publicationMetadata = fromJObject<JniPublisherUnitMetadata>(
            nativeSubscribeToPublication(&mMockEnv, mFakeJniClientObject, toJObject(&params),
                                         /*minIntervalMs*/ 0, /* fetchLastMessage*/ false));
    capturedCallback(&subscriptionData, nullptr);
    capturedCallback(&subscriptionDestroyedData, nullptr);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
    ASSERT_EQ(publicationMetadata->publicationHandle, kPublicationId);
    ASSERT_EQ(publicationMetadata->messageSizeBytes, kMessageSizeBytes);
    ASSERT_EQ(publicationMetadata->messageCount, kMessageCount);
}

TEST_F(SdvGatewayJniTest,
       NativeSubscribeToPublicationWithoutNotificationsShouldSucceedWhenUnderlyingCallSucceed) {
    constexpr int32_t kPublicationId = 123456;
    constexpr int32_t kMessageSizeBytes = 32;
    constexpr int32_t kMessageCount = 16;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_subscribeToPublicationByName(_, _, _,
                                                                /*notificationCallback*/ nullptr, _,
                                                                _, _))
            .WillOnce([](const ASDVGateway_Client*,
                         const ASDVGateway_SubscribeToPublicationByNameParams_t*,
                         const ASDVGateway_Subscriber_Options_t*,
                         ASDVGateway_SubscriptionNotificationCallback, void*,
                         ASDVGateway_PublicationMetadata_t* outPublicationMetadata,
                         ASDVGateway_Status_t*) {
                outPublicationMetadata->publicationId = kPublicationId;
                outPublicationMetadata->messageSizeBytes = kMessageSizeBytes;
                outPublicationMetadata->messageCount = kMessageCount;
                return ASDVGateway_StatusCode_OK;
            });
    ASDVGateway_SubscribeToPublicationByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    // Negative minIntervalMs to disable notifications.
    auto publicationMetadata = fromJObject<JniPublisherUnitMetadata>(
            nativeSubscribeToPublication(&mMockEnv, mFakeJniClientObject, toJObject(&params),
                                         /*minIntervalMs*/ -1, /* fetchLastMessage*/ false));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
    ASSERT_EQ(publicationMetadata->publicationHandle, kPublicationId);
    ASSERT_EQ(publicationMetadata->messageSizeBytes, kMessageSizeBytes);
    ASSERT_EQ(publicationMetadata->messageCount, kMessageCount);
}

TEST_F(SdvGatewayJniTest,
       NativeSubscribeToPublicationShouldThrowsExceptionWhenMinIntervalMsIsOutOfRange) {
    constexpr int32_t kPublicationId = 123456;
    constexpr int32_t kMessageSizeBytes = 32;
    constexpr int32_t kMessageCount = 16;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_subscribeToPublicationByName(_, _, _, _, _, _, _))
            .Times(0);
    ASDVGateway_SubscribeToPublicationByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };
    // minIntervalMs > max(uint32)
    auto publicationMetadata = fromJObject<JniPublisherUnitMetadata>(
            nativeSubscribeToPublication(&mMockEnv, mFakeJniClientObject, toJObject(&params),
                                         /*minIntervalMs*/ 4294967296,
                                         /* fetchLastMessage*/ false));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INVALID_ARGUMENT);
    ASSERT_EQ(lastException, "minIntervalMs contains an invalid value");
}

TEST_F(SdvGatewayJniTest,
       NativeSubscribeToPublicationShouldThrowsExceptionWhenFailedToConvertParams) {
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_subscribeToPublicationByName(_, _, _, _, _, _, _))
            .Times(0);
    EXPECT_CALL(*mockJniConversion,
                fillSubscribeToPublicationByNameParamsFromServiceUnitIdentifierJobject(_, _, _, _))
            .WillOnce([](JNIEnv*, jobject, ASDVGateway_SubscribeToPublicationByNameParams_t*,
                         ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });
    ASDVGateway_SubscribeToPublicationByNameParams_t params{};
    // minIntervalMs > max(uint32)
    auto publicationMetadata = fromJObject<JniPublisherUnitMetadata>(
            nativeSubscribeToPublication(&mMockEnv, mFakeJniClientObject, toJObject(&params),
                                         /*minIntervalMs*/ 1, /* fetchLastMessage*/ false));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
}

TEST_F(SdvGatewayJniTest,
       NativeSubscribeToPublicationShouldThrowsExceptionWhenUnderlyingCallFails) {
    constexpr int32_t kPublicationId = 123456;
    constexpr int32_t kMessageSizeBytes = 32;
    constexpr int32_t kMessageCount = 16;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_subscribeToPublicationByName(_, _, _, _, _, _, _))
            .WillOnce([](const ASDVGateway_Client*,
                         const ASDVGateway_SubscribeToPublicationByNameParams_t*,
                         const ASDVGateway_Subscriber_Options_t*,
                         ASDVGateway_SubscriptionNotificationCallback, void*,
                         ASDVGateway_PublicationMetadata_t*, ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });
    ASDVGateway_SubscribeToPublicationByNameParams_t params{
            .sdvVmName = "vm1",
            .packageName = "test.package.impl.name",
            .serviceBundleName = "TestBundleImpl",
            .serviceUnitName = "GrpcServerImpl",
    };

    auto publicationMetadata = fromJObject<JniPublisherUnitMetadata>(
            nativeSubscribeToPublication(&mMockEnv, mFakeJniClientObject, toJObject(&params), 0,
                                         /* fetchLastMessage*/ false));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
}

TEST_F(SdvGatewayJniTest, NativeReadMessageShouldSucceedWhenUnderlyingCallSucceed) {
    constexpr int32_t kPublicationId = 123456;
    constexpr int32_t kMessageSizeBytes = 32;
    constexpr int32_t kMessageCount = 16;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(_, Eq(kPublicationId), _, Eq(32), _, _))
            .WillOnce([](ASDVGateway_Client*, int32_t, uint8_t*, uint32_t,
                         uint32_t* outActualMessageCount, ASDVGateway_Status_t*) {
                *outActualMessageCount = 1;
                return ASDVGateway_StatusCode_OK;
            });
    jbyteArray fakeByteArrayHandle = reinterpret_cast<jbyteArray>(1);
    EXPECT_CALL(mMockEnv, NewByteArray(kMessageSizeBytes)).WillOnce(Return(fakeByteArrayHandle));
    EXPECT_CALL(mMockEnv,
                SetByteArrayRegion(Pointer(fakeByteArrayHandle), _, Eq(kMessageSizeBytes), _));

    auto result =
            nativeReadMessage(&mMockEnv, mFakeJniClientClass, kPublicationId, kMessageSizeBytes);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
    ASSERT_EQ(result, fakeByteArrayHandle);
}

TEST_F(SdvGatewayJniTest, NativeReadMessageShouldThrowExceptionWhenFailedToCreateBuffer) {
    constexpr int32_t kPublicationId = 123456;
    constexpr int32_t kMessageSizeBytes = 32;
    constexpr int32_t kMessageCount = 16;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(_, Eq(kPublicationId), _, Eq(32), _, _))
            .WillOnce([](ASDVGateway_Client*, int32_t, uint8_t*, uint32_t,
                         uint32_t* outActualMessageCount, ASDVGateway_Status_t*) {
                *outActualMessageCount = 1;
                return ASDVGateway_StatusCode_OK;
            });
    EXPECT_CALL(mMockEnv, NewByteArray(kMessageSizeBytes)).WillOnce(Return(nullptr));

    auto result =
            nativeReadMessage(&mMockEnv, mFakeJniClientClass, kPublicationId, kMessageSizeBytes);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
    ASSERT_EQ(lastException, "Failed to allocate byte[] for read message");
    ASSERT_EQ(result, nullptr);
}

TEST_F(SdvGatewayJniTest, NativeReadMessageShouldReturnNullWhenUnderlyingCallReturnsNoMessage) {
    constexpr int32_t kPublicationId = 123456;
    constexpr int32_t kMessageSizeBytes = 32;
    constexpr int32_t kMessageCount = 16;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(_, Eq(kPublicationId), _, Eq(32), _, _))
            .WillOnce([](ASDVGateway_Client*, int32_t, uint8_t*, uint32_t,
                         uint32_t* outActualMessageCount, ASDVGateway_Status_t* outStatus) {
                *outActualMessageCount = 0;
                return outStatus->statusCode = ASDVGateway_StatusCode_UNAVAILABLE;
            });
    EXPECT_CALL(mMockEnv, NewByteArray(kMessageSizeBytes)).Times(0);

    auto result =
            nativeReadMessage(&mMockEnv, mFakeJniClientClass, kPublicationId, kMessageSizeBytes);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
    ASSERT_EQ(result, nullptr);
}

TEST_F(SdvGatewayJniTest,
       NativeReadMessageShouldReturnNullWhenUnderlyingCallReturnsNoMessageWithOk) {
    constexpr int32_t kPublicationId = 123456;
    constexpr int32_t kMessageSizeBytes = 32;
    constexpr int32_t kMessageCount = 16;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(_, Eq(kPublicationId), _, Eq(32), _, _))
            .WillOnce([](ASDVGateway_Client*, int32_t, uint8_t*, uint32_t,
                         uint32_t* outActualMessageCount, ASDVGateway_Status_t*) {
                *outActualMessageCount = 0;
                return ASDVGateway_StatusCode_OK;
            });
    EXPECT_CALL(mMockEnv, NewByteArray(kMessageSizeBytes)).Times(0);

    auto result =
            nativeReadMessage(&mMockEnv, mFakeJniClientClass, kPublicationId, kMessageSizeBytes);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
    ASSERT_EQ(result, nullptr);
}

TEST_F(SdvGatewayJniTest, NativeReadMessageShouldThrowExceptionWhenUnderlyingCallReturnsError) {
    constexpr int32_t kPublicationId = 123456;
    constexpr int32_t kMessageSizeBytes = 32;
    constexpr int32_t kMessageCount = 16;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(_, Eq(kPublicationId), _, Eq(32), _, _))
            .WillOnce([](ASDVGateway_Client*, int32_t, uint8_t*, uint32_t,
                         uint32_t* outActualMessageCount, ASDVGateway_Status_t* outStatus) {
                *outActualMessageCount = 0;
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });
    EXPECT_CALL(mMockEnv, NewByteArray(kMessageSizeBytes)).Times(0);

    auto result =
            nativeReadMessage(&mMockEnv, mFakeJniClientClass, kPublicationId, kMessageSizeBytes);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
    ASSERT_EQ(result, nullptr);
}

TEST_F(SdvGatewayJniTest, NativeReadMessageListShouldSucceedWhenUnderlyingCallReturnsMessage) {
    constexpr int32_t kPublicationId = 123456;
    constexpr int32_t kMessageSizeBytes = 32;
    constexpr int32_t kMessageCount = 16;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(_, Eq(kPublicationId), _, Eq(32), _, _))
            .WillOnce([](ASDVGateway_Client*, int32_t, uint8_t*, uint32_t,
                         uint32_t* outActualMessageCount, ASDVGateway_Status_t*) {
                *outActualMessageCount = 1;
                return ASDVGateway_StatusCode_OK;
            });
    jbyteArray fakeByteArrayHandle = reinterpret_cast<jbyteArray>(1);
    internal::expectByteArrayList(mMockEnv);

    auto result = nativeReadMessageList(&mMockEnv, mFakeJniClientClass, kPublicationId,
                                        kMessageSizeBytes, 1);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
    ASSERT_NE(result, nullptr);
}

TEST_F(SdvGatewayJniTest, NativeReadMessageListShouldReturnNullWhenUnderlyingCallReturnsNoMessage) {
    constexpr int32_t kPublicationId = 123456;
    constexpr int32_t kMessageSizeBytes = 32;
    constexpr int32_t kMessageCount = 16;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(_, Eq(kPublicationId), _, Eq(32), _, _))
            .WillOnce([](ASDVGateway_Client*, int32_t, uint8_t*, uint32_t,
                         uint32_t* outActualMessageCount, ASDVGateway_Status_t*) {
                *outActualMessageCount = 0;
                return ASDVGateway_StatusCode_OK;
            });

    auto result = nativeReadMessageList(&mMockEnv, mFakeJniClientClass, kPublicationId,
                                        kMessageSizeBytes, 1);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
    ASSERT_EQ(result, nullptr);
}

TEST_F(SdvGatewayJniTest,
       NativeReadMessageListShouldReturnNullWhenUnderlyingCallReturnsNoMessageWithUnavailable) {
    constexpr int32_t kPublicationId = 123456;
    constexpr int32_t kMessageSizeBytes = 32;
    constexpr int32_t kMessageCount = 16;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(_, Eq(kPublicationId), _, Eq(32), _, _))
            .WillOnce([](ASDVGateway_Client*, int32_t, uint8_t*, uint32_t,
                         uint32_t* outActualMessageCount, ASDVGateway_Status_t* outStatus) {
                *outActualMessageCount = 0;
                return outStatus->statusCode = ASDVGateway_StatusCode_UNAVAILABLE;
            });

    auto result = nativeReadMessageList(&mMockEnv, mFakeJniClientClass, kPublicationId,
                                        kMessageSizeBytes, 1);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
    ASSERT_EQ(result, nullptr);
}

TEST_F(SdvGatewayJniTest, NativeReadMessageListShouldReturnNullWhenUnderlyingCallReturnsError) {
    constexpr int32_t kPublicationId = 123456;
    constexpr int32_t kMessageSizeBytes = 32;
    constexpr int32_t kMessageCount = 16;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readAvailableMessages(_, Eq(kPublicationId), _, Eq(32), _, _))
            .WillOnce([](ASDVGateway_Client*, int32_t, uint8_t*, uint32_t, uint32_t*,
                         ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });

    auto result = nativeReadMessageList(&mMockEnv, mFakeJniClientClass, kPublicationId,
                                        kMessageSizeBytes, 1);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
    ASSERT_EQ(result, nullptr);
}

TEST_F(SdvGatewayJniTest, NativeReadMessageListWithInvalidMessageCountShouldGetException) {
    constexpr int32_t kPublicationId = 123456;
    constexpr int32_t kMessageSizeBytes = 32;

    auto result = nativeReadMessageList(&mMockEnv, mFakeJniClientClass, kPublicationId,
                                        kMessageSizeBytes, /* messageCount */ 0);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INVALID_ARGUMENT);
    ASSERT_EQ(lastException, "desiredMessageCount must be > 0");
    ASSERT_EQ(result, nullptr);
}

TEST_F(SdvGatewayJniTest,
       NativeReadLatestAvailableMessageListShouldSucceedWhenUnderlyingCallReturnsMessage) {
    constexpr int32_t kPublicationId = 123456;
    constexpr int32_t kMessageSizeBytes = 32;
    constexpr int32_t kMessageCount = 16;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readLatestAvailableMessages(_, Eq(kPublicationId), _, Eq(32), _,
                                                               _))
            .WillOnce([](ASDVGateway_Client*, int32_t, uint8_t*, uint32_t,
                         uint32_t* outActualMessageCount, ASDVGateway_Status_t*) {
                *outActualMessageCount = 1;
                return ASDVGateway_StatusCode_OK;
            });
    jbyteArray fakeByteArrayHandle = reinterpret_cast<jbyteArray>(1);
    internal::expectByteArrayList(mMockEnv);

    auto result = nativeReadLatestAvailableMessageList(&mMockEnv, mFakeJniClientClass,
                                                       kPublicationId, kMessageSizeBytes, 1);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
    ASSERT_NE(result, nullptr);
}

TEST_F(SdvGatewayJniTest,
       NativeReadLatestAvailableMessageListShouldReturnNullWhenUnderlyingCallReturnsNoMessage) {
    constexpr int32_t kPublicationId = 123456;
    constexpr int32_t kMessageSizeBytes = 32;
    constexpr int32_t kMessageCount = 16;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readLatestAvailableMessages(_, Eq(kPublicationId), _, Eq(32), _,
                                                               _))
            .WillOnce([](ASDVGateway_Client*, int32_t, uint8_t*, uint32_t,
                         uint32_t* outActualMessageCount, ASDVGateway_Status_t*) {
                *outActualMessageCount = 0;
                return ASDVGateway_StatusCode_OK;
            });

    auto result = nativeReadLatestAvailableMessageList(&mMockEnv, mFakeJniClientClass,
                                                       kPublicationId, kMessageSizeBytes, 1);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
    ASSERT_EQ(result, nullptr);
}

TEST_F(SdvGatewayJniTest,
       NativeReadLatestAvailableMessageListShouldReturnNullWhenUnderlyingCallReturnsUnavailable) {
    constexpr int32_t kPublicationId = 123456;
    constexpr int32_t kMessageSizeBytes = 32;
    constexpr int32_t kMessageCount = 16;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readLatestAvailableMessages(_, Eq(kPublicationId), _, Eq(32), _,
                                                               _))
            .WillOnce([](ASDVGateway_Client*, int32_t, uint8_t*, uint32_t,
                         uint32_t* outActualMessageCount, ASDVGateway_Status_t* outStatus) {
                *outActualMessageCount = 0;
                return outStatus->statusCode = ASDVGateway_StatusCode_UNAVAILABLE;
            });

    auto result = nativeReadLatestAvailableMessageList(&mMockEnv, mFakeJniClientClass,
                                                       kPublicationId, kMessageSizeBytes, 1);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
    ASSERT_EQ(result, nullptr);
}

TEST_F(SdvGatewayJniTest,
       NativeReadLatestAvailableMessageListShouldReturnNullWhenUnderlyingCallReturnsError) {
    constexpr int32_t kPublicationId = 123456;
    constexpr int32_t kMessageSizeBytes = 32;
    constexpr int32_t kMessageCount = 16;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_readLatestAvailableMessages(_, Eq(kPublicationId), _, Eq(32), _,
                                                               _))
            .WillOnce([](ASDVGateway_Client*, int32_t, uint8_t*, uint32_t, uint32_t*,
                         ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });

    auto result = nativeReadLatestAvailableMessageList(&mMockEnv, mFakeJniClientClass,
                                                       kPublicationId, kMessageSizeBytes, 1);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
    ASSERT_EQ(result, nullptr);
}

TEST_F(SdvGatewayJniTest,
       NativeReadLatestAvailableMessageListWithInvalidMessageCountShouldGetException) {
    constexpr int32_t kPublicationId = 123456;
    constexpr int32_t kMessageSizeBytes = 32;

    auto result =
            nativeReadLatestAvailableMessageList(&mMockEnv, mFakeJniClientClass, kPublicationId,
                                                 kMessageSizeBytes, /* messageCount */ 0);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INVALID_ARGUMENT);
    ASSERT_EQ(lastException, "desiredMessageCount must be > 0");
    ASSERT_EQ(result, nullptr);
}

TEST_F(SdvGatewayJniTest, NativeCloseSubscriptionShouldSucceedWhenUnderlyingCallSucceed) {
    constexpr int32_t kPublicationId = 123456;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_unsubscribeFromPublication(_, Eq(kPublicationId), _))
            .WillOnce(Return(ASDVGateway_StatusCode_OK));

    nativeCloseSubscription(&mMockEnv, mFakeJniClientClass, kPublicationId);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
}

TEST_F(SdvGatewayJniTest,
       NativeRegisterListenerForServiceUnitChangeByNameSucceedWhenUnderlyingCallSucceed) {
    ASDVGateway_UnitNameDiscoveryArgs_t unitNameDiscoveryArgs =
            ASDVGateway_UnitNameDiscoveryArgs_t{.sdvVmName = "instance1",
                                                .packageName = "com.sdv.oem.user_preferences",
                                                .serviceBundleName = "UserPreferencesServiceBundle",
                                                .serviceUnitName = "default"};
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_registerListenerForServiceUnitChangeByName(_, _, _, _, _, _))
            .WillOnce(
                    DoAll(SetArgPointee<4>(reinterpret_cast<
                                           ASDVGateway_ServiceUnitChangeByNameListenerHandle*>(1)),
                          Return(ASDVGateway_StatusCode_OK)));
    constexpr jlong fakeJListenerId = 1;

    auto returnHandle =
            nativeRegisterListenerForServiceUnitChangeByName(&mMockEnv, mFakeJniClientClass,
                                                             fakeJListenerId,
                                                             toJObject(&unitNameDiscoveryArgs));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
    ASSERT_NE(returnHandle, 0);
}

TEST_F(SdvGatewayJniTest,
       NativeRegisterListenerForServiceUnitChangeByNameRegistersServiceUnitChangeCallback) {
    ASDVGateway_ServiceUnitChangeListenerCallback capturedCallback = nullptr;
    void* capturedUserData;
    ASDVGateway_ServiceUnitDefinition* fakeUnitDefinition =
            reinterpret_cast<ASDVGateway_ServiceUnitDefinition*>(1);
    ASDVGateway_UnitNameDiscoveryArgs_t unitNameDiscoveryArgs =
            ASDVGateway_UnitNameDiscoveryArgs_t{.sdvVmName = "instance1",
                                                .packageName = "com.sdv.oem.user_preferences",
                                                .serviceBundleName = "UserPreferencesServiceBundle",
                                                .serviceUnitName = "default"};
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_registerListenerForServiceUnitChangeByName(_, _, _, _, _, _))
            .WillOnce([&](const ASDVGateway_Client*, const ASDVGateway_UnitNameDiscoveryArgs_t*,
                          ASDVGateway_ServiceUnitChangeListenerCallback callback, void* userData,
                          ASDVGateway_ServiceUnitChangeByNameListenerHandle**,
                          ASDVGateway_Status_t*) {
                capturedCallback = callback;
                capturedUserData = userData;
                return ASDVGateway_StatusCode_OK;
            });
    constexpr jlong fakeJListenerId = 1;
    EXPECT_CALL(mMockEnv, CallVoidMethodV(_, _, _));

    auto returnHandle =
            nativeRegisterListenerForServiceUnitChangeByName(&mMockEnv, mFakeJniClientClass,
                                                             fakeJListenerId,
                                                             toJObject(&unitNameDiscoveryArgs));
    ASSERT_NE(capturedCallback, nullptr);
    capturedCallback(ASDVGateway_ServiceUnitChangeEventType_REGISTERED, fakeUnitDefinition,
                     capturedUserData);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
    ASSERT_EQ(returnHandle, 0);
}

TEST_F(SdvGatewayJniTest,
       NativeRegisterListenerForServiceUnitChangeByNameThrowsExceptionWhenUnderlyingCallFailed) {
    ASDVGateway_UnitNameDiscoveryArgs_t unitNameDiscoveryArgs;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_registerListenerForServiceUnitChangeByName(_, _, _, _, _, _))
            .WillOnce([](const ASDVGateway_Client*, const ASDVGateway_UnitNameDiscoveryArgs_t*,
                         ASDVGateway_ServiceUnitChangeListenerCallback, void*,
                         ASDVGateway_ServiceUnitChangeByNameListenerHandle**,
                         ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });
    constexpr jlong fakeJListenerId = 1;

    auto returnHandle =
            nativeRegisterListenerForServiceUnitChangeByName(&mMockEnv, mFakeJniClientClass,
                                                             fakeJListenerId,
                                                             toJObject(&unitNameDiscoveryArgs));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
    ASSERT_EQ(lastException, "");
    ASSERT_EQ(returnHandle, 0);
}

TEST_F(SdvGatewayJniTest,
       NativeRegisterListenerForServiceUnitChangeByNameThrowsExceptionWhenFailedToConvertParams) {
    ASDVGateway_UnitNameDiscoveryArgs_t unitNameDiscoveryArgs;
    EXPECT_CALL(*mockJniConversion,
                fillUnitNameDiscoveryArgsFromServiceUnitIdentifierJobject(_, _, _, _))
            .WillOnce([](JNIEnv*, jobject, ASDVGateway_UnitNameDiscoveryArgs_t*,
                         ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_registerListenerForServiceUnitChangeByName(_, _, _, _, _, _))
            .Times(0);
    constexpr jlong fakeJListenerId = 1;

    auto returnHandle =
            nativeRegisterListenerForServiceUnitChangeByName(&mMockEnv, mFakeJniClientClass,
                                                             fakeJListenerId,
                                                             toJObject(&unitNameDiscoveryArgs));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
    ASSERT_EQ(returnHandle, 0);
}

TEST_F(SdvGatewayJniTest,
       NativeRegisterListenerForServiceUnitChangeByTypeSucceedWhenUnderlyingCallSucceed) {
    ASDVGateway_UnitType_t unitTypeToBeDiscovered = ASDVGateway_UnitType_t{
            .sdvPackageName = "a.b.c",
            .serviceBundleName = "BundleName",
            .unitTypeName = "TypeName",
    };
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_registerListenerForServiceUnitChangeByType(_, _, _, _, _, _))
            .WillOnce(
                    DoAll(SetArgPointee<4>(reinterpret_cast<
                                           ASDVGateway_ServiceUnitChangeByTypeListenerHandle*>(1)),
                          Return(ASDVGateway_StatusCode_OK)));
    constexpr jlong fakeJListenerId = 1;

    auto returnHandle =
            nativeRegisterListenerForServiceUnitChangeByType(&mMockEnv, mFakeJniClientClass,
                                                             fakeJListenerId,
                                                             toJObject(&unitTypeToBeDiscovered));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
    ASSERT_NE(returnHandle, 0);
}

TEST_F(SdvGatewayJniTest,
       NativeRegisterListenerForServiceUnitChangeByTypeThrowsExceptionWhenUnderlyingCallFailed) {
    ASDVGateway_UnitType_t unitTypeToBeDiscovered = ASDVGateway_UnitType_t{
            .sdvPackageName = "a.b.c",
            .serviceBundleName = "BundleName",
            .unitTypeName = "TypeName",
    };
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_registerListenerForServiceUnitChangeByType(_, _, _, _, _, _))
            .WillOnce([](const ASDVGateway_Client*, const ASDVGateway_UnitType_t*,
                         ASDVGateway_ServiceUnitChangeListenerCallback, void*,
                         ASDVGateway_ServiceUnitChangeByTypeListenerHandle**,
                         ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });
    constexpr jlong fakeJListenerId = 1;

    auto returnHandle =
            nativeRegisterListenerForServiceUnitChangeByType(&mMockEnv, mFakeJniClientClass,
                                                             fakeJListenerId,
                                                             toJObject(&unitTypeToBeDiscovered));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
    ASSERT_EQ(lastException, "");
    ASSERT_EQ(returnHandle, 0);
}

TEST_F(SdvGatewayJniTest,
       NativeRegisterListenerForServiceUnitChangeByTypeThrowsExceptionWhenFailedToConvertParams) {
    ASDVGateway_UnitType_t unitTypeToBeDiscovered = ASDVGateway_UnitType_t{};
    ON_CALL(*mockJniConversion, fillUnitTypeFromUnitTypeJobject(_, _, _, _))
            .WillByDefault(
                    [](JNIEnv*, jobject, ASDVGateway_UnitType_t*, ASDVGateway_Status_t* outStatus) {
                        return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
                    });
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_registerListenerForServiceUnitChangeByType(_, _, _, _, _, _))
            .Times(0);
    constexpr jlong fakeJListenerId = 1;

    auto returnHandle =
            nativeRegisterListenerForServiceUnitChangeByType(&mMockEnv, mFakeJniClientClass,
                                                             fakeJListenerId,
                                                             toJObject(&unitTypeToBeDiscovered));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
    ASSERT_EQ(returnHandle, 0);
}

TEST_F(SdvGatewayJniTest,
       NativeUnregisterListenerForServiceUnitChangeByNameSucceedWhenUnderlyingCallSucceed) {
    jlong fakeHandle = 1;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_unregisterListenerForServiceUnitChangeByName(_, _, _))
            .WillOnce(Return(ASDVGateway_StatusCode_OK));

    nativeUnregisterListenerForServiceUnitChangeByName(&mMockEnv, mFakeJniClientClass, fakeHandle);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
}

TEST_F(SdvGatewayJniTest,
       NativeUnregisterListenerForServiceUnitChangeByNameThrowsExceptionWhenUnderlyingCallFailed) {
    jlong fakeHandle = 1;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_unregisterListenerForServiceUnitChangeByName(_, _, _))
            .WillOnce([](const ASDVGateway_Client*,
                         ASDVGateway_ServiceUnitChangeByNameListenerHandle*,
                         ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });

    nativeUnregisterListenerForServiceUnitChangeByName(&mMockEnv, mFakeJniClientClass, fakeHandle);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
}

TEST_F(SdvGatewayJniTest,
       NativeUnregisterListenerForServiceUnitChangeByTypeSucceedWhenUnderlyingCallSucceed) {
    jlong fakeHandle = 1;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_unregisterListenerForServiceUnitChangeByType(_, _, _))
            .WillOnce(Return(ASDVGateway_StatusCode_OK));

    nativeUnregisterListenerForServiceUnitChangeByType(&mMockEnv, mFakeJniClientClass, fakeHandle);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
}

TEST_F(SdvGatewayJniTest,
       NativeUnregisterListenerForServiceUnitChangeByTypeThrowsExceptionWhenUnderlyingCallFailed) {
    jlong fakeHandle = 1;
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_unregisterListenerForServiceUnitChangeByType(_, _, _))
            .WillOnce([](const ASDVGateway_Client*,
                         ASDVGateway_ServiceUnitChangeByTypeListenerHandle*,
                         ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });

    nativeUnregisterListenerForServiceUnitChangeByType(&mMockEnv, mFakeJniClientClass, fakeHandle);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
}

TEST_F(SdvGatewayJniTest, NativeListServiceUnitsByNameReturnsServiceUnitWhenUnderlyingCallSucceed) {
    auto unitNameDiscoveryArgs =
            ASDVGateway_UnitNameDiscoveryArgs_t{.sdvVmName = "instance1",
                                                .packageName = "com.sdv.oem.user_preferences",
                                                .serviceBundleName = "UserPreferencesServiceBundle",
                                                .serviceUnitName = "default"};
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_fetchServiceUnitsByName(_, _, _, _, _))
            .WillOnce([](const ASDVGateway_Client*, const ASDVGateway_UnitNameDiscoveryArgs_t*,
                         ASDVGateway_FetchServiceUnitsCallback callback, void* userData,
                         ASDVGateway_Status_t*) {
                callback(reinterpret_cast<ASDVGateway_ServiceUnitDefinition*>(1), userData);
                return ASDVGateway_StatusCode_OK;
            });
    EXPECT_CALL(mMockEnv, NewObjectArray(Eq(1), _, _))
            .WillOnce(Return(reinterpret_cast<jobjectArray>(1)));

    auto response = nativeListServiceUnitsByName(&mMockEnv, mFakeJniClientClass,
                                                 toJObject(&unitNameDiscoveryArgs));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
    ASSERT_NE(response, nullptr);
}

TEST_F(SdvGatewayJniTest, NativeListServiceUnitsByNameThrowsExceptionWhenFailedToConvertParams) {
    auto unitNameDiscoveryArgs =
            ASDVGateway_UnitNameDiscoveryArgs_t{.sdvVmName = "instance1",
                                                .packageName = "com.sdv.oem.user_preferences",
                                                .serviceBundleName = "UserPreferencesServiceBundle",
                                                .serviceUnitName = "default"};
    EXPECT_CALL(*mockJniConversion,
                fillUnitNameDiscoveryArgsFromServiceUnitIdentifierJobject(_, _, _, _))
            .WillOnce([](JNIEnv*, jobject, ASDVGateway_UnitNameDiscoveryArgs_t*,
                         ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_fetchServiceUnitsByName(_, _, _, _, _))
            .Times(0);
    EXPECT_CALL(mMockEnv, NewObjectArray(Eq(1), _, _)).Times(0);

    auto response = nativeListServiceUnitsByName(&mMockEnv, mFakeJniClientClass,
                                                 toJObject(&unitNameDiscoveryArgs));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
    ASSERT_EQ(response, nullptr);
}

TEST_F(SdvGatewayJniTest, NativeListServiceUnitsByNameThrowsExceptionWhenUnderlyingCallFailed) {
    auto unitNameDiscoveryArgs =
            ASDVGateway_UnitNameDiscoveryArgs_t{.sdvVmName = "instance1",
                                                .packageName = "com.sdv.oem.user_preferences",
                                                .serviceBundleName = "UserPreferencesServiceBundle",
                                                .serviceUnitName = "default"};
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_fetchServiceUnitsByName(_, _, _, _, _))
            .WillOnce([](const ASDVGateway_Client*, const ASDVGateway_UnitNameDiscoveryArgs_t*,
                         ASDVGateway_FetchServiceUnitsCallback, void*,
                         ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });
    EXPECT_CALL(mMockEnv, NewObjectArray(Eq(1), _, _)).Times(0);

    auto response = nativeListServiceUnitsByName(&mMockEnv, mFakeJniClientClass,
                                                 toJObject(&unitNameDiscoveryArgs));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
}

TEST_F(SdvGatewayJniTest,
       NativeListServiceUnitsByNameThrowsExceptionWhenFailedToCreateReturnArray) {
    auto unitNameDiscoveryArgs =
            ASDVGateway_UnitNameDiscoveryArgs_t{.sdvVmName = "instance1",
                                                .packageName = "com.sdv.oem.user_preferences",
                                                .serviceBundleName = "UserPreferencesServiceBundle",
                                                .serviceUnitName = "default"};
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_fetchServiceUnitsByName(_, _, _, _, _))
            .WillOnce([](const ASDVGateway_Client*, const ASDVGateway_UnitNameDiscoveryArgs_t*,
                         ASDVGateway_FetchServiceUnitsCallback callback, void* userData,
                         ASDVGateway_Status_t*) {
                callback(reinterpret_cast<ASDVGateway_ServiceUnitDefinition*>(1), userData);
                return ASDVGateway_StatusCode_OK;
            });
    EXPECT_CALL(mMockEnv, NewObjectArray(Eq(1), _, _)).WillOnce(Return(nullptr));

    auto response = nativeListServiceUnitsByName(&mMockEnv, mFakeJniClientClass,
                                                 toJObject(&unitNameDiscoveryArgs));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
    ASSERT_EQ(lastException, "Failed to create Java result array");
    ASSERT_EQ(response, nullptr);
}

TEST_F(SdvGatewayJniTest,
       NativeIsProcessBoundToSdvRpcNetworkInterfaceReturnsTrueWhenUnderlyingCallReturnsTrue) {
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_isProcessBoundToSdvRpcNetworkInterface(_))
            .WillOnce(Return(true));

    auto response = nativeIsProcessBoundToSdvRpcNetworkInterface(&mMockEnv, mFakeJniClientClass);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
    ASSERT_EQ(response, JNI_TRUE);
}

TEST_F(SdvGatewayJniTest,
       NativeIsProcessBoundToSdvRpcNetworkInterfaceReturnsFalseWhenUnderlyingCallReturnsFalse) {
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_isProcessBoundToSdvRpcNetworkInterface(_))
            .WillOnce(Return(false));

    auto response = nativeIsProcessBoundToSdvRpcNetworkInterface(&mMockEnv, mFakeJniClientClass);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
    ASSERT_EQ(response, JNI_FALSE);
}

TEST_F(SdvGatewayJniTest, NativeUnbindProcessFromSdvRpcNetworkInterfaceWrapsUnderlyingMethod) {
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_unbindProcessFromSdvRpcNetworkInterface(_, _))
            .WillOnce(Return(ASDVGateway_StatusCode_OK));

    nativeUnbindProcessFromSdvRpcNetworkInterface(&mMockEnv, mFakeJniClientClass);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
}

TEST_F(SdvGatewayJniTest, NativeBindProcessToSdvRpcNetworkInterfaceWrapsUnderlyingMethod) {
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_bindProcessToSdvRpcNetworkInterface(_, _))
            .WillOnce(Return(ASDVGateway_StatusCode_OK));

    nativeBindProcessToSdvRpcNetworkInterface(&mMockEnv, mFakeJniClientClass);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
}

TEST_F(SdvGatewayJniTest, NativeUnregisterRpcServerSucceedWhenUnderlyingCallSucceed) {
    jstring serviceNameString = reinterpret_cast<jstring>(1);
    EXPECT_CALL(*MockLibSdvgatewayClient::instance, ASDVGateway_Client_unregisterRpcServer(_, _, _))
            .WillOnce(Return(ASDVGateway_StatusCode_OK));

    nativeUnregisterRpcServer(&mMockEnv, mFakeJniClientClass, serviceNameString);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
}

TEST_F(SdvGatewayJniTest, NativeUnregisterRpcServerThrowsExceptionWhenFailedToConvertInputParams) {
    jstring serviceNameString = reinterpret_cast<jstring>(1);
    EXPECT_CALL(*mockJniConversion,
                fillUnregisterRpcServerParamsFromServiceUnitNameJstring(_, _, _, _))
            .WillOnce([](JNIEnv*, jstring, ASDVGateway_UnregisterRpcServerParams_t*,
                         ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });

    nativeUnregisterRpcServer(&mMockEnv, mFakeJniClientClass, serviceNameString);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
}

TEST_F(SdvGatewayJniTest, NativeListServiceUnitsByTypeReturnsServiceUnitWhenUnderlyingCallSucceed) {
    auto unitTypeToBeDiscovered = ASDVGateway_UnitType_t{
            .sdvPackageName = "a.b.c",
            .serviceBundleName = "BundleName",
            .unitTypeName = "TypeName",
    };
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_fetchServiceUnitsByType(_, _, _, _, _))
            .WillOnce([](const ASDVGateway_Client*, const ASDVGateway_UnitType_t*,
                         ASDVGateway_FetchServiceUnitsCallback callback, void* userData,
                         ASDVGateway_Status_t*) {
                callback(reinterpret_cast<ASDVGateway_ServiceUnitDefinition*>(1), userData);
                return ASDVGateway_StatusCode_OK;
            });
    EXPECT_CALL(mMockEnv, NewObjectArray(Eq(1), _, _))
            .WillOnce(Return(reinterpret_cast<jobjectArray>(1)));

    auto response = nativeListServiceUnitsByType(&mMockEnv, mFakeJniClientClass,
                                                 toJObject(&unitTypeToBeDiscovered));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::OK);
    ASSERT_EQ(lastException, "");
    ASSERT_NE(response, nullptr);
}

TEST_F(SdvGatewayJniTest,
       NativeListServiceUnitsByTypeThrowsExceptionWhenFailedToConvertInputParams) {
    auto unitTypeToBeDiscovered = ASDVGateway_UnitType_t{};
    EXPECT_CALL(*mockJniConversion, fillUnitTypeFromUnitTypeJobject(_, _, _, _))
            .WillOnce(
                    [](JNIEnv*, jobject, ASDVGateway_UnitType_t*, ASDVGateway_Status_t* outStatus) {
                        return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
                    });
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_fetchServiceUnitsByType(_, _, _, _, _))
            .Times(0);
    EXPECT_CALL(mMockEnv, NewObjectArray(Eq(1), _, _)).Times(0);

    auto response = nativeListServiceUnitsByType(&mMockEnv, mFakeJniClientClass,
                                                 toJObject(&unitTypeToBeDiscovered));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
}

TEST_F(SdvGatewayJniTest, NativeListServiceUnitsByTypeThrowsExceptionWhenUnderlyingCallFailed) {
    auto unitTypeToBeDiscovered = ASDVGateway_UnitType_t{
            .sdvPackageName = "a.b.c",
            .serviceBundleName = "BundleName",
            .unitTypeName = "TypeName",
    };
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_fetchServiceUnitsByType(_, _, _, _, _))
            .WillOnce([](const ASDVGateway_Client*, const ASDVGateway_UnitType_t*,
                         ASDVGateway_FetchServiceUnitsCallback, void*,
                         ASDVGateway_Status_t* outStatus) {
                return outStatus->statusCode = ASDVGateway_StatusCode_INTERNAL;
            });
    EXPECT_CALL(mMockEnv, NewObjectArray(Eq(1), _, _)).Times(0);

    auto response = nativeListServiceUnitsByType(&mMockEnv, mFakeJniClientClass,
                                                 toJObject(&unitTypeToBeDiscovered));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
}

TEST_F(SdvGatewayJniTest,
       NativeListServiceUnitsByTypeReturnsServiceUnitWhenFailedToCreateReturnArray) {
    auto unitTypeToBeDiscovered = ASDVGateway_UnitType_t{
            .sdvPackageName = "a.b.c",
            .serviceBundleName = "BundleName",
            .unitTypeName = "TypeName",
    };
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_fetchServiceUnitsByType(_, _, _, _, _))
            .WillOnce([](const ASDVGateway_Client*, const ASDVGateway_UnitType_t*,
                         ASDVGateway_FetchServiceUnitsCallback callback, void* userData,
                         ASDVGateway_Status_t*) {
                callback(reinterpret_cast<ASDVGateway_ServiceUnitDefinition*>(1), userData);
                return ASDVGateway_StatusCode_OK;
            });
    EXPECT_CALL(mMockEnv, NewObjectArray(Eq(1), _, _)).WillOnce(Return(nullptr));

    auto response = nativeListServiceUnitsByType(&mMockEnv, mFakeJniClientClass,
                                                 toJObject(&unitTypeToBeDiscovered));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::INTERNAL);
    ASSERT_EQ(lastException, "Failed to create Java result array");
    ASSERT_EQ(response, nullptr);
}

class SdvGatewayJniNotInitializedTest : public SdvGatewayJniInitTest {};

TEST_F(SdvGatewayJniNotInitializedTest, NativeCloseThrowsException) {
    nativeClose(&mMockEnv, mFakeJniClientObject);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Native SDV Gateway client instance is not inited");
}

TEST_F(SdvGatewayJniNotInitializedTest, NativeGetOwnServiceFqinAsStringThrowsException) {
    nativeGetOwnServiceFqinAsString(&mMockEnv, mFakeJniClientObject);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Native client not created. Was initComms not called?");
}

TEST_F(SdvGatewayJniNotInitializedTest, NativeVerifyRpcClientAuthorizationThrowsException) {
    nativeVerifyRpcClientAuthorization(&mMockEnv, mFakeJniClientObject,
                                       /* jClientSubjectAlternativeName */ nullptr,
                                       /* jClientFqinHeader */ nullptr,
                                       /* jServiceUnitName */ nullptr);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Native client not created. Was initComms not called?");
}

TEST_F(SdvGatewayJniNotInitializedTest, NativeFindRpcServerThrowsException) {
    ASDVGateway_FindRpcServerByNameParams_t unusedParams;

    nativeFindRpcServer(&mMockEnv, mFakeJniClientObject, toJObject(&unusedParams));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Native client not created. Was initComms not called?");
}

TEST_F(SdvGatewayJniNotInitializedTest, NativeRegisterRpcServerThrowsException) {
    ASDVGateway_RegisterRpcServerParams_t unusedParams;

    nativeRegisterRpcServer(&mMockEnv, mFakeJniClientObject, toJObject(&unusedParams));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Native client not created. Was initComms not called?");
}

TEST_F(SdvGatewayJniNotInitializedTest, NativeCreatePublicationThrowsException) {
    ASDVGateway_CreatePublicationParamsV2_t unusedParams;

    nativeCreatePublication(&mMockEnv, mFakeJniClientObject, toJObject(&unusedParams));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Native client not created. Was initComms not called?");
}

TEST_F(SdvGatewayJniNotInitializedTest, NativeSubscribeToPublicationThrowsException) {
    ASDVGateway_SubscribeToPublicationByNameParams_t unusedParams;

    nativeSubscribeToPublication(&mMockEnv, mFakeJniClientObject, toJObject(&unusedParams),
                                 /*minIntervalMs*/ 0, /* fetchLastMessage*/ false);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Native client not created. Was initComms not called?");
}

TEST_F(SdvGatewayJniNotInitializedTest, NativePublishMessageThrowsException) {
    jbyteArray unusedByteArray = reinterpret_cast<jbyteArray>(1);

    nativePublishMessage(&mMockEnv, mFakeJniClientObject,
                         /* destPublicationId */ 24,
                         /* message */ unusedByteArray,
                         /* messageSize */ 42);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Data Tunnel comm channel not created");
}

TEST_F(SdvGatewayJniNotInitializedTest, NativeReadMessageThrowsException) {
    nativeReadMessage(&mMockEnv, mFakeJniClientClass,
                      /* srcPublicationId */ 24,
                      /* messageSize */ 42);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Data Tunnel comm channel not created");
}

TEST_F(SdvGatewayJniNotInitializedTest, NativeReadMessageListThrowsException) {
    nativeReadMessageList(&mMockEnv, mFakeJniClientClass,
                          /* srcPublicationId */ 24,
                          /* messageSize */ 42,
                          /* desiredMessageCount */ 420);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Native client not created. Was initComms not called?");
}

TEST_F(SdvGatewayJniNotInitializedTest, NativeReadLatestAvailableMessageListThrowsException) {
    nativeReadLatestAvailableMessageList(&mMockEnv, mFakeJniClientClass,
                                         /* srcPublicationId */ 24,
                                         /* messageSize */ 42,
                                         /* desiredMessageCount */ 420);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Native client not created. Was initComms not called?");
}

TEST_F(SdvGatewayJniNotInitializedTest, NativeCloseSubscriptionThrowsException) {
    nativeCloseSubscription(&mMockEnv, mFakeJniClientClass,
                            /* publicationHandle */ 42);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Native client not created. Was initComms not called?");
}

TEST_F(SdvGatewayJniNotInitializedTest, NativeDestroyPublicationThrowsException) {
    nativeDestroyPublication(&mMockEnv, mFakeJniClientClass,
                             /* publicationHandle */ 42);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Native client not created. Was initComms not called?");
}

TEST_F(SdvGatewayJniNotInitializedTest,
       NativeRegisterListenerForServiceUnitChangeByNameThrowsException) {
    ASDVGateway_UnitNameDiscoveryArgs_t unitNameDiscoveryArgs;

    nativeRegisterListenerForServiceUnitChangeByName(&mMockEnv, mFakeJniClientClass,
                                                     /* jListenerId */ 42,
                                                     toJObject(&unitNameDiscoveryArgs));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Native client not created. Was initComms not called?");
}

TEST_F(SdvGatewayJniNotInitializedTest,
       NativeRegisterListenerForServiceUnitChangeByTypeThrowsException) {
    ASDVGateway_UnitType_t unitType;

    nativeRegisterListenerForServiceUnitChangeByType(&mMockEnv, mFakeJniClientClass,
                                                     /* jListenerId */ 42, toJObject(&unitType));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Native client not created. Was initComms not called?");
}

TEST_F(SdvGatewayJniNotInitializedTest, NativeListServiceUnitsByNameThrowsException) {
    ASDVGateway_UnitNameDiscoveryArgs_t unitNameDiscoveryArgs;

    nativeListServiceUnitsByName(&mMockEnv, mFakeJniClientClass, toJObject(&unitNameDiscoveryArgs));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Native client not created. Was initComms not called?");
}

TEST_F(SdvGatewayJniNotInitializedTest, NativeListServiceUnitsByTypeThrowsException) {
    ASDVGateway_UnitType_t unitType;

    nativeListServiceUnitsByType(&mMockEnv, mFakeJniClientClass, toJObject(&unitType));

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Native client not created. Was initComms not called?");
}

TEST_F(SdvGatewayJniNotInitializedTest,
       NativeUnregisterListenerForServiceUnitChangeByNameThrowsException) {
    nativeUnregisterListenerForServiceUnitChangeByName(&mMockEnv, mFakeJniClientClass,
                                                       /* listenerHandle */ 42);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Native client not created. Was initComms not called?");
}

TEST_F(SdvGatewayJniNotInitializedTest,
       NativeUnregisterListenerForServiceUnitChangeByTypeThrowsException) {
    nativeUnregisterListenerForServiceUnitChangeByType(&mMockEnv, mFakeJniClientClass,
                                                       /* listenerHandle */ 42);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Native client not created. Was initComms not called?");
}

TEST_F(SdvGatewayJniNotInitializedTest,
       NativeIsProcessBoundToSdvRpcNetworkInterfaceThrowsException) {
    nativeIsProcessBoundToSdvRpcNetworkInterface(&mMockEnv, mFakeJniClientClass);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Native client not created. Was initComms not called?");
}

TEST_F(SdvGatewayJniNotInitializedTest,
       NativeUnbindProcessFromSdvRpcNetworkInterfaceThrowsException) {
    nativeUnbindProcessFromSdvRpcNetworkInterface(&mMockEnv, mFakeJniClientClass);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Native client not created. Was initComms not called?");
}

TEST_F(SdvGatewayJniNotInitializedTest, NativeBindProcessToSdvRpcNetworkInterfaceThrowsException) {
    nativeBindProcessToSdvRpcNetworkInterface(&mMockEnv, mFakeJniClientClass);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Native client not created. Was initComms not called?");
}

TEST_F(SdvGatewayJniNotInitializedTest, NativeUnregisterRpcServerThrowsException) {
    jstring unusedString = reinterpret_cast<jstring>(1);
    nativeUnregisterRpcServer(&mMockEnv, mFakeJniClientClass, /* jServiceUnitName */ unusedString);

    ASSERT_EQ(lastExceptionCode, SdvGatewayStatusCode::FAILED_PRECONDITION);
    ASSERT_EQ(lastException, "Native client not created. Was initComms not called?");
}

class SdvGatewayJniLibraryInitTest : public SdvGatewayJniInitTest {
protected:
    void SetUp() override { SdvGatewayJniInitTest::SetUp(); }
    void TearDown() override { SdvGatewayJniInitTest::TearDown(); }
};

TEST_F(SdvGatewayJniLibraryInitTest, ShouldSucceedWithJvmReturnsNoError) {
    EXPECT_CALL(*mockJniConversion, JniClasses_gInstance_init(_)).WillOnce(Return(true));
    EXPECT_CALL(mMockEnv, FindClass(_)).WillOnce(Return(reinterpret_cast<jclass>(42)));
    EXPECT_CALL(mMockEnv, RegisterNatives(_, _, _));
    EXPECT_CALL(mMockVM, GetEnv(_, _)).WillOnce([this](void** penv, jint) {
        *penv = (void*)static_cast<JNIEnv*>(&mMockEnv);
        return JNI_OK;
    });

    ASSERT_EQ(JNI_OnLoad(&mMockVM, nullptr), JNI_VERSION_1_6);
}

TEST_F(SdvGatewayJniLibraryInitTest, ShouldReturnErrorWhenClassNotFound) {
    EXPECT_CALL(*mockJniConversion, JniClasses_gInstance_init(_)).WillOnce(Return(true));
    EXPECT_CALL(mMockEnv, FindClass(_)).WillOnce(Return(nullptr));
    EXPECT_CALL(mMockVM, GetEnv(_, _)).WillOnce([this](void** penv, jint) {
        *penv = (void*)static_cast<JNIEnv*>(&mMockEnv);
        return JNI_OK;
    });

    ASSERT_EQ(JNI_OnLoad(&mMockVM, nullptr), JNI_ERR);
}

TEST_F(SdvGatewayJniLibraryInitTest, ShouldReturnErrorWhenFailedToInitObjectsReferences) {
    EXPECT_CALL(*mockJniConversion, JniClasses_gInstance_init(_)).WillOnce(Return(false));
    EXPECT_CALL(mMockVM, GetEnv(_, _)).WillOnce([this](void** penv, jint) {
        *penv = (void*)static_cast<JNIEnv*>(&mMockEnv);
        return JNI_OK;
    });

    ASSERT_EQ(JNI_OnLoad(&mMockVM, nullptr), JNI_ERR);
}

TEST_F(SdvGatewayJniLibraryInitTest, ShouldReturnErrorWhenFailedToGetEnv) {
    EXPECT_CALL(mMockVM, GetEnv(_, _)).WillOnce(Return(JNI_ERR));

    ASSERT_EQ(JNI_OnLoad(&mMockVM, nullptr), JNI_ERR);
}

}  // namespace test
}  // namespace android::sdv::gateway::client
