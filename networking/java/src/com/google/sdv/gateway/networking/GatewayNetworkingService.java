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

import android.app.Service;
import android.car.Car;
import android.car.hardware.power.CarPowerManager;
import android.content.Intent;
import android.net.ConnectivityManager;
import android.os.IBinder;
import java.util.concurrent.Executors;

public class GatewayNetworkingService extends Service {
  private static final String TAG = "SdvGatewayNetworking";

  private GatewayNetworking mGatewayNetworking;

  @Override
  public void onCreate() {
    super.onCreate();

    var jni = GatewayNetworkingJni.getOrCreateInstance();
    var connectivityManager = getSystemService(ConnectivityManager.class);
    var car = Car.createCar(this);
    var carPowerManager = (CarPowerManager) car.getCarManager(CarPowerManager.class);
    var executor = Executors.newFixedThreadPool(/* nThreads= */ 1);

    mGatewayNetworking = new GatewayNetworking(jni, connectivityManager, carPowerManager, executor);
    mGatewayNetworking.start();
  }

  @Override
  public IBinder onBind(Intent intent) {
    return null;
  }
}
