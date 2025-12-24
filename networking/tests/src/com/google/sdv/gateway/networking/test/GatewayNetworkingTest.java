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

package com.google.sdv.gateway.networking.test;

import static com.google.common.truth.Truth.assertThat;
import static org.mockito.Mockito.any;
import static org.mockito.Mockito.doThrow;
import static org.mockito.Mockito.mock;
import static org.mockito.Mockito.times;
import static org.mockito.Mockito.verify;
import static org.mockito.Mockito.when;

import android.car.hardware.power.CarPowerManager;
import android.content.Context;
import android.net.ConnectivityManager;
import android.net.ConnectivityManager.NetworkCallback;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.NetworkRequest;
import androidx.test.core.app.ApplicationProvider;
import androidx.test.runner.AndroidJUnit4;
import com.google.sdv.gateway.networking.GatewayNetworking;
import com.google.sdv.gateway.networking.GatewayNetworkingJniInterface;
import java.util.concurrent.Executors;
import org.junit.Before;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.mockito.ArgumentCaptor;

@RunWith(AndroidJUnit4.class)
public class GatewayNetworkingTest {
  private ConnectivityManager mMockConnectivityManager = mock(ConnectivityManager.class);
  private GatewayNetworkingJniInterface mGatewayNetworkingJni =
      mock(GatewayNetworkingJniInterface.class);
  private CarPowerManager mMockCarPowerManager = mock(CarPowerManager.class);
  private GatewayNetworking mGatewayNetworking;

  @Before
  public void setUp() {
    // Note: This should be replaced by fake executor when testing async behavior.
    // For current implementation of GatewayNetworkingService, the executor is only used for Android
    // stack running callbacks. As no real Android API is invoked in this unit test, a real executor
    // should be fine here.
    var executor = Executors.newFixedThreadPool(/* nThreads= */ 1);
    mGatewayNetworking =
        new GatewayNetworking(
            mGatewayNetworkingJni, mMockConnectivityManager, mMockCarPowerManager, executor);
  }

  @Test
  public void start_failedToGetRpcNetworkInterface_noCrash() throws Exception {
    when(mGatewayNetworkingJni.getRpcNetworkInterfaceName()).thenReturn(null);

    mGatewayNetworking.start();
  }

  @Test
  public void start_exceptionWhenGettingRpcNetworkInterface_noCrash() throws Exception {
    when(mGatewayNetworkingJni.getRpcNetworkInterfaceName())
        .thenThrow(new Exception("Random exception"));

    mGatewayNetworking.start();
  }

  @Test
  public void start_getEthernetInterfaceName_requestsEthernet() throws Exception {
    var networkCallbackCaptor = ArgumentCaptor.forClass(NetworkCallback.class);
    var networkRequestCaptor = ArgumentCaptor.forClass(NetworkRequest.class);
    when(mGatewayNetworkingJni.getRpcNetworkInterfaceName()).thenReturn("sdv_rpc");

    mGatewayNetworking.start();

    verify(mMockConnectivityManager, times(1))
        .requestNetwork(networkRequestCaptor.capture(), networkCallbackCaptor.capture());
    assertThat(networkRequestCaptor.getValue().hasTransport(NetworkCapabilities.TRANSPORT_ETHERNET))
        .isTrue();
  }

  @Test
  public void start_getWlanInterfaceName_requestsWifiNetwork() throws Exception {
    var networkCallbackCaptor = ArgumentCaptor.forClass(NetworkCallback.class);
    var networkRequestCaptor = ArgumentCaptor.forClass(NetworkRequest.class);
    when(mGatewayNetworkingJni.getRpcNetworkInterfaceName()).thenReturn("wlan0");

    mGatewayNetworking.start();

    verify(mMockConnectivityManager, times(1))
        .requestNetwork(networkRequestCaptor.capture(), networkCallbackCaptor.capture());
    assertThat(networkRequestCaptor.getValue().hasTransport(NetworkCapabilities.TRANSPORT_WIFI))
        .isTrue();
  }

  @Test
  public void start_handlesNetworkCallback() throws Exception {
    var networkCallbackCaptor = ArgumentCaptor.forClass(NetworkCallback.class);
    // 0xcafed00dL = HANDLE_MAGIC
    var fakeNetwork = Network.fromNetworkHandle(0x42_cafed00dL);

    when(mGatewayNetworkingJni.getRpcNetworkInterfaceName()).thenReturn("sdv_rpc");
    mGatewayNetworking.start();
    verify(mMockConnectivityManager, times(1))
        .requestNetwork(any(), networkCallbackCaptor.capture());
    networkCallbackCaptor.getValue().onAvailable(fakeNetwork);

    verify(mGatewayNetworkingJni, times(1)).setRpcNetworkHandle(0x42_cafed00dL);
  }

  @Test
  public void start_failedToSetRpcNetworkHandle_noCrash() throws Exception {
    var networkCallbackCaptor = ArgumentCaptor.forClass(NetworkCallback.class);
    // 0xcafed00dL = HANDLE_MAGIC
    var fakeNetwork = Network.fromNetworkHandle(0x42_cafed00dL);

    when(mGatewayNetworkingJni.getRpcNetworkInterfaceName()).thenReturn("sdv_rpc");
    mGatewayNetworking.start();
    verify(mMockConnectivityManager, times(1))
        .requestNetwork(any(), networkCallbackCaptor.capture());
    doThrow(new Exception("Random exception"))
        .when(mGatewayNetworkingJni)
        .setRpcNetworkHandle(0x42_cafed00dL);
    networkCallbackCaptor.getValue().onAvailable(fakeNetwork);
  }

  @Test
  public void start_forwardsPowerState() throws Exception {
    var powerStateListenerCaptor =
        ArgumentCaptor.forClass(CarPowerManager.CarPowerStateListener.class);

    mGatewayNetworking.start();
    verify(mMockCarPowerManager, times(1)).setListener(any(), powerStateListenerCaptor.capture());
    powerStateListenerCaptor.getValue().onStateChanged(CarPowerManager.STATE_SUSPEND_ENTER);

    verify(mGatewayNetworkingJni, times(1))
        .onCarPowerStateChanged(CarPowerManager.STATE_SUSPEND_ENTER);
  }

  @Test
  public void start_failedToPassPowerState_noCrash() throws Exception {
    var powerStateListenerCaptor =
        ArgumentCaptor.forClass(CarPowerManager.CarPowerStateListener.class);

    mGatewayNetworking.start();
    verify(mMockCarPowerManager, times(1)).setListener(any(), powerStateListenerCaptor.capture());
    doThrow(new Exception("Random exception"))
        .when(mGatewayNetworkingJni)
        .onCarPowerStateChanged(CarPowerManager.STATE_SUSPEND_ENTER);
    powerStateListenerCaptor.getValue().onStateChanged(CarPowerManager.STATE_SUSPEND_ENTER);
  }
}
