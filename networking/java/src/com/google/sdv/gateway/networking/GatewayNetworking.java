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

import android.car.hardware.power.CarPowerManager;
import android.net.ConnectivityManager;
import android.net.ConnectivityManager.NetworkCallback;
import android.net.EthernetNetworkSpecifier;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.NetworkRequest;
import android.util.Log;
import java.util.concurrent.Executor;

public class GatewayNetworking {
  private static final String TAG = "SdvGatewayNetworking";
  private static final long NETWORK_UNSPECIFIED = 0;

  private final GatewayNetworkingJniInterface mJni;
  private final ConnectivityManager mConnectivityManager;
  private final CarPowerManager mCarPowerManager;
  private final Executor mExecutor;

  private final NetworkCallback mNetworkCallback =
      new NetworkCallback() {
        private long mAvailableNetHandle = NETWORK_UNSPECIFIED;

        private void setRpcNetworkHandle(long networkHandle) {
          String errorMsg = null;
          if (mJni != null) {
            try {
              mJni.setRpcNetworkHandle(networkHandle);
            } catch (Exception e) {
              errorMsg = e.getMessage();
            }
          }

          if (errorMsg != null) {
            Log.e(
                TAG,
                "Failed to set RPC networkHandle " + networkHandle + " with error: " + errorMsg);
          } else {
            Log.i(TAG, "Successfully set RPC networkHandle " + networkHandle);
          }
        }

        @Override
        public void onAvailable(Network network) {
          Log.i(TAG, "Network becomes available with handle: " + network.getNetworkHandle());
          mAvailableNetHandle = network.getNetworkHandle();
          setRpcNetworkHandle(network.getNetworkHandle());
        }

        @Override
        public void onLost(Network network) {
          Log.i(TAG, "Network " + mAvailableNetHandle + " lost");
          setRpcNetworkHandle(NETWORK_UNSPECIFIED);
        }
      };

  public GatewayNetworking(
      GatewayNetworkingJniInterface jni,
      ConnectivityManager connectivityManager,
      CarPowerManager carPowerManager,
      Executor executor) {
    mJni = jni;
    mConnectivityManager = connectivityManager;
    mCarPowerManager = carPowerManager;
    mExecutor = executor;
  }

  public void start() {
    requestPowerPolicyListener();
    requestNetworkAndSetHandleAsync();
  }

  private void requestPowerPolicyListener() {
    mCarPowerManager.setListener(
        mExecutor,
        new CarPowerManager.CarPowerStateListener() {
          @Override
          public void onStateChanged(int state) {
            if (mJni == null) {
              Log.e(TAG, "Failed to load JNI library");
              return;
            }
            Log.i(TAG, "Car power state changed: " + state);
            try {
              mJni.onCarPowerStateChanged(state);
            } catch (Exception e) {
              Log.e(TAG, "Failed to invoke nativeOnCarPowerStateChanged" + e.getMessage());
            }
          }
        });
    Log.i(TAG, "Added PowerPolicyListener for CarPowerManager");
  }

  private void requestNetworkAndSetHandleAsync() {
    if (mJni == null) {
      Log.e(TAG, "Failed to load JNI library");
      return;
    }

    if (mConnectivityManager == null) {
      Log.e(TAG, "mConnectivityManager is null");
      return;
    }

    String networkInterfaceName = null;
    try {
      networkInterfaceName = mJni.getRpcNetworkInterfaceName();
    } catch (Exception e) {
      Log.e(TAG, "Failed to get RPC network interface name with error: " + e.getMessage());
    }
    if (networkInterfaceName == null) {
      Log.e(TAG, "Received null RPC network interface name from JNI call");
      return;
    }

    NetworkRequest.Builder request = new NetworkRequest.Builder().clearCapabilities();

    if (networkInterfaceName.startsWith("wlan")) {
      // This will request any WIFI network since it does not appear to be possible to
      // set the WIFI interface name.
      request.addTransportType(NetworkCapabilities.TRANSPORT_WIFI);
    } else {
      request
          .addTransportType(NetworkCapabilities.TRANSPORT_ETHERNET)
          .setNetworkSpecifier(new EthernetNetworkSpecifier(networkInterfaceName));
    }

    Log.i(TAG, "requestNetwork for " + networkInterfaceName);
    try {
      mConnectivityManager.requestNetwork(request.build(), mNetworkCallback);
    } catch (Exception e) {
      Log.e(TAG, "requestNetwork failed", e);
    }
  }
}
