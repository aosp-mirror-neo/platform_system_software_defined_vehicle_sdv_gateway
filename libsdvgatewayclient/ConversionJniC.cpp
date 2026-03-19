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

// Note: To support unit tests, the ConversionJni has two parts.
// This file is the second part, for more complex objects and for conversion between jobject
// and C API structs.
// ConversionJni.cpp is the first part for simplier classes / structs.

#define LOG_TAG "libsdvgatewayclient_jni"

#include "Conversion.h"
#include "ConversionJni.h"
#include "ConversionMacros.h"

#include <android-base/logging.h>
#include <log/log.h>

using android::sdv::gateway::client::helper::setObjectFieldAndReleaseLocal;

namespace android::sdv::gateway::client {

jobject jniServiceUnitDefinitionToJobject(JNIEnv* env,
                                          const JniServiceUnitDefinition& serviceUnitDefinition) {
    jclass javaClass = JniClasses::gInstance.serviceUnitDefinitionClass;
    jmethodID constructorId = env->GetMethodID(javaClass, "<init>", "()V");
    CHECK(constructorId != nullptr);
    jobject javaObj = env->NewObject(javaClass, constructorId);

    if (serviceUnitDefinition.identifier != JniServiceUnitIdentifier{}) {
        setObjectFieldAndReleaseLocal(env,
                                      jniServiceUnitIdentifierToJobject(env,
                                                                        serviceUnitDefinition
                                                                                .identifier),
                                      javaClass, "identifier",
                                      "Lgoogle/sdv/gateway/client/JniServiceUnitIdentifier;",
                                      javaObj);
    }
    if (serviceUnitDefinition.unitType != JniUnitType{}) {
        setObjectFieldAndReleaseLocal(env,
                                      jniUnitTypeToJobject(env, serviceUnitDefinition.unitType),
                                      javaClass, "unitType",
                                      "Lgoogle/sdv/gateway/client/JniUnitType;", javaObj);
    }
    if (serviceUnitDefinition.rpcServerUnitMetadata != JniRpcServerUnitMetadata{}) {
        setObjectFieldAndReleaseLocal(
                env,
                jniRpcServerUnitMetadataToJobject(env, serviceUnitDefinition.rpcServerUnitMetadata),
                javaClass, "rpcServerUnitMetadata",
                "Lgoogle/sdv/gateway/client/JniRpcServerUnitMetadata;", javaObj);
    }
    if (serviceUnitDefinition.publisherUnitMetadata != JniPublisherUnitMetadata{}) {
        setObjectFieldAndReleaseLocal(
                env,
                jniPublisherUnitMetadataToJobject(env, serviceUnitDefinition.publisherUnitMetadata),
                javaClass, "publisherUnitMetadata",
                "Lgoogle/sdv/gateway/client/JniPublisherUnitMetadata;", javaObj);
    }
    return javaObj;
}

ASDVGateway_StatusCode_t fillInitCommsParamsFromServiceBundleIdentifierJobject(
        JNIEnv* env, jobject jBundleIdentifier, ASDVGateway_InitCommsParams_t* outValue,
        ASDVGateway_Status_t* outStatus) {
    auto bundleIdentifier = jniServiceBundleIdentifierFromJobject(env, jBundleIdentifier);
    if (bundleIdentifier == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Failed to convert from Java JniServiceUnitIdentifier",
                                      outStatus);
    }
    MY_STR_TO_CSTR(bundleIdentifier->packageName, outValue->packageName, outStatus);
    MY_STR_TO_CSTR(bundleIdentifier->serviceBundleName, outValue->serviceBundleName, outStatus);
    MY_STR_TO_CSTR(bundleIdentifier->instanceName, outValue->serviceInstanceName, outStatus);
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t fillFindRpcServerByNameParamsFromServiceUnitIdentifierJobject(
        JNIEnv* env, jobject jidentifier, ASDVGateway_FindRpcServerByNameParams_t* outValue,
        ASDVGateway_Status_t* outStatus) {
    auto identifier = jniServiceUnitIdentifierFromJobject(env, jidentifier);
    if (identifier == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Failed to convert from Java JniServiceUnitIdentifier",
                                      outStatus);
    }
    const auto& bundleIdentifier = identifier->serviceBundleIdentifier;
    MY_STR_TO_CSTR(bundleIdentifier.sdvVmName, outValue->sdvVmName, outStatus);
    MY_STR_TO_CSTR(bundleIdentifier.packageName, outValue->packageName, outStatus);
    MY_STR_TO_CSTR(bundleIdentifier.serviceBundleName, outValue->serviceBundleName, outStatus);
    MY_STR_TO_CSTR(identifier->serviceUnitName, outValue->serviceUnitName, outStatus);
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t fillSubscribeToPublicationByNameParamsFromServiceUnitIdentifierJobject(
        JNIEnv* env, jobject jidentifier,
        ASDVGateway_SubscribeToPublicationByNameParams_t* outValue,
        ASDVGateway_Status_t* outStatus) {
    auto identifier = jniServiceUnitIdentifierFromJobject(env, jidentifier);
    if (identifier == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Failed to convert from Java JniServiceUnitIdentifier",
                                      outStatus);
    }
    const auto& bundleIdentifier = identifier->serviceBundleIdentifier;
    MY_STR_TO_CSTR(bundleIdentifier.sdvVmName, outValue->sdvVmName, outStatus);
    MY_STR_TO_CSTR(bundleIdentifier.packageName, outValue->packageName, outStatus);
    MY_STR_TO_CSTR(bundleIdentifier.serviceBundleName, outValue->serviceBundleName, outStatus);
    MY_STR_TO_CSTR(identifier->serviceUnitName, outValue->serviceUnitName, outStatus);
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t fillRegisterRpcServerParamsFromServiceUnitDefinitionJobject(
        JNIEnv* env, jobject jdefinition, ASDVGateway_RegisterRpcServerParams_t* outValue,
        std::vector<uint8_t>* outValueHolder, ASDVGateway_Status_t* outStatus) {
    auto definition = jniServiceUnitDefinitionFromJobject(env, jdefinition);
    if (definition == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Failed to convert from Java JniServiceUnitDefinition",
                                      outStatus);
    }

