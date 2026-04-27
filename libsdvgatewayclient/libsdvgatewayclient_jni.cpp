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

#define LOG_TAG "libsdvgatewayclient_jni"

#include "libsdvgatewayclient_jni.h"

#include "ConversionJni.h"
#include "libsdvgatewayclient.h"

#include <aidl/google/sdv/gateway/ISdvGatewaySession.h>
#include <aidl/google/sdv/gateway/SdvGatewayStatusCode.h>
#include <aidl/google/sdv/gateway/data_tunnel/ClientDescriptor.h>
#include <aidl/google/sdv/gateway/data_tunnel/PublicationDescriptor.h>
#include <android-base/logging.h>
#include <android/binder_auto_utils.h>
#include <android/binder_ibinder_jni.h>
#include <android/binder_manager.h>
#include <log/log.h>

#include <jni.h>
#include <libsdv_dt_core.h>
#include <sys/socket.h>

#include <algorithm>
#include <condition_variable>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <type_traits>

namespace android::sdv::gateway::client {

namespace {
using aidl::google::sdv::gateway::ISdvGatewaySession;
using aidl::google::sdv::gateway::SdvGatewayStatusCode;
using aidl::google::sdv::gateway::data_tunnel::ClientDescriptor;
using aidl::google::sdv::gateway::data_tunnel::PublicationDescriptor;
using android::sdv::dt::core::CommChannel;
using ndk::SpAIBinder;

using internal::throwSdvGatewayRuntimeException;

// throws a SdvGatewayRuntimeException in Java land if the status contains an error.
bool throwSdvGatewayRuntimeExceptionIfErrorStatus(JNIEnv* env, const ASDVGateway_Status_t& status) {
    if (status.statusCode == ASDVGateway_StatusCode_OK) {
        return false;
    }

    const char* errorMessage = status.errorMessage != nullptr ? status.errorMessage : "";
    throwSdvGatewayRuntimeException(env, static_cast<SdvGatewayStatusCode>(status.statusCode),
                                    errorMessage);
    return true;
}

jobject createJavaBytesArrayList(JNIEnv* env, const std::vector<uint8_t>& buffer,
                                 size_t messageCount, size_t messageSize) {
    const jclass listClass = env->FindClass("java/util/ArrayList");
    if (listClass == nullptr) {
        ALOGE("Could not find ArrayList class");
        return nullptr;
    }
    jmethodID listConstructorId = env->GetMethodID(listClass, "<init>", "(I)V");
    if (listConstructorId == nullptr) {
        ALOGE("Could not find ArrayList constructor");
        return nullptr;
    }
    jmethodID listAddMethodId = env->GetMethodID(listClass, "add", "(Ljava/lang/Object;)Z");
    if (listAddMethodId == nullptr) {
        ALOGE("Could not find ArrayList.add method");
        return nullptr;
    }
    jobject listObject = env->NewObject(listClass, listConstructorId, messageCount);
    if (listObject == nullptr) {
        ALOGE("Could not instantiate ArrayList object");
        return nullptr;
    }

    for (size_t i = 0; i < messageCount; i++) {
        jbyteArray bytesObject = env->NewByteArray(messageSize);
        if (bytesObject == nullptr) {
            ALOGE("Could not instantiate byte[] object");
            return nullptr;
        }
        env->SetByteArrayRegion(bytesObject, 0, messageSize,
                                reinterpret_cast<const signed char*>(buffer.data() +
                                                                     i * messageSize));
        // Add the byte[] to the ArrayList
        env->CallBooleanMethod(listObject, listAddMethodId, bytesObject);
    }

    return listObject;
}

template <typename T>
jobjectArray createJavaObjectArray(JNIEnv* env, jclass itemClass, const std::vector<T>& items,
                                   jobject (*convertToJobject)(JNIEnv* env, const T&)) {
    jobjectArray result = env->NewObjectArray(items.size(), itemClass, nullptr);
    if (result == nullptr) {
        return nullptr;
    }
    for (size_t i = 0; i < items.size(); i++) {
        jobject item = convertToJobject(env, items[i]);
        if (item == nullptr) {
            env->DeleteLocalRef(result);
            return nullptr;
        }
        env->SetObjectArrayElement(result, i, item);
        env->DeleteLocalRef(item);
    }

    return result;
}

}  // namespace

JavaVM* gVM;
ASDVGateway_Client* gSdvGatewayClient;
jobject gJavaClientObj;
jmethodID gSubscriberNotifyMethodId;
jmethodID gServiceUnitChangeListenerCallbackMethodId;
jmethodID gClientNotifyMethodId;
jmethodID gRpcCredentialsNotifyMethodId;

// Status for the C API with allocated buffer for the error message.
struct StatusWithErrorMsg : ASDVGateway_Status_t {
    std::string errorMessageBuffer;

