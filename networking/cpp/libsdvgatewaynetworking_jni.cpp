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

#define LOG_TAG "libsdvgatewaynetworking_jni"

#include <aidl/google/sdv/privileged/gatewaynetworking/CarPowerState.h>
#include <aidl/google/sdv/privileged/gatewaynetworking/IPrivilegedGatewayNetworking.h>
#include <android-base/logging.h>
#include <android/binder_auto_utils.h>
#include <android/binder_ibinder_jni.h>
#include <android/binder_manager.h>
#include <log/log.h>

#include <jni.h>
#include <sys/system_properties.h>

#include <memory>
#include <string>

namespace android::sdv::gateway::networking {

namespace {
using aidl::google::sdv::privileged::gatewaynetworking::CarPowerState;
using aidl::google::sdv::privileged::gatewaynetworking::IPrivilegedGatewayNetworking;
using ndk::SpAIBinder;

const char* NETWORK_INTERFACE_PROPERTY_NAME = "ro.boot.sdv.rpc.interface";

void* GatewayNetworkingToken_onCreate(void* args) {
    return args;
}
void GatewayNetworkingToken_onDestroy(void* /*userData*/) {}
binder_status_t GatewayNetworkingToken_onTransact(AIBinder*, transaction_code_t, const AParcel*,
                                                  AParcel*) {
    return STATUS_UNKNOWN_ERROR;
}

const AIBinder_Class* kGatewayNetworkingToken =
        AIBinder_Class_define("GatewayNetworkingToken", GatewayNetworkingToken_onCreate,
                              GatewayNetworkingToken_onDestroy, GatewayNetworkingToken_onTransact);

template <typename ServiceType>
bool waitForService(std::shared_ptr<ServiceType>& outService, std::string& outError) {
    std::string serviceName = ServiceType::descriptor;
    serviceName += "/default";
    if (!AServiceManager_isDeclared(serviceName.c_str())) {
        outError = serviceName + " not declared";
        return false;
    }
    SpAIBinder serviceBinder(AServiceManager_waitForService(serviceName.data()));
    auto service = ServiceType::fromBinder(serviceBinder);
    if (service == nullptr) {
        outError = serviceName + " not available";
        return false;
    }
    outService = service;
    return true;
}

void throwJException(JNIEnv* env, const std::string& errorMessage) {
    jclass exceptionClass = env->FindClass("java/lang/Exception");
    if (exceptionClass == nullptr) {
        ALOGE("Cannot find exception class");
        return;
    }
    jmethodID constructorId = env->GetMethodID(exceptionClass, "<init>", "(Ljava/lang/String;)V");
    if (constructorId == nullptr) {
        ALOGE("Could not find SdvGatewayRuntimeException constructor");
        return;
    }
    jstring errorMessageJStr = env->NewStringUTF(errorMessage.c_str());
    if (errorMessageJStr == nullptr) {
        ALOGE("Could not instantiate error message string for SdvGatewayRuntimeException");
        return;
    }
    jobject exceptionObject = env->NewObject(exceptionClass, constructorId, errorMessageJStr);
    env->DeleteLocalRef(errorMessageJStr);
    if (exceptionObject == nullptr) {
        ALOGE("Could not instantiate SdvGatewayRuntimeException");
        return;
    }

    env->Throw(static_cast<jthrowable>(exceptionObject));
}

}  // namespace

JavaVM* gVM;
jobject gJavaClientObj;

jstring nativeGetRpcNetworkInterfaceName(JNIEnv* env, jclass /*clazz*/) {
    // We are using the __system_property_find and __system_property_read_callback API (instead of
    // the android::base::GetProperty C++ API wrapping this internal C APIs) because the C APIs
    // allow us to differentiate between property does not exist and empty property value.
    const prop_info* property = __system_property_find(NETWORK_INTERFACE_PROPERTY_NAME);
    if (property == nullptr) {
        std::string errorMessage = "Unable to find system property ";
        errorMessage += NETWORK_INTERFACE_PROPERTY_NAME;
        throwJException(env, errorMessage);
        return nullptr;
    }

    // The __system_property_read_callback is a blocking call executed in the calling thread.
    std::string networkInterfaceName;
    __system_property_read_callback(
            property,
            [](void* cookie, const char*, const char* value, unsigned) {
                auto networkInterfaceName = reinterpret_cast<std::string*>(cookie);
                *networkInterfaceName = value;
            },
            &networkInterfaceName);

    if (networkInterfaceName.empty()) {
        std::string errorMessage = "Unable to read system property ";
        errorMessage += NETWORK_INTERFACE_PROPERTY_NAME;
        throwJException(env, errorMessage);
        return nullptr;
    }

    return env->NewStringUTF(networkInterfaceName.c_str());
}

void nativeSetRpcNetworkHandle(JNIEnv* env, jclass /*clazz*/, jlong networkHandle) {
    std::shared_ptr<IPrivilegedGatewayNetworking> service;
    std::string errorMessage;
    bool ok = waitForService<IPrivilegedGatewayNetworking>(service, errorMessage);
    if (!ok) {
        throwJException(env, errorMessage);
        return;
    }

    auto status = service->setRpcNetworkHandle(networkHandle);
    if (!status.isOk()) {
        throwJException(env, status.getDescription());
        return;
    }

    ndk::SpAIBinder linkToDeathToken;
    if (networkHandle != 0) {
        static ndk::SpAIBinder sLinkToDeathToken(AIBinder_new(kGatewayNetworkingToken, nullptr));
        linkToDeathToken = sLinkToDeathToken;
    }
    status = service->setNetworkServiceWatcher(linkToDeathToken);
    if (!status.isOk()) {
        throwJException(env, status.getDescription());
        return;
    }
}

CarPowerState carPowerStateToEnum(jint rawValue) {
    switch (rawValue) {
        case 0:
            return CarPowerState::INVALID;
        case 1:
            return CarPowerState::WAIT_FOR_VHAL;
        case 2:
            return CarPowerState::SUSPEND_ENTER;
        case 3:
            return CarPowerState::SUSPEND_EXIT;
        case 5:
            return CarPowerState::SHUTDOWN_ENTER;
        case 6:
            return CarPowerState::ON;
        case 7:
            return CarPowerState::SHUTDOWN_PREPARE;
        case 8:
            return CarPowerState::SHUTDOWN_CANCELLED;
        case 9:
            return CarPowerState::HIBERNATION_ENTER;
        case 10:
            return CarPowerState::HIBERNATION_EXIT;
        case 11:
            return CarPowerState::PRE_SHUTDOWN_PREPARE;
        case 12:
            return CarPowerState::POST_SUSPEND_ENTER;
        case 13:
            return CarPowerState::POST_SHUTDOWN_ENTER;
        case 14:
            return CarPowerState::POST_HIBERNATION_ENTER;
        default:
            return CarPowerState::INVALID;
    }
}

void nativeOnCarPowerStateChanged(JNIEnv* env, jclass /*clazz*/, jint newState) {
    std::shared_ptr<IPrivilegedGatewayNetworking> service;
    std::string errorMessage;
    bool ok = waitForService<IPrivilegedGatewayNetworking>(service, errorMessage);
    if (!ok) {
        throwJException(env, errorMessage);
        return;
    }

    auto enumState = carPowerStateToEnum(newState);
    if (enumState == CarPowerState::INVALID) {
        throwJException(env, "invalid state");
        return;
    }

    auto status = service->onCarPowerStateChanged(enumState);
    if (!status.isOk()) {
        throwJException(env, status.getDescription());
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
        {"nativeGetRpcNetworkInterfaceName", "()Ljava/lang/String;",
         reinterpret_cast<void*>(nativeGetRpcNetworkInterfaceName)},
        {"nativeSetRpcNetworkHandle", "(J)V", reinterpret_cast<void*>(nativeSetRpcNetworkHandle)},
        {"nativeOnCarPowerStateChanged", "(I)V",
         reinterpret_cast<void*>(nativeOnCarPowerStateChanged)},
};

int registerNativeMethods(JavaVM* vm, JNIEnv* env) {
    gVM = vm;
    const jclass clazz = env->FindClass("com/google/sdv/gateway/networking/GatewayNetworkingJni");
    if (clazz == nullptr) {
        ALOGE("Could not find class to register native functions");
        return -1;
    }

    auto status = env->RegisterNatives(clazz, gMethods, sizeof(gMethods) / sizeof(JNINativeMethod));
    return status;
}

}  // namespace android::sdv::gateway::networking

jint JNI_OnLoad(JavaVM* vm, void* /*reserved*/) {
    JNIEnv* env = nullptr;
    if (vm->GetEnv((void**)&env, JNI_VERSION_1_6) != JNI_OK) {
        return JNI_ERR;
    }
    if (android::sdv::gateway::networking::registerNativeMethods(vm, env)) {
        return JNI_ERR;
    }
    return JNI_VERSION_1_6;
}
