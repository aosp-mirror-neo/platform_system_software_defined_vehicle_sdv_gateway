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
// This file is the first part, for the flat structs.
// ConversionJniC is the second part, for more complex objects and for conversion between jobject
// and C API structs.

#define LOG_TAG "libsdvgatewayclient_jni"

#include "ConversionJni.h"

#include "Conversion.h"
#include "ConversionMacros.h"

#include <android-base/logging.h>
#include <log/log.h>

using android::sdv::gateway::client::helper::setObjectFieldAndReleaseLocal;

namespace android::sdv::gateway::client {
namespace {
std::string getStringField(JNIEnv* env, jclass jClass, const char* fieldName, jobject jObject) {
    jfieldID fieldId = env->GetFieldID(jClass, fieldName, "Ljava/lang/String;");
    jobject fieldValueObj = env->GetObjectField(jObject, fieldId);
    std::string result;
    if (fieldValueObj != nullptr) {
        jstring fieldJStr = (jstring)fieldValueObj;
        const char* str = env->GetStringUTFChars(fieldJStr, nullptr);
        result = str;
        env->ReleaseStringUTFChars(fieldJStr, str);
    }
    return result;
}

bool setStringFieldIfNotEmpty(JNIEnv* env, const std::string& value, jclass jClass,
                              const char* fieldName, jobject jObject) {
    if (!value.empty()) {
        jfieldID fieldId = env->GetFieldID(jClass, fieldName, "Ljava/lang/String;");
        if (fieldId == nullptr) {
            ALOGE("Cannot find field %s", fieldName);
            return false;
        }

        jstring valueJStr = env->NewStringUTF(value.c_str());
        if (valueJStr == nullptr) {
            ALOGE("Cannot crate string with value %s for field %s", value.c_str(), fieldName);
            return false;
        }
        env->SetObjectField(jObject, fieldId, valueJStr);
        env->DeleteLocalRef(valueJStr);
    }
    return true;
}

bool setByteArrayFieldIfNotEmpty(JNIEnv* env, const std::vector<uint8_t>& value, jclass jClass,
                                 const char* fieldName, jobject jObject) {
    if (!value.empty()) {
        jfieldID fieldId = env->GetFieldID(jClass, fieldName, "[B");
        if (fieldId == nullptr) {
            return false;
        }

        jbyteArray valueJByteArray = env->NewByteArray(value.size());
        if (valueJByteArray == nullptr) {
            return false;
        }
        env->SetByteArrayRegion(valueJByteArray, 0, value.size(),
                                reinterpret_cast<const jbyte*>(value.data()));
        env->SetObjectField(jObject, fieldId, valueJByteArray);
        env->DeleteLocalRef(valueJByteArray);
    }
    return true;
}

bool setIntField(JNIEnv* env, int32_t value, jclass jClass, const char* fieldName,
                 jobject jObject) {
    if (value != 0) {
        jfieldID fieldId = env->GetFieldID(jClass, fieldName, "I");
        if (fieldId == nullptr) {
            return false;
        }
        env->SetIntField(jObject, fieldId, value);
    }
    return true;
}

bool setLongField(JNIEnv* env, int64_t value, jclass jClass, const char* fieldName,
                  jobject jObject) {
    if (value != 0) {
        jfieldID fieldId = env->GetFieldID(jClass, fieldName, "J");
        if (fieldId == nullptr) {
            return false;
        }
        env->SetLongField(jObject, fieldId, value);
    }
    return true;
}

jclass findClassAndCreateGlobalRef(JNIEnv* env, const char* className) {
    if (env == nullptr || className == nullptr) {
        ALOGE("Invalid arguments for findClassAndCreateGlobalRef");
        return nullptr;
    }
    jclass localClass = env->FindClass(className);
    if (localClass == nullptr) {
        ALOGE("Cannot find class %s", className);
        return nullptr;
    }
    jclass globalClass = (jclass)env->NewGlobalRef(localClass);
    if (globalClass == nullptr) {
        env->DeleteLocalRef(localClass);
        ALOGE("Cannot create global reference for class %s", className);
        return nullptr;
    }
    env->DeleteLocalRef(localClass);
    return globalClass;
}

}  // namespace

namespace helper {
bool setObjectFieldAndReleaseLocal(JNIEnv* env, jobject fieldValueObject, jclass jClass,
                                   const char* fieldName, const char* fieldType, jobject jObject) {
    if (fieldValueObject != nullptr) {
        jfieldID fieldId = env->GetFieldID(jClass, fieldName, fieldType);
        if (fieldId == nullptr) {
            return false;
        }

        env->SetObjectField(jObject, fieldId, fieldValueObject);
        env->DeleteLocalRef(fieldValueObject);
    }
    return true;
}
}  // namespace helper

// This global variable is initialized when the library is loaded (JNI_OnLoad). Because an
// initialization failure causes JNI_OnLoad to fail there is no need to check the state of
// JniClasses::gInstance in functions called afterwards.
JniClasses JniClasses::gInstance;

bool JniClasses::init(JNIEnv* env) {
    std::pair<jclass*, const char*> requiredClasses[] = {
            {&serviceBundleIdentifierClass, "google/sdv/gateway/client/JniServiceBundleIdentifier"},
            {&serviceUnitIdentifierClass, "google/sdv/gateway/client/JniServiceUnitIdentifier"},
            {&unitTypeClass, "google/sdv/gateway/client/JniUnitType"},
            {&publisherUnitMetadataClass, "google/sdv/gateway/client/JniPublisherUnitMetadata"},
            {&rpcCredentialsClass, "google/sdv/gateway/client/JniRpcCredentials"},
            {&rpcServerUnitMetadataClass, "google/sdv/gateway/client/JniRpcServerUnitMetadata"},
            {&serviceUnitDefinitionClass, "google/sdv/gateway/client/JniServiceUnitDefinition"},
            {&sdvGatewayRuntimeExceptionClass,
             "google/sdv/gateway/client/SdvGatewayRuntimeException"},
    };

    for (const auto& classes : requiredClasses) {
        auto jclazz = findClassAndCreateGlobalRef(env, classes.second);
        if (jclazz == nullptr) {
            return false;
        }
        *(classes.first) = jclazz;
    }

    return true;
}

std::unique_ptr<JniServiceBundleIdentifier> jniServiceBundleIdentifierFromJobject(
        JNIEnv* env, jobject jBundleIdentifier) {
    if (jBundleIdentifier == nullptr) {
        return nullptr;
    }

    jclass javaClass = env->GetObjectClass(jBundleIdentifier);
    auto result = std::make_unique<JniServiceBundleIdentifier>();
    result->sdvVmName = getStringField(env, javaClass, "sdvVmName", jBundleIdentifier);
    result->packageName = getStringField(env, javaClass, "packageName", jBundleIdentifier);
    result->serviceBundleName =
            getStringField(env, javaClass, "serviceBundleName", jBundleIdentifier);
    return result;
}

std::unique_ptr<JniServiceUnitIdentifier> jniServiceUnitIdentifierFromJobject(JNIEnv* env,
                                                                              jobject jIdentifier) {
    if (jIdentifier == nullptr) {
        return nullptr;
    }

    jclass javaClass = env->GetObjectClass(jIdentifier);
    auto result = std::make_unique<JniServiceUnitIdentifier>();

    jfieldID bundleIdentifierField =
            env->GetFieldID(javaClass, "serviceBundleIdentifier",
                            "Lgoogle/sdv/gateway/client/JniServiceBundleIdentifier;");
    jobject jBundleIdentifier = env->GetObjectField(jIdentifier, bundleIdentifierField);

    auto bundleIdentifier = jniServiceBundleIdentifierFromJobject(env, jBundleIdentifier);
    if (bundleIdentifier != nullptr) {
        result->serviceBundleIdentifier = *bundleIdentifier;
    }
    result->serviceUnitName = getStringField(env, javaClass, "serviceUnitName", jIdentifier);
    return result;
}

std::unique_ptr<JniUnitType> jniUnitTypeFromJobject(JNIEnv* env, jobject jUnitType) {
    if (jUnitType == nullptr) {
        return nullptr;
    }

    jclass unitTypeClass = env->GetObjectClass(jUnitType);
    auto result = std::make_unique<JniUnitType>();
    result->packageName = getStringField(env, unitTypeClass, "packageName", jUnitType);
    result->serviceBundleName = getStringField(env, unitTypeClass, "serviceBundleName", jUnitType);
    result->unitTypeName = getStringField(env, unitTypeClass, "unitTypeName", jUnitType);
    return result;
}

std::unique_ptr<JniPublisherUnitMetadata> jniPublisherUnitMetadataFromJobject(
        JNIEnv* env, jobject publisherUnitMetadata) {
    if (publisherUnitMetadata == nullptr) {
        return nullptr;
    }

    jclass publisherUnitMetadataClass = env->GetObjectClass(publisherUnitMetadata);
    jfieldID metadataVersionField =
            env->GetFieldID(publisherUnitMetadataClass, "metadataVersion", "I");
    jfieldID metadataValueHolderField =
            env->GetFieldID(publisherUnitMetadataClass, "metadataValueHolder", "[B");
    jfieldID messageSizeBytesField =
            env->GetFieldID(publisherUnitMetadataClass, "messageSizeBytes", "I");
    jfieldID messageCountField = env->GetFieldID(publisherUnitMetadataClass, "messageCount", "I");

    auto result = std::make_unique<JniPublisherUnitMetadata>();

    if (env->GetIntField(publisherUnitMetadata, metadataVersionField) != 0) {
        result->metadataVersion = env->GetIntField(publisherUnitMetadata, metadataVersionField);
    }

    jobject metadataValueHolderObj =
            env->GetObjectField(publisherUnitMetadata, metadataValueHolderField);
    if (metadataValueHolderObj != nullptr) {
        jbyteArray metadataValueHolder = (jbyteArray)metadataValueHolderObj;
        jsize metadataValueHolderSize = env->GetArrayLength(metadataValueHolder);
        jbyte* metadataValueHolderBytes = env->GetByteArrayElements(metadataValueHolder, nullptr);
        result->metadataValueHolder =
                std::vector<uint8_t>(metadataValueHolderBytes,
                                     metadataValueHolderBytes + metadataValueHolderSize);
        env->ReleaseByteArrayElements(metadataValueHolder, metadataValueHolderBytes, JNI_ABORT);
    }

    if (env->GetIntField(publisherUnitMetadata, messageSizeBytesField) != 0) {
        result->messageSizeBytes = env->GetIntField(publisherUnitMetadata, messageSizeBytesField);
    }

    if (env->GetIntField(publisherUnitMetadata, messageCountField) != 0) {
        result->messageCount = env->GetIntField(publisherUnitMetadata, messageCountField);
    }

    result->topicName =
            getStringField(env, publisherUnitMetadataClass, "topicName", publisherUnitMetadata);

    return result;
}

std::unique_ptr<JniRpcCredentials> jniRpcCredentialsFromJobject(JNIEnv* env,
                                                                jobject rpcCredentials) {
    if (rpcCredentials == nullptr) {
        return nullptr;
    }

    jclass rpcCredentialsClass = env->GetObjectClass(rpcCredentials);
    jfieldID privateKeyPemField =
            env->GetFieldID(rpcCredentialsClass, "privateKeyPem", "Ljava/lang/String;");
    jfieldID rootCertsPemField =
            env->GetFieldID(rpcCredentialsClass, "rootCertsPem", "Ljava/lang/String;");
    jfieldID certChainPemField =
            env->GetFieldID(rpcCredentialsClass, "certChainPem", "Ljava/lang/String;");
    jfieldID subjectAlternativeNameField =
            env->GetFieldID(rpcCredentialsClass, "subjectAlternativeName", "Ljava/lang/String;");

    auto result = std::make_unique<JniRpcCredentials>();

    jobject privateKeyPemObj = env->GetObjectField(rpcCredentials, privateKeyPemField);
    if (privateKeyPemObj != nullptr) {
        jstring privateKeyPem = (jstring)privateKeyPemObj;
        const char* privateKeyPemStr = env->GetStringUTFChars(privateKeyPem, nullptr);
        result->privateKeyPem = privateKeyPemStr;
        env->ReleaseStringUTFChars(privateKeyPem, privateKeyPemStr);
    }

    jobject rootCertsPemObj = env->GetObjectField(rpcCredentials, rootCertsPemField);
    if (rootCertsPemObj != nullptr) {
        jstring rootCertsPem = (jstring)rootCertsPemObj;
        const char* rootCertsPemStr = env->GetStringUTFChars(rootCertsPem, nullptr);
        result->rootCertsPem = rootCertsPemStr;
        env->ReleaseStringUTFChars(rootCertsPem, rootCertsPemStr);
    }

    jobject certChainPemObj = env->GetObjectField(rpcCredentials, certChainPemField);
    if (certChainPemObj != nullptr) {
        jstring certChainPem = (jstring)certChainPemObj;
        const char* certChainPemStr = env->GetStringUTFChars(certChainPem, nullptr);
        result->certChainPem = certChainPemStr;
        env->ReleaseStringUTFChars(certChainPem, certChainPemStr);
    }

    jobject subjectAlternativeNameObj =
            env->GetObjectField(rpcCredentials, subjectAlternativeNameField);
    if (subjectAlternativeNameObj != nullptr) {
        jstring subjectAlternativeName = (jstring)subjectAlternativeNameObj;
        const char* subjectAlternativeNameStr =
                env->GetStringUTFChars(subjectAlternativeName, nullptr);
        result->subjectAlternativeName = subjectAlternativeNameStr;
        env->ReleaseStringUTFChars(subjectAlternativeName, subjectAlternativeNameStr);
    }

    return result;
}

std::unique_ptr<JniRpcServerUnitMetadata> jniRpcServerUnitMetadataFromJobject(
        JNIEnv* env, jobject rpcServerUnitMetadata) {
    if (rpcServerUnitMetadata == nullptr) {
        return nullptr;
    }

    jclass rpcServerUnitMetadataClass = env->GetObjectClass(rpcServerUnitMetadata);
    jfieldID metadataVersionField =
            env->GetFieldID(rpcServerUnitMetadataClass, "metadataVersion", "I");
    jfieldID metadataValueHolderField =
            env->GetFieldID(rpcServerUnitMetadataClass, "metadataValueHolder", "[B");
    jfieldID hostField = env->GetFieldID(rpcServerUnitMetadataClass, "host", "Ljava/lang/String;");
    jfieldID listeningPortField = env->GetFieldID(rpcServerUnitMetadataClass, "listeningPort", "I");
    jfieldID clientSocketFdField =
            env->GetFieldID(rpcServerUnitMetadataClass, "clientSocketFd", "I");

    auto result = std::make_unique<JniRpcServerUnitMetadata>();

    if (env->GetIntField(rpcServerUnitMetadata, metadataVersionField) != 0) {
        result->metadataVersion = env->GetIntField(rpcServerUnitMetadata, metadataVersionField);
    }

    jobject metadataValueHolderObj =
            env->GetObjectField(rpcServerUnitMetadata, metadataValueHolderField);
    if (metadataValueHolderObj != nullptr) {
        jbyteArray metadataValueHolder = (jbyteArray)metadataValueHolderObj;
        jsize metadataValueHolderSize = env->GetArrayLength(metadataValueHolder);
        jbyte* metadataValueHolderBytes = env->GetByteArrayElements(metadataValueHolder, nullptr);
        result->metadataValueHolder =
                std::vector<uint8_t>(metadataValueHolderBytes,
                                     metadataValueHolderBytes + metadataValueHolderSize);
        env->ReleaseByteArrayElements(metadataValueHolder, metadataValueHolderBytes, JNI_ABORT);
    }

    jobject hostObj = env->GetObjectField(rpcServerUnitMetadata, hostField);
    if (hostObj != nullptr) {
        jstring host = (jstring)hostObj;
        const char* hostStr = env->GetStringUTFChars(host, nullptr);
        result->host = hostStr;
        env->ReleaseStringUTFChars(host, hostStr);
    }

    if (env->GetIntField(rpcServerUnitMetadata, listeningPortField) != 0) {
        result->listeningPort = env->GetIntField(rpcServerUnitMetadata, listeningPortField);
    }
    if (env->GetIntField(rpcServerUnitMetadata, clientSocketFdField) != 0) {
        result->clientSocketFd = env->GetIntField(rpcServerUnitMetadata, clientSocketFdField);
    }

    return result;
}

std::unique_ptr<JniServiceUnitDefinition> jniServiceUnitDefinitionFromJobject(
        JNIEnv* env, jobject serviceUnitDefinition) {
    if (serviceUnitDefinition == nullptr) {
        return nullptr;
    }

    jclass serviceUnitDefinitionClass = env->GetObjectClass(serviceUnitDefinition);
    jfieldID identifierField =
            env->GetFieldID(serviceUnitDefinitionClass, "identifier",
                            "Lgoogle/sdv/gateway/client/JniServiceUnitIdentifier;");
    jfieldID unitTypeField = env->GetFieldID(serviceUnitDefinitionClass, "unitType",
                                             "Lgoogle/sdv/gateway/client/JniUnitType;");
    jfieldID publisherUnitMetadataField =
            env->GetFieldID(serviceUnitDefinitionClass, "publisherUnitMetadata",
                            "Lgoogle/sdv/gateway/client/JniPublisherUnitMetadata;");
    jfieldID rpcServerUnitMetadataField =
            env->GetFieldID(serviceUnitDefinitionClass, "rpcServerUnitMetadata",
                            "Lgoogle/sdv/gateway/client/JniRpcServerUnitMetadata;");

    jobject jIdentifier = env->GetObjectField(serviceUnitDefinition, identifierField);
    jobject jUnitType = env->GetObjectField(serviceUnitDefinition, unitTypeField);
    jobject jPublisherUnitMetadata =
            env->GetObjectField(serviceUnitDefinition, publisherUnitMetadataField);
    jobject jRpcServerUnitMetadata =
            env->GetObjectField(serviceUnitDefinition, rpcServerUnitMetadataField);

    std::unique_ptr<JniServiceUnitIdentifier> identifier =
            jniServiceUnitIdentifierFromJobject(env, jIdentifier);
    std::unique_ptr<JniUnitType> unitType = jniUnitTypeFromJobject(env, jUnitType);
    std::unique_ptr<JniPublisherUnitMetadata> publisherUnitMetadata =
            jniPublisherUnitMetadataFromJobject(env, jPublisherUnitMetadata);
    std::unique_ptr<JniRpcServerUnitMetadata> rpcServerUnitMetadata =
            jniRpcServerUnitMetadataFromJobject(env, jRpcServerUnitMetadata);

    auto result = std::make_unique<JniServiceUnitDefinition>();
    bool hasContent = false;
    if (identifier != nullptr) {
        result->identifier = *identifier;
        hasContent = true;
    }
    if (unitType != nullptr) {
        result->unitType = *unitType;
        hasContent = true;
    }
    if (rpcServerUnitMetadata != nullptr) {
        result->rpcServerUnitMetadata = *rpcServerUnitMetadata;
        hasContent = true;
    }
    if (publisherUnitMetadata != nullptr) {
        result->publisherUnitMetadata = *publisherUnitMetadata;
        hasContent = true;
    }
    if (hasContent) {
        return result;
    }
    return nullptr;
}

jobject jniServiceBundleIdentifierToJobject(JNIEnv* env,
                                            const JniServiceBundleIdentifier& identifier) {
    jclass javaClass = JniClasses::gInstance.serviceBundleIdentifierClass;
    jmethodID constructorId = env->GetMethodID(javaClass, "<init>", "()V");
    CHECK(constructorId != nullptr);
    jobject javaObj = env->NewObject(javaClass, constructorId);
    setStringFieldIfNotEmpty(env, identifier.sdvVmName, javaClass, "sdvVmName", javaObj);
    setStringFieldIfNotEmpty(env, identifier.packageName, javaClass, "packageName", javaObj);
    setStringFieldIfNotEmpty(env, identifier.serviceBundleName, javaClass, "serviceBundleName",
                             javaObj);
    setStringFieldIfNotEmpty(env, identifier.instanceName, javaClass, "instanceName", javaObj);
    return javaObj;
}

jobject jniServiceUnitIdentifierToJobject(JNIEnv* env, const JniServiceUnitIdentifier& identifier) {
    jclass javaClass = JniClasses::gInstance.serviceUnitIdentifierClass;
    jmethodID constructorId = env->GetMethodID(javaClass, "<init>", "()V");
    CHECK(constructorId != nullptr);
    jobject javaObj = env->NewObject(javaClass, constructorId);
    jobject serviceBundleIdentifierObj =
            jniServiceBundleIdentifierToJobject(env, identifier.serviceBundleIdentifier);
    setObjectFieldAndReleaseLocal(env, serviceBundleIdentifierObj, javaClass,
                                  "serviceBundleIdentifier",
                                  "Lgoogle/sdv/gateway/client/JniServiceBundleIdentifier;",
                                  javaObj);
    setStringFieldIfNotEmpty(env, identifier.serviceUnitName, javaClass, "serviceUnitName",
                             javaObj);
    return javaObj;
}

jobject jniUnitTypeToJobject(JNIEnv* env, const JniUnitType& unitType) {
    jclass javaClass = JniClasses::gInstance.unitTypeClass;
    jmethodID constructorId = env->GetMethodID(javaClass, "<init>", "()V");
    CHECK(constructorId != nullptr);
    jobject javaObj = env->NewObject(javaClass, constructorId);
    setStringFieldIfNotEmpty(env, unitType.packageName, javaClass, "packageName", javaObj);
    setStringFieldIfNotEmpty(env, unitType.serviceBundleName, javaClass, "serviceBundleName",
                             javaObj);
    setStringFieldIfNotEmpty(env, unitType.unitTypeName, javaClass, "unitTypeName", javaObj);
    return javaObj;
}

jobject jniRpcCredentialsToJobject(JNIEnv* env, const JniRpcCredentials& rpcCredentials) {
    jclass javaClass = JniClasses::gInstance.rpcCredentialsClass;
    jmethodID constructorId = env->GetMethodID(javaClass, "<init>", "()V");
    CHECK(constructorId != nullptr);
    jobject javaObj = env->NewObject(javaClass, constructorId);
    setStringFieldIfNotEmpty(env, rpcCredentials.privateKeyPem, javaClass, "privateKeyPem",
                             javaObj);
    setStringFieldIfNotEmpty(env, rpcCredentials.rootCertsPem, javaClass, "rootCertsPem", javaObj);
    setStringFieldIfNotEmpty(env, rpcCredentials.certChainPem, javaClass, "certChainPem", javaObj);
    setStringFieldIfNotEmpty(env, rpcCredentials.subjectAlternativeName, javaClass,
                             "subjectAlternativeName", javaObj);
    setStringFieldIfNotEmpty(env, rpcCredentials.vmName, javaClass, "vmName", javaObj);
    return javaObj;
}

jobject jniRpcServerUnitMetadataToJobject(JNIEnv* env,
                                          const JniRpcServerUnitMetadata& rpcServerUnitMetadata) {
    jclass javaClass = JniClasses::gInstance.rpcServerUnitMetadataClass;
    jmethodID constructorId = env->GetMethodID(javaClass, "<init>", "()V");
    CHECK(constructorId != nullptr);
    jobject javaObj = env->NewObject(javaClass, constructorId);

    setIntField(env, rpcServerUnitMetadata.metadataVersion, javaClass, "metadataVersion", javaObj);
    setByteArrayFieldIfNotEmpty(env, rpcServerUnitMetadata.metadataValueHolder, javaClass,
                                "metadataValueHolder", javaObj);
    setStringFieldIfNotEmpty(env, rpcServerUnitMetadata.host, javaClass, "host", javaObj);
    setIntField(env, rpcServerUnitMetadata.listeningPort, javaClass, "listeningPort", javaObj);
    setIntField(env, rpcServerUnitMetadata.clientSocketFd, javaClass, "clientSocketFd", javaObj);

    if (rpcServerUnitMetadata.rpcCredentials != JniRpcCredentials{}) {
        jobject rpcCredentialsObj =
                jniRpcCredentialsToJobject(env, rpcServerUnitMetadata.rpcCredentials);
        setObjectFieldAndReleaseLocal(env, rpcCredentialsObj, javaClass, "rpcCredentials",
                                      "Lgoogle/sdv/gateway/client/JniRpcCredentials;", javaObj);
    }

    return javaObj;
}

jobject jniPublisherUnitMetadataToJobject(JNIEnv* env,
                                          const JniPublisherUnitMetadata& publisherUnitMetadata) {
    jclass javaClass = JniClasses::gInstance.publisherUnitMetadataClass;
    jmethodID constructorId = env->GetMethodID(javaClass, "<init>", "()V");
    CHECK(constructorId != nullptr);
    jobject javaObj = env->NewObject(javaClass, constructorId);
    setIntField(env, publisherUnitMetadata.metadataVersion, javaClass, "metadataVersion", javaObj);
    setLongField(env, publisherUnitMetadata.publicationHandle, javaClass, "publicationHandle",
                 javaObj);
    setIntField(env, publisherUnitMetadata.messageSizeBytes, javaClass, "messageSizeBytes",
                javaObj);
    setIntField(env, publisherUnitMetadata.messageCount, javaClass, "messageCount", javaObj);
    setByteArrayFieldIfNotEmpty(env, publisherUnitMetadata.metadataValueHolder, javaClass,
                                "metadataValueHolder", javaObj);
    setStringFieldIfNotEmpty(env, publisherUnitMetadata.topicName, javaClass, "topicName", javaObj);

    return javaObj;
}

}  // namespace android::sdv::gateway::client