    StatusWithErrorMsg() {
        errorMessageBuffer = std::string(512, '\0');
        statusCode = ASDVGateway_StatusCode_OK;
        errorMessage = errorMessageBuffer.data();
        maxErrorMessageSize = errorMessageBuffer.size();
    }
};

ASDVGateway_StatusCode_t getRpcCredentials(JniRpcCredentials* outJniRpcCredentials,
                                           ASDVGateway_Status_t* outStatus) {
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_rpcCredentials(gSdvGatewayClient, &rpcCredentials, outStatus);
    if (statusCode != ASDVGateway_StatusCode_OK) {
        return statusCode;
    }

    if (rpcCredentials == nullptr) {
        return ASDVGateway_StatusCode_OK;
    }

    outJniRpcCredentials->privateKeyPem = rpcCredentials->privateKeyPem;
    outJniRpcCredentials->rootCertsPem = rpcCredentials->rootCertsPem;
    outJniRpcCredentials->certChainPem = rpcCredentials->certChainPem;
    outJniRpcCredentials->subjectAlternativeName = rpcCredentials->subjectAlternativeName;
    outJniRpcCredentials->vmName = rpcCredentials->vmName;
    ASDVGateway_Client_deleteRpcCredentials(gSdvGatewayClient, rpcCredentials);
    return ASDVGateway_StatusCode_OK;
}

void callOnClientNotifyJavaMethod(JNIEnv* env,
                                  ASDVGateway_ClientNotificationType notificationType) {
    env->CallVoidMethod(gJavaClientObj, gClientNotifyMethodId, static_cast<jint>(notificationType));
    if (env->ExceptionCheck()) {
        env->ExceptionDescribe();
    }
}

void callOnRpcCredentialsChangedJavaMethod(JNIEnv* env,
                                           const JniRpcCredentials& jniRpcCredentials) {
    jobject jRpcCredentials = jniRpcCredentialsToJobject(env, jniRpcCredentials);

    env->CallVoidMethod(gJavaClientObj, gRpcCredentialsNotifyMethodId, jRpcCredentials);
    if (env->ExceptionCheck()) {
        env->ExceptionDescribe();
    }
    if (jRpcCredentials != nullptr) {
        env->DeleteLocalRef(jRpcCredentials);
    }
}

void OnClientNotificationCallback(ASDVGateway_ClientNotificationType notificationType, void*) {
    switch (notificationType) {
        case ASDVGateway_ClientNotificationType_RootCertsChanged: {
            JniRpcCredentials jniRpcCredentials;
            ASDVGateway_StatusCode_t statusCode =
                    getRpcCredentials(&jniRpcCredentials, /*outStatus*/ nullptr);
            if (statusCode != ASDVGateway_StatusCode_OK) {
                break;
            }

            // Calls originating from a native C++ thread must attach the native thread to the Java
            // VM
            // in order to be able to call Java functions (C++ thread -> JNI -> Java). DO NOT attach
            // native threads from the Binder thread pool because it will cause errors when trying
            // to call Java functions.
            //
            // The alternative to attaching and detaching a native C++ thread is to: create a
            // dedicated native thread, attach it once, and dispatch all JNI -> Java callbacks to
            // the thread. Currently we don't have measurements to determine which approach is more
            // performant.
            JNIEnv* env = nullptr;
            int get_env_stat = gVM->GetEnv((void**)&env, JNI_VERSION_1_6);
            if (get_env_stat == JNI_EDETACHED) {
                if (gVM->AttachCurrentThread((JNIEnv**)&env, NULL) != 0) {
                    ALOGE("Failed to attach");
                }
            } else if (get_env_stat != JNI_OK) {
                ALOGE("GetEnv: status is Not JNI_OK");
            }
            CHECK(env != nullptr) << "JNI Env is null";

            callOnRpcCredentialsChangedJavaMethod(env, jniRpcCredentials);

            gVM->DetachCurrentThread();
        } break;
        default:
            // Calls originating from a native C++ thread must attach the native thread to the Java
            // VM
            // in order to be able to call Java functions (C++ thread -> JNI -> Java). DO NOT attach
            // native threads from the Binder thread pool because it will cause errors when trying
            // to call Java functions.
            //
            // The alternative to attaching and detaching a native C++ thread is to: create a
            // dedicated native thread, attach it once, and dispatch all JNI -> Java callbacks to
            // the thread. Currently we don't have measurements to determine which approach is more
            // performant.
            JNIEnv* env = nullptr;
            int get_env_stat = gVM->GetEnv((void**)&env, JNI_VERSION_1_6);
            if (get_env_stat == JNI_EDETACHED) {
                if (gVM->AttachCurrentThread((JNIEnv**)&env, NULL) != 0) {
                    ALOGE("Failed to attach");
                }
            } else if (get_env_stat != JNI_OK) {
                ALOGE("GetEnv: status is Not JNI_OK");
            }
            CHECK(env != nullptr) << "JNI Env is null";

            callOnClientNotifyJavaMethod(env, notificationType);

            gVM->DetachCurrentThread();
            break;
    }
}

void OnDtSubscriptionCallback(const ASDVGateway_SubscriptionNotificationData_t* data, void*) {
    if ((data->notificationType == ASDVGateway_SubscriptionNotificationType_DataAvailable) ||
        (data->notificationType == ASDVGateway_SubscriptionNotificationType_PublicationDestroyed)) {
        const ASDVGateway_PublicationMetadata_t* publication = &(data->publication);

        // Calls originating from a native C++ thread must attach the native thread to the Java VM
        // in order to be able to call Java functions (C++ thread -> JNI -> Java). DO NOT attach
        // native threads from the Binder thread pool because it will cause errors when trying to
        // call Java functions.
        //
        // The alternative to attaching and detaching a native C++ thread is to: create a dedicated
        // native thread, attach it once, and dispatch all JNI -> Java callbacks to the thread.
        // Currently we don't have measurements to determine which approach is more performant.
        JNIEnv* env = nullptr;
        int get_env_stat = gVM->GetEnv((void**)&env, JNI_VERSION_1_6);
        if (get_env_stat == JNI_EDETACHED) {
            if (gVM->AttachCurrentThread((JNIEnv**)&env, NULL) != 0) {
                ALOGE("Failed to attach");
            }
        } else if (get_env_stat != JNI_OK) {
            ALOGE("GetEnv: status is Not JNI_OK");
        }
        CHECK(env != nullptr) << "JNI Env is null";

        // Call onEventMethod on Java app to handle the parsed data
        env->CallVoidMethod(gJavaClientObj, gSubscriberNotifyMethodId, publication->publicationId,
                            static_cast<int>(data->notificationType));

        if (env->ExceptionCheck()) {
            env->ExceptionDescribe();
        }
        gVM->DetachCurrentThread();
    }
}

void OnFetchServiceUnitsCallback(const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
                                 void* userData) {
    JniServiceUnitDefinition jniServiceUnitDefinition;
    StatusWithErrorMsg statusWithErrorMsg;
    ASDVGateway_StatusCode_t status =
            fillJniServiceUnitDefinition(gSdvGatewayClient, serviceUnitDefinition,
                                         &jniServiceUnitDefinition, &statusWithErrorMsg);
    if (status != ASDVGateway_StatusCode_OK) {
        ALOGI("Failed to fillJniServiceUnitDefinition: %s", statusWithErrorMsg.errorMessage);
        return;
    }

    std::vector<JniServiceUnitDefinition>& jniServiceUnitDefinitions =
            *reinterpret_cast<std::vector<JniServiceUnitDefinition>*>(userData);
    jniServiceUnitDefinitions.push_back(jniServiceUnitDefinition);
}

void OnServiceUnitChangeListenerCallback(
        const ASDVGateway_ServiceUnitChangeEventType eventType,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition, void* userData) {
    JniServiceUnitDefinition jniServiceUnitDefinition;
    StatusWithErrorMsg statusWithErrorMsg;
    ASDVGateway_StatusCode_t status =
            fillJniServiceUnitDefinition(gSdvGatewayClient, serviceUnitDefinition,
                                         &jniServiceUnitDefinition, &statusWithErrorMsg);
    if (status != ASDVGateway_StatusCode_OK) {
        ALOGI("Failed to fillJniServiceUnitDefinition: %s", statusWithErrorMsg.errorMessage);
        return;
    }

    // Calls originating from a native C++ thread must attach the native thread to the Java VM in
    // order to be able to create Java objects or call Java functions (C++ thread -> JNI -> Java).
    // DO NOT attach native threads from the Binder thread pool because it will cause errors when
    // trying to call Java functions.
    JNIEnv* env = nullptr;
    int getEnvStat = gVM->GetEnv((void**)&env, JNI_VERSION_1_6);
    if (getEnvStat == JNI_EDETACHED) {
        if (gVM->AttachCurrentThread(&env, NULL) != 0) {
            ALOGE("Failed to attach");
        }
    } else if (getEnvStat != JNI_OK) {
        ALOGE("GetEnv: status is Not JNI_OK");
    }
    CHECK(env != nullptr) << "JNI Env is null";

    jobject jServiceUnitDefinition =
            jniServiceUnitDefinitionToJobject(env, jniServiceUnitDefinition);
    env->CallVoidMethod(gJavaClientObj, gServiceUnitChangeListenerCallbackMethodId,
                        /* listenerId */ reinterpret_cast<jlong>(userData),
                        static_cast<int>(eventType), jServiceUnitDefinition);

    if (env->ExceptionCheck()) {
        env->ExceptionDescribe();
    }
    gVM->DetachCurrentThread();
}

void nativeInitComms(JNIEnv* env, jobject obj, jobject jServiceUnitIdentifier) {
    StatusWithErrorMsg statusWithErrorMsg;
    ASDVGateway_InitCommsParams_t params;
    fillInitCommsParamsFromServiceBundleIdentifierJobject(env, jServiceUnitIdentifier, &params,
                                                          &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return;
    }
    if (gSdvGatewayClient != nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Native SDV Gateway client instance already created");
        return;
    }

    // global variables Setup for Java methods callback
    gJavaClientObj = env->NewGlobalRef(obj);
    jclass clazz = env->GetObjectClass(gJavaClientObj);
    if (clazz == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::INTERNAL,
                                        "Failed to find SdvConnectionManager class");
        return;
    }
    gSubscriberNotifyMethodId = env->GetMethodID(clazz, "onSubscriptionNotification", "(JI)V");
    if (gSubscriberNotifyMethodId == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::INTERNAL,
                                        "Failed to find onSubscriptionNotification callback "
                                        "method");
        return;
    }
    gServiceUnitChangeListenerCallbackMethodId =
            env->GetMethodID(clazz, "onServiceUnitChangeListenerCallback",
                             "(JILgoogle/sdv/gateway/client/JniServiceUnitDefinition;)V");
    if (gServiceUnitChangeListenerCallbackMethodId == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::INTERNAL,
                                        "Failed to find onServiceUnitChangeListenerCallback "
                                        "callback method");
        return;
    }
    gClientNotifyMethodId = env->GetMethodID(clazz, "onClientNotification", "(I)V");
    if (gClientNotifyMethodId == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::INTERNAL,
                                        "Failed to find onClientNotification callback method");
        return;
    }
    gRpcCredentialsNotifyMethodId =
            env->GetMethodID(clazz, "onRpcCredentialsChanged",
                             "(Lgoogle/sdv/gateway/client/JniRpcCredentials;)V");
    if (gRpcCredentialsNotifyMethodId == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::INTERNAL,
                                        "Failed to find onRpcCredentialsChanged callback method");
        return;
    }

    ASDVGateway_Client_new(&gSdvGatewayClient, &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return;
    }

    ASDVGateway_Client_initComms(gSdvGatewayClient, &params, &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return;
    }

    JniRpcCredentials jniRpcCredentials{};
    getRpcCredentials(&jniRpcCredentials, &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return;
    }

    if (jniRpcCredentials != JniRpcCredentials{}) {
        callOnRpcCredentialsChangedJavaMethod(env, jniRpcCredentials);
    }

    ASDVGateway_Client_setClientNotificationCallback(gSdvGatewayClient,
                                                     OnClientNotificationCallback,
                                                     /*userData*/ nullptr, &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return;
    }
}

