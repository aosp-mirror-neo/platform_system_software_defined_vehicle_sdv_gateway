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

#include "ConversionJni.h"
#include "libsdvgatewayclient_jni.h"

#include <aidl/google/sdv/gateway/SdvGatewayStatusCode.h>
#include <log/log.h>

#include <jni.h>

using aidl::google::sdv::gateway::SdvGatewayStatusCode;

namespace android::sdv::gateway::client::internal {

// throws a SdvGatewayRuntimeException in Java land. The JNI function should return immediately
// after the exception is thrown to allow the Java code to propagate and handle the exception.
void throwSdvGatewayRuntimeException(JNIEnv* env, SdvGatewayStatusCode statusCode,
                                     const char* errorMessage) {
    const jclass clazz = JniClasses::gInstance.sdvGatewayRuntimeExceptionClass;
    jmethodID constructorId = env->GetMethodID(clazz, "<init>", "(ILjava/lang/String;)V");
    if (constructorId == nullptr) {
        ALOGE("Could not find SdvGatewayRuntimeException constructor");
        return;
    }
    jstring errorMessageJStr = env->NewStringUTF(errorMessage);
    if (errorMessageJStr == nullptr) {
        ALOGE("Could not instantiate error message string for SdvGatewayRuntimeException");
        return;
    }
    jobject exceptionObject =
            env->NewObject(clazz, constructorId, static_cast<int>(statusCode), errorMessageJStr);
    env->DeleteLocalRef(errorMessageJStr);
    if (exceptionObject == nullptr) {
        ALOGE("Could not instantiate SdvGatewayRuntimeException");
        return;
    }

    env->Throw(static_cast<jthrowable>(exceptionObject));
}

}  // namespace android::sdv::gateway::client::internal
