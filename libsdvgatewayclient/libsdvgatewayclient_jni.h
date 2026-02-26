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

#include <aidl/google/sdv/gateway/SdvGatewayStatusCode.h>

#include <jni.h>

namespace android::sdv::gateway::client {

namespace internal {
// throws a SdvGatewayRuntimeException in Java land. The JNI function should return immediately
// after the exception is thrown to allow the Java code to propagate and handle the exception.
void throwSdvGatewayRuntimeException(JNIEnv* env,
                                     aidl::google::sdv::gateway::SdvGatewayStatusCode statusCode,
                                     const char* errorMessage);
}  // namespace internal

void nativeInitComms(JNIEnv* env, jobject obj, jobject jServiceUnitIdentifier);
void nativeClose(JNIEnv* env, jobject);
jstring nativeGetOwnServiceFqinAsString(JNIEnv* env, jobject /*obj*/);
jboolean nativeVerifyRpcClientAuthorization(JNIEnv* env, jobject /*obj*/,
                                            jstring jClientSubjectAlternativeName,
                                            jstring jClientFqinHeader, jstring jServiceUnitName);
jobject nativeFindRpcServer(JNIEnv* env, jobject /*obj*/, jobject jServiceUnitIdentifier);
void nativeRegisterRpcServer(JNIEnv* env, jobject /*obj*/, jobject jServiceUnitDefinition);
jint nativeRegisterRpcServerWithFd(JNIEnv* env, jobject /*obj*/, jobject jServiceUnitDefinition);
void nativeUnregisterRpcServer(JNIEnv* env, jobject /*obj*/, jstring jServiceUnitName);
jlong nativeCreatePublication(JNIEnv* env, jobject /*obj*/, jobject jServiceUnitDefinition);
jobject nativeSubscribeToPublication(JNIEnv* env, jobject /*obj*/, jobject jServiceUnitIdentifier,
                                     jlong minIntervalMsm, jboolean fetchLastMessage);
void nativePublishMessage(JNIEnv* env, jobject /*obj*/, jlong destPublicationId, jbyteArray message,
                          jint messageSize);
jboolean nativeIsProcessBoundToSdvRpcNetworkInterface(JNIEnv* env, jobject /*obj*/);
void nativeUnbindProcessFromSdvRpcNetworkInterface(JNIEnv* env, jobject /*obj*/);
void nativeBindProcessToSdvRpcNetworkInterface(JNIEnv* env, jobject /*obj*/);
jbyteArray nativeReadMessage(JNIEnv* env, jclass /*clazz*/, jint srcPublicationId,
                             jint messageSize);
jobject nativeReadMessageList(JNIEnv* env, jclass /*clazz*/, jlong srcPublicationId,
                              jint messageSize, jint desiredMessageCount);
jobject nativeReadLatestAvailableMessageList(JNIEnv* env, jclass /*clazz*/, jlong srcPublicationId,
                                             jint messageSize, jint desiredMessageCount);
void nativeCloseSubscription(JNIEnv* env, jclass /*clazz*/, jlong publicationHandle);
void nativeDestroyPublication(JNIEnv* env, jclass /*clazz*/, jlong publicationHandle);
jobject nativeListServiceUnitsByName(JNIEnv* env, jclass /*clazz*/, jobject jServiceUnitIdentifier);
jobject nativeListServiceUnitsByType(JNIEnv* env, jclass /*clazz*/, jobject jUnitType);
jlong nativeRegisterListenerForServiceUnitChangeByName(JNIEnv* env, jclass /*clazz*/,
                                                       jlong jListenerId,
                                                       jobject jServiceUnitIdentifier);
jlong nativeRegisterListenerForServiceUnitChangeByType(JNIEnv* env, jclass /*clazz*/,
                                                       jlong jListenerId, jobject jUnitType);
void nativeUnregisterListenerForServiceUnitChangeByName(JNIEnv* env, jclass /*clazz*/,
                                                        jlong listenerHandle);
void nativeUnregisterListenerForServiceUnitChangeByType(JNIEnv* env, jclass /*clazz*/,
                                                        jlong listenerHandle);
}  // namespace android::sdv::gateway::client