void nativeClose(JNIEnv* env, jobject) {
    if (gSdvGatewayClient == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Native SDV Gateway client instance is not inited");
        return;
    }

    StatusWithErrorMsg statusWithErrorMsg;
    ASDVGateway_Client_delete(gSdvGatewayClient, &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return;
    }

    gSdvGatewayClient = nullptr;
    env->DeleteGlobalRef(gJavaClientObj);
    gJavaClientObj = nullptr;
}

jstring nativeGetOwnServiceFqinAsString(JNIEnv* env, jobject /*obj*/) {
    if (gSdvGatewayClient == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Native client not created. Was initComms not called?");
        return nullptr;
    }

    char buffer[ASDVGATEWAY_SERVICE_FQIN_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
    StatusWithErrorMsg statusWithErrorMsg;
    ASDVGateway_Client_getOwnServiceFqinAsString(gSdvGatewayClient, arraysize(buffer), buffer,
                                                 &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return nullptr;
    }

    return env->NewStringUTF(buffer);
}

jboolean nativeVerifyRpcClientAuthorization(JNIEnv* env, jobject /*obj*/,
                                            jstring jClientSubjectAlternativeName,
                                            jstring jClientFqinHeader, jstring jServiceUnitName) {
    if (gSdvGatewayClient == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Native client not created. Was initComms not called?");
        return JNI_FALSE;
    }
    const char* clientSubjectAlternativeNameCStr = nullptr;
    uint32_t clientSubjectAlternativeNameSize = 0;
    if (jClientSubjectAlternativeName != nullptr) {
        clientSubjectAlternativeNameCStr =
                env->GetStringUTFChars(jClientSubjectAlternativeName, nullptr);
        clientSubjectAlternativeNameSize = env->GetStringUTFLength(jClientSubjectAlternativeName);
    }
    const char* clientFqinHeaderCStr = nullptr;
    uint32_t clientFqinHeaderSize = 0;
    if (jClientFqinHeader != nullptr) {
        clientFqinHeaderCStr = env->GetStringUTFChars(jClientFqinHeader, nullptr);
        clientFqinHeaderSize = env->GetStringUTFLength(jClientFqinHeader);
    }

    const char* serviceUnitNameCStr = nullptr;
    uint32_t serviceUnitNameSize = 0;
    if (jServiceUnitName != nullptr) {
        serviceUnitNameCStr = env->GetStringUTFChars(jServiceUnitName, nullptr);
        serviceUnitNameSize = env->GetStringUTFLength(jServiceUnitName);
    }

    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_verifyRpcClientAuthorization(gSdvGatewayClient,
                                                            clientSubjectAlternativeNameCStr,
                                                            clientSubjectAlternativeNameSize,
                                                            clientFqinHeaderCStr,
                                                            clientFqinHeaderSize,
                                                            serviceUnitNameCStr,
                                                            serviceUnitNameSize, nullptr);

    if (clientSubjectAlternativeNameCStr != nullptr) {
        env->ReleaseStringUTFChars(jClientSubjectAlternativeName, clientSubjectAlternativeNameCStr);
    }
    if (clientFqinHeaderCStr != nullptr) {
        env->ReleaseStringUTFChars(jClientFqinHeader, clientFqinHeaderCStr);
    }
    if (serviceUnitNameCStr != nullptr) {
        env->ReleaseStringUTFChars(jServiceUnitName, serviceUnitNameCStr);
    }
    switch (statusCode) {
        case ASDVGateway_StatusCode_OK:
            return JNI_TRUE;
        case ASDVGateway_StatusCode_PERMISSION_DENIED:
            return JNI_FALSE;
        default:
            throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::INTERNAL, "Unexpected");
    }
    return JNI_FALSE;
}

