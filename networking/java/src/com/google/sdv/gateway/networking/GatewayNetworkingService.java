// Copyright 2025 Google LLC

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
