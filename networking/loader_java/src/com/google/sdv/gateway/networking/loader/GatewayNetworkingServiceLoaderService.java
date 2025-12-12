// Copyright 2025 Google LLC
package com.google.sdv.gateway.networking.loader;

import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.os.UserHandle;
import android.util.Log;
import com.android.server.SystemService;

/**
 * GatewayNetworkingServiceLoaderService is a minimal service used to bring up SdvGatewayNetworking
 * before BOOT_COMPLETED.
 */
public class GatewayNetworkingServiceLoaderService extends SystemService {
  private static final String TAG = "GatewayNetworkingServiceLoaderService";

  public GatewayNetworkingServiceLoaderService(Context context) {
    super(context);
  }

  @Override
  public void onStart() {
    Log.i(TAG, "Starting SDV Gateway Networking Service");

    tryStartService();
  }

  void tryStartService() {
    Intent intent = new Intent();
    intent.setComponent(
        new ComponentName(
            "com.google.sdv.gateway.networking",
            "com.google.sdv.gateway.networking.GatewayNetworkingService"));

    getContext().startServiceAsUser(intent, UserHandle.SYSTEM);
  }
}