jboolean nativeIsProcessBoundToSdvRpcNetworkInterface(JNIEnv* env, jobject) {
    if (gSdvGatewayClient == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Native client not created. Was initComms not called?");
        return JNI_FALSE;
    }

    if (ASDVGateway_Client_isProcessBoundToSdvRpcNetworkInterface(gSdvGatewayClient)) {
        return JNI_TRUE;
    }
    return JNI_FALSE;
}

void nativeUnbindProcessFromSdvRpcNetworkInterface(JNIEnv* env, jobject) {
    if (gSdvGatewayClient == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Native client not created. Was initComms not called?");
        return;
    }

    StatusWithErrorMsg statusWithErrorMsg;
    ASDVGateway_Client_unbindProcessFromSdvRpcNetworkInterface(gSdvGatewayClient,
                                                               &statusWithErrorMsg);
    throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg);
}

void nativeBindProcessToSdvRpcNetworkInterface(JNIEnv* env, jobject) {
    if (gSdvGatewayClient == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Native client not created. Was initComms not called?");
        return;
    }

    StatusWithErrorMsg statusWithErrorMsg;
    ASDVGateway_Client_bindProcessToSdvRpcNetworkInterface(gSdvGatewayClient, &statusWithErrorMsg);
    throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg);
}

jobject nativeFindRpcServer(JNIEnv* env, jobject /*obj*/, jobject jServiceUnitIdentifier) {
    ASDVGateway_FindRpcServerByNameParams_t params;
    StatusWithErrorMsg statusWithErrorMsg;
    fillFindRpcServerByNameParamsFromServiceUnitIdentifierJobject(env, jServiceUnitIdentifier,
                                                                  &params, &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return nullptr;
    }
    if (gSdvGatewayClient == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Native client not created. Was initComms not called?");
        return nullptr;
    }

    int32_t socketFileDescriptor = -1;
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    ASDVGateway_Client_findRpcServerByNameWithFd(gSdvGatewayClient, &params, &socketFileDescriptor,
                                                 &rpcCredentials, &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return nullptr;
    }

    JniRpcServerUnitMetadata metadata{};
    metadata.clientSocketFd = socketFileDescriptor;
    if (rpcCredentials != nullptr) {
        metadata.rpcCredentials.privateKeyPem = rpcCredentials->privateKeyPem;
        metadata.rpcCredentials.rootCertsPem = rpcCredentials->rootCertsPem;
        metadata.rpcCredentials.certChainPem = rpcCredentials->certChainPem;
        metadata.rpcCredentials.subjectAlternativeName = rpcCredentials->subjectAlternativeName;
        metadata.rpcCredentials.vmName = rpcCredentials->vmName;
        ASDVGateway_Client_deleteRpcCredentials(gSdvGatewayClient, rpcCredentials);
    }

    jobject result = jniRpcServerUnitMetadataToJobject(env, metadata);
    if (result == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Failed to create JniRpcServerUnitMetadata result");
        return nullptr;
    }
    return result;
}

