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

package com.google.sdv.gateway.networking;

import android.util.Log;

/**
 * GatewayNetworkingJni provides JNI methods for interacting with the SDV Gateway's
 * IPrivilegedGatewayNetworking AIDL API.
 *
 * <p>NOTE: Finding the AIDL service directly from Java code is only supported from system or
 * framework libraries, but not vendor.
 */
class GatewayNetworkingJni implements GatewayNetworkingJniInterface {
  private static final String TAG = "SdvGatewayNetworking";

  private static final String JNI_LIBRARY_NAME = "sdvgatewaynetworking_jni";
  private static GatewayNetworkingJni sInstance = null;
  private static Object sInstanceLock = new Object();

  native String nativeGetRpcNetworkInterfaceName() throws Exception;

  native void nativeSetRpcNetworkHandle(long networkHandle) throws Exception;

  native void nativeOnCarPowerStateChanged(int networkHandle) throws Exception;

  @Override
  public String getRpcNetworkInterfaceName() throws Exception {
    return nativeGetRpcNetworkInterfaceName();
  }

  @Override
  public void setRpcNetworkHandle(long networkHandle) throws Exception {
    nativeSetRpcNetworkHandle(networkHandle);
  }

  @Override
  public void onCarPowerStateChanged(int networkHandle) throws Exception {
    nativeOnCarPowerStateChanged(networkHandle);
  }

  private GatewayNetworkingJni() throws UnsatisfiedLinkError {
    System.loadLibrary(JNI_LIBRARY_NAME);
  }

  /**
   * Returns an instance of the class with the JNI native methods loaded, or null in case of error.
   */
  static GatewayNetworkingJni getOrCreateInstance() {
    synchronized (sInstanceLock) {
      if (sInstance == null) {
        try {
          sInstance = new GatewayNetworkingJni();
        } catch (UnsatisfiedLinkError e) {
          Log.e(TAG, "Failed to load: " + JNI_LIBRARY_NAME, e);
        }
      }
      return sInstance;
    }
  }
}