    MY_STR_TO_CSTR(definition->identifier.serviceUnitName, outValue->serviceUnitName, outStatus);
    const auto& srcUnitType = definition->unitType;
    MY_STR_TO_CSTR(srcUnitType.packageName, outValue->unitType.sdvPackageName, outStatus);
    MY_STR_TO_CSTR(srcUnitType.serviceBundleName, outValue->unitType.serviceBundleName, outStatus);
    MY_STR_TO_CSTR(srcUnitType.unitTypeName, outValue->unitType.unitTypeName, outStatus);
    const auto& srcMetadata = definition->rpcServerUnitMetadata;
    outValue->listeningPort = srcMetadata.listeningPort;
    outValue->serverUnitMetadata.version = srcMetadata.metadataVersion;
    *outValueHolder = srcMetadata.metadataValueHolder;
    outValue->applicationMetadata.valueHolder = outValueHolder->data();
    outValue->applicationMetadata.valueHolderSizeBytes = outValueHolder->size();
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t fillUnregisterRpcServerParamsFromServiceUnitNameJstring(
        JNIEnv* env, jstring serviceUnitName, ASDVGateway_UnregisterRpcServerParams_t* outValue,
        ASDVGateway_Status_t* outStatus) {
    MY_STR_TO_CSTR(env->GetStringUTFChars(serviceUnitName, nullptr), outValue->serviceUnitName,
                   outStatus);
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t fillCreatePublicationParamsV2FromServiceUnitDefinitionJobject(
        JNIEnv* env, jobject jdefinition, ASDVGateway_CreatePublicationParamsV2_t* outValue,
        std::vector<uint8_t>* outValueHolder, ASDVGateway_Status_t* outStatus) {
    auto definition = jniServiceUnitDefinitionFromJobject(env, jdefinition);
    if (definition == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Failed to convert from Java JniServiceUnitDefinition",
                                      outStatus);
    }

    MY_STR_TO_CSTR(definition->identifier.serviceUnitName, outValue->serviceUnitName, outStatus);
    const auto& srcUnitType = definition->unitType;
    MY_STR_TO_CSTR(srcUnitType.packageName, outValue->unitType.sdvPackageName, outStatus);
    MY_STR_TO_CSTR(srcUnitType.serviceBundleName, outValue->unitType.serviceBundleName, outStatus);
    MY_STR_TO_CSTR(srcUnitType.unitTypeName, outValue->unitType.unitTypeName, outStatus);
    const auto& srcMetadata = definition->publisherUnitMetadata;
    outValue->publisherUnitMetadata.version = srcMetadata.metadataVersion;
    outValue->publisherUnitMetadata.messageSizeBytes = srcMetadata.messageSizeBytes;
    outValue->publisherUnitMetadata.messageCount = srcMetadata.messageCount;
    MY_STR_TO_CSTR(srcMetadata.topicName, outValue->publisherUnitMetadata.topicName, outStatus);
    *outValueHolder = srcMetadata.metadataValueHolder;
    outValue->applicationMetadata.valueHolder = outValueHolder->data();
    outValue->applicationMetadata.valueHolderSizeBytes = outValueHolder->size();
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t fillUnitTypeFromUnitTypeJobject(JNIEnv* env, jobject jUnitType,
                                                         ASDVGateway_UnitType_t* outValue,
                                                         ASDVGateway_Status_t* outStatus) {
    auto unitType = jniUnitTypeFromJobject(env, jUnitType);
    if (unitType == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Failed to convert from Java JniUnitType", outStatus);
    }
    MY_STR_TO_CSTR(unitType->packageName, outValue->sdvPackageName, outStatus);
    MY_STR_TO_CSTR(unitType->serviceBundleName, outValue->serviceBundleName, outStatus);
    MY_STR_TO_CSTR(unitType->unitTypeName, outValue->unitTypeName, outStatus);
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t fillUnitNameDiscoveryArgsFromServiceUnitIdentifierJobject(
        JNIEnv* env, jobject jidentifier, ASDVGateway_UnitNameDiscoveryArgs_t* outValue,
        ASDVGateway_Status_t* outStatus) {
    auto identifier = jniServiceUnitIdentifierFromJobject(env, jidentifier);
    if (identifier == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Failed to convert from Java JniServiceUnitIdentifier",
                                      outStatus);
    }
    const auto& bundleIdentifier = identifier->serviceBundleIdentifier;
    MY_STR_TO_CSTR(bundleIdentifier.sdvVmName, outValue->sdvVmName, outStatus);
    MY_STR_TO_CSTR(bundleIdentifier.packageName, outValue->packageName, outStatus);
    MY_STR_TO_CSTR(bundleIdentifier.serviceBundleName, outValue->serviceBundleName, outStatus);
    MY_STR_TO_CSTR(identifier->serviceUnitName, outValue->serviceUnitName, outStatus);
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t fillJniServiceUnitDefinition(
        const ASDVGateway_Client* client,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        JniServiceUnitDefinition* outValue, ASDVGateway_Status_t* outStatus) {
    JniServiceUnitDefinition result{};

    ASDVGateway_ServiceUnitIdentifier_t identifier{};
    ASDVGateway_StatusCode_t status =
            ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(client,
                                                                       serviceUnitDefinition,
                                                                       &identifier, outStatus);
    if (status != ASDVGateway_StatusCode_OK) {
        return status;
    }
    MY_CSTR_TO_STR(identifier.serviceFqin.sdvVmName,
                   result.identifier.serviceBundleIdentifier.sdvVmName, outStatus);
    MY_CSTR_TO_STR(identifier.serviceFqin.packageName,
                   result.identifier.serviceBundleIdentifier.packageName, outStatus);
    MY_CSTR_TO_STR(identifier.serviceFqin.serviceBundleName,
                   result.identifier.serviceBundleIdentifier.serviceBundleName, outStatus);
    MY_CSTR_TO_STR(identifier.serviceFqin.serviceInstanceName,
                   result.identifier.serviceBundleIdentifier.instanceName, outStatus);
    MY_CSTR_TO_STR(identifier.serviceUnitName, result.identifier.serviceUnitName, outStatus);

    ASDVGateway_UnitType_t unitType{};
    status = ASDVGateway_ServiceUnitDefinition_getUnitType(client, serviceUnitDefinition, &unitType,
                                                           outStatus);
    if (status != ASDVGateway_StatusCode_OK) {
        return status;
    }
    MY_CSTR_TO_STR(unitType.sdvPackageName, result.unitType.packageName, outStatus);
    MY_CSTR_TO_STR(unitType.serviceBundleName, result.unitType.serviceBundleName, outStatus);
    MY_CSTR_TO_STR(unitType.unitTypeName, result.unitType.unitTypeName, outStatus);

    uint32_t valueHolderSize = 0;
    status =
            ASDVGateway_ServiceUnitDefinition_getValueHolderSizeBytes(client, serviceUnitDefinition,
                                                                      &valueHolderSize, outStatus);
    if (status != ASDVGateway_StatusCode_OK) {
        return status;
    }
    std::vector<uint8_t> valueHolder(valueHolderSize);
    if (valueHolderSize > 0) {
        status = ASDVGateway_ServiceUnitDefinition_getValueHolderBuffer(client,
                                                                        serviceUnitDefinition,
                                                                        valueHolder.size(),
                                                                        valueHolder.data(),
                                                                        outStatus);
        if (status != ASDVGateway_StatusCode_OK) {
            return status;
        }
    }

    if (ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata(client, serviceUnitDefinition)) {
        ASDVGateway_ServerUnitMetadata_t metadata;
        status = ASDVGateway_ServiceUnitDefinition_getServerUnitMetadata(client,
                                                                         serviceUnitDefinition,
                                                                         &metadata, outStatus);
        if (status != ASDVGateway_StatusCode_OK) {
            return status;
        }
        result.rpcServerUnitMetadata.metadataVersion = metadata.version;
        result.rpcServerUnitMetadata.metadataValueHolder = std::move(valueHolder);
    } else if (ASDVGateway_ServiceUnitDefinition_hasPublisherUnitMetadata(client,
                                                                          serviceUnitDefinition)) {
        ASDVGateway_PublisherUnitMetadataV2_t metadata;
        status = ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadataV2(client,
                                                                              serviceUnitDefinition,
                                                                              &metadata, outStatus);
        if (status != ASDVGateway_StatusCode_OK) {
            return status;
        }
        result.publisherUnitMetadata.metadataVersion = metadata.version;
        result.publisherUnitMetadata.metadataValueHolder = std::move(valueHolder);
        result.publisherUnitMetadata.messageSizeBytes = metadata.messageSizeBytes;
        result.publisherUnitMetadata.messageCount = metadata.messageCount;
        MY_CSTR_TO_STR(metadata.topicName, result.publisherUnitMetadata.topicName, outStatus);
    }

    *outValue = result;
    return ASDVGateway_StatusCode_OK;
}

}  // namespace android::sdv::gateway::client