void nativeRegisterRpcServer(JNIEnv* env, jobject /*obj*/, jobject jServiceUnitDefinition) {
    ASDVGateway_RegisterRpcServerParams_t params;
    std::vector<uint8_t> valueHolderBuffer;
    StatusWithErrorMsg statusWithErrorMsg;
    fillRegisterRpcServerParamsFromServiceUnitDefinitionJobject(env, jServiceUnitDefinition,
                                                                &params, &valueHolderBuffer,
                                                                &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return;
    }
    if (gSdvGatewayClient == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Native client not created. Was initComms not called?");
        return;
    }

    ASDVGateway_Client_registerRpcServer(gSdvGatewayClient, &params, &statusWithErrorMsg);
    throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg);
}

jint nativeRegisterRpcServerWithFd(JNIEnv* env, jobject /*obj*/, jobject jServiceUnitDefinition) {
    ASDVGateway_RegisterRpcServerParams_t params;
    std::vector<uint8_t> valueHolderBuffer;
    StatusWithErrorMsg statusWithErrorMsg;
    fillRegisterRpcServerParamsFromServiceUnitDefinitionJobject(env, jServiceUnitDefinition,
                                                                &params, &valueHolderBuffer,
                                                                &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return -1;
    }
    if (gSdvGatewayClient == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Native client not created. Was initComms not called?");
        return -1;
    }

    int32_t fileDescriptor = -1;
    ASDVGateway_Client_registerRpcServerWithFd(gSdvGatewayClient, &params, &fileDescriptor,
                                               &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return -1;
    }
    return fileDescriptor;
}

jint nativeSocketAccept(JNIEnv* /*env*/, jobject /*obj*/, jint jSocketFileDescriptor) {
    int flags = 0;
    // flags |= SOCK_NONBLOCK;
    flags |= SOCK_CLOEXEC;
    int clientFd = accept4(jSocketFileDescriptor, nullptr, nullptr, flags);
    return clientFd;
}

void nativeFdSetBlocking(JNIEnv* env, jobject /*obj*/, jint socketFileDescriptor,
                         jboolean blocking) {
    int flags = fcntl(socketFileDescriptor, F_GETFL, 0);
    if (flags == -1) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "fcntl failed to get flags");
        return;
    }
    if (blocking) {
        flags &= ~O_NONBLOCK;
    } else {
        flags |= O_NONBLOCK;
    }
    if (fcntl(socketFileDescriptor, F_SETFL, flags) == -1) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "fcntl failed to set flags");
        return;
    }
}

void nativeUnregisterRpcServer(JNIEnv* env, jobject /*obj*/, jstring jServiceUnitName) {
    ASDVGateway_UnregisterRpcServerParams_t params;
    StatusWithErrorMsg statusWithErrorMsg;

    if (gSdvGatewayClient == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Native client not created. Was initComms not called?");
        return;
    }
    fillUnregisterRpcServerParamsFromServiceUnitNameJstring(env, jServiceUnitName, &params,
                                                            &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return;
    }

    ASDVGateway_Client_unregisterRpcServer(gSdvGatewayClient, &params, &statusWithErrorMsg);
    throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg);
}

jlong nativeCreatePublication(JNIEnv* env, jobject /*obj*/, jobject jServiceUnitDefinition) {
    ASDVGateway_CreatePublicationParamsV2_t params;
    std::vector<uint8_t> valueHolderBuffer;
    StatusWithErrorMsg statusWithErrorMsg;
    fillCreatePublicationParamsV2FromServiceUnitDefinitionJobject(env, jServiceUnitDefinition,
                                                                  &params, &valueHolderBuffer,
                                                                  &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return 0;
    }
    if (gSdvGatewayClient == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Native client not created. Was initComms not called?");
        return 0;
    }

    ASDVGateway_PublicationMetadata_t metadata;
    ASDVGateway_Client_createPublicationV2(gSdvGatewayClient, &params, &metadata,
                                           &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return 0;
    }

    return metadata.publicationId;
}

// A valid minIntervalMs can be represented as an uint32_t (ASDVGateway_Subscriber_Options_t).
// A negative minIntervalMs value indicates that no notifications should be sent (listener is null).
jobject nativeSubscribeToPublication(JNIEnv* env, jobject /*obj*/, jobject jServiceUnitIdentifier,
                                     jlong minIntervalMs, jboolean fetchLastMessageOnSubscribe) {
    ASDVGateway_SubscribeToPublicationByNameParams_t params;
    StatusWithErrorMsg statusWithErrorMsg;
    fillSubscribeToPublicationByNameParamsFromServiceUnitIdentifierJobject(env,
                                                                           jServiceUnitIdentifier,
                                                                           &params,
                                                                           &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return nullptr;
    }
    if (minIntervalMs > std::numeric_limits<uint32_t>::max()) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::INVALID_ARGUMENT,
                                        "minIntervalMs contains an invalid value");
        return nullptr;
    }
    if (gSdvGatewayClient == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Native client not created. Was initComms not called?");
        return nullptr;
    }

    ASDVGateway_Subscriber_Options_t options{};
    ASDVGateway_SubscriptionNotificationCallback notificationCallback = nullptr;
    if (minIntervalMs >= 0) {
        options.minIntervalMs = static_cast<uint32_t>(minIntervalMs);
        notificationCallback = OnDtSubscriptionCallback;
    }

    if (fetchLastMessageOnSubscribe) {
        options.flags = ASDVGATEWAY_SUBSCRIBER_OPTIONS_FLAG_FETCHLASTMESSAGE;
    }

    ASDVGateway_PublicationMetadata_t metadata;
    ASDVGateway_Client_subscribeToPublicationByName(gSdvGatewayClient, &params, &options,
                                                    notificationCallback,
                                                    /*notificationCallbackUserData*/ nullptr,
                                                    &metadata, &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return nullptr;
    }

    JniPublisherUnitMetadata jniMetadata;
    jniMetadata.publicationHandle = metadata.publicationId;
    jniMetadata.messageSizeBytes = metadata.messageSizeBytes;
    jniMetadata.messageCount = metadata.messageCount;
    return jniPublisherUnitMetadataToJobject(env, jniMetadata);
}

