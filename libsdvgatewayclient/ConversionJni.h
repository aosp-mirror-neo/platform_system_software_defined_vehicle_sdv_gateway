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

#pragma once

#include "libsdvgatewayclient.h"

#include <jni.h>

#include <memory>
#include <string>
#include <vector>

namespace android::sdv::gateway::client {

// Holds global references to Java Classes. The global references allow the classes to be used from
// any thread.
struct JniClasses {
    jclass serviceBundleIdentifierClass;
    jclass serviceUnitIdentifierClass;
    jclass unitTypeClass;
    jclass publisherUnitMetadataClass;
    jclass rpcCredentialsClass;
    jclass rpcServerUnitMetadataClass;
    jclass serviceUnitDefinitionClass;
    jclass sdvGatewayRuntimeExceptionClass;

    // Initializing gInstance in JNI_OnLoad removes the need for checks throughout the rest of the
    // JNI library code.
    bool init(JNIEnv* env);
    static JniClasses gInstance;
};

struct JniServiceBundleIdentifier {
    std::string sdvVmName;
    std::string packageName;
    std::string serviceBundleName;
    std::string instanceName;

    inline auto operator<=>(const JniServiceBundleIdentifier& rhs) const = default;
};

struct JniServiceUnitIdentifier {
    JniServiceBundleIdentifier serviceBundleIdentifier;
    std::string serviceUnitName;

    inline auto operator<=>(const JniServiceUnitIdentifier& rhs) const = default;
};

struct JniUnitType {
    std::string packageName;
    std::string serviceBundleName;
    std::string unitTypeName;

    inline auto operator<=>(const JniUnitType& rhs) const = default;
};

struct JniRpcCredentials {
    std::string privateKeyPem;
    std::string rootCertsPem;
    std::string certChainPem;
    std::string subjectAlternativeName;
    std::string vmName;

    inline auto operator<=>(const JniRpcCredentials& rhs) const = default;
};

struct JniRpcServerUnitMetadata {
    int32_t metadataVersion;
    std::vector<uint8_t> metadataValueHolder;
    std::string host;
    int32_t listeningPort;
    int32_t clientSocketFd;
    JniRpcCredentials rpcCredentials;

    inline auto operator<=>(const JniRpcServerUnitMetadata& rhs) const = default;
};

struct JniPublisherUnitMetadata {
    int32_t metadataVersion;
    std::vector<uint8_t> metadataValueHolder;
    int32_t messageSizeBytes;
    int32_t messageCount;
    std::string topicName;
    int64_t publicationHandle;

    inline auto operator<=>(const JniPublisherUnitMetadata& rhs) const = default;
};

struct JniServiceUnitDefinition {
    JniServiceUnitIdentifier identifier;
    JniUnitType unitType;
    JniRpcServerUnitMetadata rpcServerUnitMetadata;
    JniPublisherUnitMetadata publisherUnitMetadata;
};

std::unique_ptr<JniServiceBundleIdentifier> jniServiceBundleIdentifierFromJobject(
        JNIEnv* env, jobject jBundleIdentifier);

std::unique_ptr<JniServiceUnitIdentifier> jniServiceUnitIdentifierFromJobject(JNIEnv* env,
                                                                              jobject identifier);

std::unique_ptr<JniUnitType> jniUnitTypeFromJobject(JNIEnv* env, jobject jUnitType);

std::unique_ptr<JniServiceUnitDefinition> jniServiceUnitDefinitionFromJobject(
        JNIEnv* env, jobject serviceUnitDefinition);

std::unique_ptr<JniPublisherUnitMetadata> jniPublisherUnitMetadataFromJobject(
        JNIEnv* env, jobject publisherUnitMetadata);

std::unique_ptr<JniRpcCredentials> jniRpcCredentialsFromJobject(JNIEnv* env,
                                                                jobject rpcCredentials);

jobject jniRpcCredentialsToJobject(JNIEnv* env, const JniRpcCredentials& rpcCredentialsStruct);

std::unique_ptr<JniRpcServerUnitMetadata> jniRpcServerUnitMetadataFromJobject(
        JNIEnv* env, jobject rpcServerUnitMetadata);

jobject jniRpcServerUnitMetadataToJobject(
        JNIEnv* env, const JniRpcServerUnitMetadata& rpcServerUnitMetadataStruct);

jobject jniPublisherUnitMetadataToJobject(
        JNIEnv* env, const JniPublisherUnitMetadata& publisherUnitMetadataStruct);

jobject jniServiceUnitIdentifierToJobject(JNIEnv* env, const JniServiceUnitIdentifier& identifier);

jobject jniServiceUnitDefinitionToJobject(
        JNIEnv* env, const JniServiceUnitDefinition& serviceUnitDefinitionStruct);

jobject jniServiceBundleIdentifierToJobject(JNIEnv* env,
                                            const JniServiceBundleIdentifier& identifier);

jobject jniUnitTypeToJobject(JNIEnv* env, const JniUnitType& unitType);

ASDVGateway_StatusCode_t fillInitCommsParamsFromServiceBundleIdentifierJobject(
        JNIEnv* env, jobject jidentifier, ASDVGateway_InitCommsParams_t* outValue,
        ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t fillFindRpcServerByNameParamsFromServiceUnitIdentifierJobject(
        JNIEnv* env, jobject jidentifier, ASDVGateway_FindRpcServerByNameParams_t* outValue,
        ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t fillSubscribeToPublicationByNameParamsFromServiceUnitIdentifierJobject(
        JNIEnv* env, jobject jidentifier,
        ASDVGateway_SubscribeToPublicationByNameParams_t* outValue,
        ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t fillRegisterRpcServerParamsFromServiceUnitDefinitionJobject(
        JNIEnv* env, jobject jdefinition, ASDVGateway_RegisterRpcServerParams_t* outValue,
        std::vector<uint8_t>* outValueHolder, ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t fillUnregisterRpcServerParamsFromServiceUnitNameJstring(
        JNIEnv* env, jstring serviceUnitName, ASDVGateway_UnregisterRpcServerParams_t* outValue,
        ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t fillCreatePublicationParamsV2FromServiceUnitDefinitionJobject(
        JNIEnv* env, jobject jdefinition, ASDVGateway_CreatePublicationParamsV2_t* outValue,
        std::vector<uint8_t>* outValueHolder, ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t fillUnitTypeFromUnitTypeJobject(JNIEnv* env, jobject jUnitType,
                                                         ASDVGateway_UnitType_t* outValue,
                                                         ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t fillUnitNameDiscoveryArgsFromServiceUnitIdentifierJobject(
        JNIEnv* env, jobject jidentifier, ASDVGateway_UnitNameDiscoveryArgs_t* outValue,
        ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t fillJniServiceUnitDefinition(
        const ASDVGateway_Client* client,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        JniServiceUnitDefinition* outValue, ASDVGateway_Status_t* outStatus);

namespace helper {
bool setObjectFieldAndReleaseLocal(JNIEnv* env, jobject fieldValueObject, jclass jClass,
                                   const char* fieldName, const char* fieldType, jobject jObject);
}

}  // namespace android::sdv::gateway::client