void nativePublishMessage(JNIEnv* env, jobject /*obj*/, jlong destPublicationId, jbyteArray message,
                          jint messageSize) {
    const jsize len = env->GetArrayLength(message);
    jbyte* nativeMessage = env->GetByteArrayElements(message, nullptr);
    std::vector<uint8_t> byteVector(messageSize);
    std::copy_n(nativeMessage, len, byteVector.begin());
    env->ReleaseByteArrayElements(message, nativeMessage, JNI_ABORT);

    if (gSdvGatewayClient == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Data Tunnel comm channel not created");
        return;
    }
    StatusWithErrorMsg statusWithErrorMsg;
    ASDVGateway_Client_publishMessages(gSdvGatewayClient, byteVector.data(), byteVector.size(),
                                       destPublicationId, &statusWithErrorMsg);
    throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg);
}

jbyteArray nativeReadMessage(JNIEnv* env, jclass /*clazz*/, jint srcPublicationId,
                             jint messageSize) {
    if (gSdvGatewayClient == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Data Tunnel comm channel not created");
        return nullptr;
    }
    StatusWithErrorMsg statusWithErrorMsg;
    const uint32_t desiredMessageCount = 1;
    std::vector<uint8_t> buffer(messageSize * desiredMessageCount);
    uint32_t actualMessageCount = 0;
    ASDVGateway_Client_readAvailableMessages(gSdvGatewayClient, srcPublicationId, buffer.data(),
                                             buffer.size(), &actualMessageCount,
                                             &statusWithErrorMsg);
    // Return null without throwing an exception in case no messages are available for reading.
    if (statusWithErrorMsg.statusCode == ASDVGateway_StatusCode_UNAVAILABLE) {
        return nullptr;
    }
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return nullptr;
    }
    if (actualMessageCount == 1) {
        jbyteArray bytesObject = env->NewByteArray(messageSize);
        if (bytesObject == nullptr) {
            throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::INTERNAL,
                                            "Failed to allocate byte[] for read message");
            return nullptr;
        }
        env->SetByteArrayRegion(bytesObject, 0, messageSize,
                                reinterpret_cast<const signed char*>(buffer.data()));
        return bytesObject;
    }
    return nullptr;
}

namespace {
jobject internalReadMessageList(JNIEnv* env, jclass /*clazz*/, jlong srcPublicationId,
                                jint messageSize, jint desiredMessageCount,
                                decltype(ASDVGateway_Client_readAvailableMessages) method) {
    static_assert(std::is_same_v<decltype(ASDVGateway_Client_readAvailableMessages),
                                 decltype(ASDVGateway_Client_readLatestAvailableMessages)>,
                  "ASDVGateway_Client_readAvailableMessages and "
                  "ASDVGateway_Client_readLatestAvailableMessages have different signatures.");

    if (desiredMessageCount <= 0) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::INVALID_ARGUMENT,
                                        "desiredMessageCount must be > 0");
        return nullptr;
    }
    if (gSdvGatewayClient == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Native client not created. Was initComms not called?");
        return nullptr;
    }

    StatusWithErrorMsg statusWithErrorMsg;
    std::vector<uint8_t> buffer(messageSize * desiredMessageCount);
    uint32_t actualMessageCount = 0;
    method(gSdvGatewayClient, srcPublicationId, buffer.data(), buffer.size(), &actualMessageCount,
           &statusWithErrorMsg);
    // Return null without throwing an exception in case no messages are available for reading.
    if (statusWithErrorMsg.statusCode == ASDVGateway_StatusCode_UNAVAILABLE) {
        return nullptr;
    }
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return nullptr;
    }
    if (actualMessageCount > 0) {
        return createJavaBytesArrayList(env, buffer, actualMessageCount, messageSize);
    }
    return nullptr;
}
}  // namespace

jobject nativeReadMessageList(JNIEnv* env, jclass clazz, jlong srcPublicationId, jint messageSize,
                              jint desiredMessageCount) {
    return internalReadMessageList(env, clazz, srcPublicationId, messageSize, desiredMessageCount,
                                   ASDVGateway_Client_readAvailableMessages);
}

jobject nativeReadLatestAvailableMessageList(JNIEnv* env, jclass clazz, jlong srcPublicationId,
                                             jint messageSize, jint desiredMessageCount) {
    return internalReadMessageList(env, clazz, srcPublicationId, messageSize, desiredMessageCount,
                                   ASDVGateway_Client_readLatestAvailableMessages);
}

void nativeCloseSubscription(JNIEnv* env, jclass /*clazz*/, jlong publicationHandle) {
    if (gSdvGatewayClient == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Native client not created. Was initComms not called?");
        return;
    }

    StatusWithErrorMsg statusWithErrorMsg;
    ASDVGateway_Client_unsubscribeFromPublication(gSdvGatewayClient,
                                                  static_cast<int32_t>(publicationHandle),
                                                  &statusWithErrorMsg);
    throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg);
}

void nativeDestroyPublication(JNIEnv* env, jclass /*clazz*/, jlong publicationHandle) {
    if (gSdvGatewayClient == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Native client not created. Was initComms not called?");
        return;
    }

    StatusWithErrorMsg statusWithErrorMsg;
    ASDVGateway_Client_destroyPublication(gSdvGatewayClient,
                                          static_cast<int32_t>(publicationHandle),
                                          &statusWithErrorMsg);
    throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg);
}

jobject nativeListServiceUnitsByName(JNIEnv* env, jclass /*clazz*/,
                                     jobject jServiceUnitIdentifier) {
    StatusWithErrorMsg statusWithErrorMsg;
    ASDVGateway_UnitNameDiscoveryArgs_t unitNameDiscoveryArgs;
    fillUnitNameDiscoveryArgsFromServiceUnitIdentifierJobject(env, jServiceUnitIdentifier,
                                                              &unitNameDiscoveryArgs,
                                                              &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return nullptr;
    }
    if (gSdvGatewayClient == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Native client not created. Was initComms not called?");
        return nullptr;
    }
    std::vector<JniServiceUnitDefinition> jniServiceUnitDefinitions;
    ASDVGateway_Client_fetchServiceUnitsByName(gSdvGatewayClient, &unitNameDiscoveryArgs,
                                               OnFetchServiceUnitsCallback, /*userData*/
                                               reinterpret_cast<void*>(&jniServiceUnitDefinitions),
                                               &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return nullptr;
    }
    jclass serviceUnitDefinitionClass = JniClasses::gInstance.serviceUnitDefinitionClass;
    jobjectArray result =
            createJavaObjectArray(env, serviceUnitDefinitionClass, jniServiceUnitDefinitions,
                                  jniServiceUnitDefinitionToJobject);
    if (result == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::INTERNAL,
                                        "Failed to create Java result array");
        return nullptr;
    }
    return result;
}

jobject nativeListServiceUnitsByType(JNIEnv* env, jclass /*clazz*/, jobject jUnitType) {
    StatusWithErrorMsg statusWithErrorMsg;
    ASDVGateway_UnitType_t unitType;
    fillUnitTypeFromUnitTypeJobject(env, jUnitType, &unitType, &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return nullptr;
    }
    if (gSdvGatewayClient == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Native client not created. Was initComms not called?");
        return nullptr;
    }
    std::vector<JniServiceUnitDefinition> jniServiceUnitDefinitions;
    ASDVGateway_Client_fetchServiceUnitsByType(gSdvGatewayClient, &unitType,
                                               OnFetchServiceUnitsCallback, /*userData*/
                                               reinterpret_cast<void*>(&jniServiceUnitDefinitions),
                                               &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return nullptr;
    }
    jclass serviceUnitDefinitionClass = JniClasses::gInstance.serviceUnitDefinitionClass;
    jobjectArray result =
            createJavaObjectArray(env, serviceUnitDefinitionClass, jniServiceUnitDefinitions,
                                  jniServiceUnitDefinitionToJobject);
    if (result == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::INTERNAL,
                                        "Failed to create Java result array");
        return nullptr;
    }
    return result;
}

jlong nativeRegisterListenerForServiceUnitChangeByName(JNIEnv* env, jclass /*clazz*/,
                                                       jlong jListenerId,
                                                       jobject jServiceUnitIdentifier) {
    StatusWithErrorMsg statusWithErrorMsg;
    ASDVGateway_UnitNameDiscoveryArgs_t unitNameDiscoveryArgs;
    fillUnitNameDiscoveryArgsFromServiceUnitIdentifierJobject(env, jServiceUnitIdentifier,
                                                              &unitNameDiscoveryArgs,
                                                              &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return 0;
    }
    if (gSdvGatewayClient == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Native client not created. Was initComms not called?");
        return 0;
    }
    ASDVGateway_ServiceUnitChangeByNameListenerHandle* handle = nullptr;
    ASDVGateway_Client_registerListenerForServiceUnitChangeByName(
            gSdvGatewayClient, &unitNameDiscoveryArgs, OnServiceUnitChangeListenerCallback,
            /*userData*/ reinterpret_cast<void*>(jListenerId), &handle, &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return 0;
    }
    return reinterpret_cast<jlong>(handle);
}

jlong nativeRegisterListenerForServiceUnitChangeByType(JNIEnv* env, jclass /*clazz*/,
                                                       jlong jListenerId, jobject jUnitType) {
    StatusWithErrorMsg statusWithErrorMsg;
    ASDVGateway_UnitType_t unitType;
    fillUnitTypeFromUnitTypeJobject(env, jUnitType, &unitType, &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return 0;
    }
    if (gSdvGatewayClient == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Native client not created. Was initComms not called?");
        return 0;
    }
    ASDVGateway_ServiceUnitChangeByTypeListenerHandle* handle = nullptr;
    ASDVGateway_Client_registerListenerForServiceUnitChangeByType(
            gSdvGatewayClient, &unitType, OnServiceUnitChangeListenerCallback,
            /*userData*/ reinterpret_cast<void*>(jListenerId), &handle, &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return 0;
    }
    return reinterpret_cast<jlong>(handle);
}

void nativeUnregisterListenerForServiceUnitChangeByName(JNIEnv* env, jclass /*clazz*/,
                                                        jlong listenerHandle) {
    StatusWithErrorMsg statusWithErrorMsg;
    if (gSdvGatewayClient == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Native client not created. Was initComms not called?");
        return;
    }
    ASDVGateway_Client_unregisterListenerForServiceUnitChangeByName(
            gSdvGatewayClient,
            reinterpret_cast<ASDVGateway_ServiceUnitChangeByNameListenerHandle*>(listenerHandle),
            &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return;
    }
}

void nativeUnregisterListenerForServiceUnitChangeByType(JNIEnv* env, jclass /*clazz*/,
                                                        jlong listenerHandle) {
    StatusWithErrorMsg statusWithErrorMsg;
    if (gSdvGatewayClient == nullptr) {
        throwSdvGatewayRuntimeException(env, SdvGatewayStatusCode::FAILED_PRECONDITION,
                                        "Native client not created. Was initComms not called?");
        return;
    }
    ASDVGateway_Client_unregisterListenerForServiceUnitChangeByType(
            gSdvGatewayClient,
            reinterpret_cast<ASDVGateway_ServiceUnitChangeByTypeListenerHandle*>(listenerHandle),
            &statusWithErrorMsg);
    if (throwSdvGatewayRuntimeExceptionIfErrorStatus(env, statusWithErrorMsg)) {
        return;
    }
}

/**
 * List of the native methods to register as part of the Java class. The method signature must match
 * the Java file.
 *
 * Java   - JNI string
 * class  - L<class/path/with/namespace>;
 * String - Ljava/lang/String;
 * byte[] - [B
 * int    - I
 * long   - J
 * bool   - Z
 * void   - V
 */
static JNINativeMethod gMethods[] = {
        {"nativeInitComms", "(Lgoogle/sdv/gateway/client/JniServiceBundleIdentifier;)V",
         reinterpret_cast<void*>(nativeInitComms)},
        {"nativeClose", "()V", reinterpret_cast<void*>(nativeClose)},
        {"nativeGetOwnServiceFqinAsString", "()Ljava/lang/String;",
         reinterpret_cast<void*>(nativeGetOwnServiceFqinAsString)},
        {"nativeVerifyRpcClientAuthorization",
         "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)Z",
         reinterpret_cast<void*>(nativeVerifyRpcClientAuthorization)},
        // RPC
        {"nativeIsProcessBoundToSdvRpcNetworkInterface", "()Z",
         reinterpret_cast<void*>(nativeIsProcessBoundToSdvRpcNetworkInterface)},
        {"nativeUnbindProcessFromSdvRpcNetworkInterface", "()V",
         reinterpret_cast<void*>(nativeUnbindProcessFromSdvRpcNetworkInterface)},
        {"nativeBindProcessToSdvRpcNetworkInterface", "()V",
         reinterpret_cast<void*>(nativeBindProcessToSdvRpcNetworkInterface)},
        {"nativeRegisterRpcServer", "(Lgoogle/sdv/gateway/client/JniServiceUnitDefinition;)V",
         reinterpret_cast<void*>(nativeRegisterRpcServer)},
        {"nativeRegisterRpcServerWithFd", "(Lgoogle/sdv/gateway/client/JniServiceUnitDefinition;)I",
         reinterpret_cast<void*>(nativeRegisterRpcServerWithFd)},
        {"nativeSocketAccept", "(I)I", reinterpret_cast<void*>(nativeSocketAccept)},
        {"nativeFdSetBlocking", "(IZ)V", reinterpret_cast<void*>(nativeFdSetBlocking)},
        {"nativeUnregisterRpcServer", "(Ljava/lang/String;)V",
         reinterpret_cast<void*>(nativeUnregisterRpcServer)},
        {"nativeFindRpcServer",
         "(Lgoogle/sdv/gateway/client/JniServiceUnitIdentifier;)Lgoogle/sdv/gateway/client/"
         "JniRpcServerUnitMetadata;",
         reinterpret_cast<void*>(nativeFindRpcServer)},
        // Data Tunnel - publisher
        {"nativeCreatePublication", "(Lgoogle/sdv/gateway/client/JniServiceUnitDefinition;)J",
         reinterpret_cast<void*>(nativeCreatePublication)},
        {"nativePublishMessage", "(J[BI)V", reinterpret_cast<void*>(nativePublishMessage)},
        // Data Tunnel - subscriber
        {"nativeSubscribeToPublication",
         "(Lgoogle/sdv/gateway/client/JniServiceUnitIdentifier;JZ)Lgoogle/sdv/gateway/client/"
         "JniPublisherUnitMetadata;",
         reinterpret_cast<void*>(nativeSubscribeToPublication)},
        {"nativeReadMessage", "(JI)[B", reinterpret_cast<void*>(nativeReadMessage)},
        {"nativeReadMessageList", "(JII)Ljava/util/List;",
         reinterpret_cast<void*>(nativeReadMessageList)},
        {"nativeReadLatestAvailableMessageList", "(JII)Ljava/util/List;",
         reinterpret_cast<void*>(nativeReadLatestAvailableMessageList)},
        {"nativeCloseSubscription", "(J)V", reinterpret_cast<void*>(nativeCloseSubscription)},
        {"nativeDestroyPublication", "(J)V", reinterpret_cast<void*>(nativeDestroyPublication)},
        // Service Discovery
        {"nativeListServiceUnitsByName",
         "(Lgoogle/sdv/gateway/client/JniServiceUnitIdentifier;)[Lgoogle/sdv/gateway/client/"
         "JniServiceUnitDefinition;",
         reinterpret_cast<void*>(nativeListServiceUnitsByName)},
        {"nativeListServiceUnitsByType",
         "(Lgoogle/sdv/gateway/client/JniUnitType;)[Lgoogle/sdv/gateway/client/"
         "JniServiceUnitDefinition;",
         reinterpret_cast<void*>(nativeListServiceUnitsByType)},
        {"nativeRegisterListenerForServiceUnitChangeByName",
         "(JLgoogle/sdv/gateway/client/JniServiceUnitIdentifier;)J",
         reinterpret_cast<void*>(nativeRegisterListenerForServiceUnitChangeByName)},
        {"nativeRegisterListenerForServiceUnitChangeByType",
         "(JLgoogle/sdv/gateway/client/JniUnitType;)J",
         reinterpret_cast<void*>(nativeRegisterListenerForServiceUnitChangeByType)},
        {"nativeUnregisterListenerForServiceUnitChangeByName", "(J)V",
         reinterpret_cast<void*>(nativeUnregisterListenerForServiceUnitChangeByName)},
        {"nativeUnregisterListenerForServiceUnitChangeByType", "(J)V",
         reinterpret_cast<void*>(nativeUnregisterListenerForServiceUnitChangeByType)},
};

int registerSdvGatewayClient(JavaVM* vm, JNIEnv* env) {
    gVM = vm;
    const jclass clazz = env->FindClass("google/sdv/gateway/client/JniClient");
    if (clazz == nullptr) {
        ALOGE("Could not find class to register native functions");
        return -1;
    }

    auto status = env->RegisterNatives(clazz, gMethods, sizeof(gMethods) / sizeof(JNINativeMethod));
    return status;
}

}  // namespace android::sdv::gateway::client

jint JNI_OnLoad(JavaVM* vm, void* /*reserved*/) {
    JNIEnv* env = nullptr;
    if (vm->GetEnv((void**)&env, JNI_VERSION_1_6) != JNI_OK) {
        return JNI_ERR;
    }
    // Failure to find the Jni* Java classes causes the JNI load to fail.
    if (!android::sdv::gateway::client::JniClasses::gInstance.init(env)) {
        return JNI_ERR;
    }
    if (android::sdv::gateway::client::registerSdvGatewayClient(vm, env)) {
        return JNI_ERR;
    }
    return JNI_VERSION_1_6;
}
