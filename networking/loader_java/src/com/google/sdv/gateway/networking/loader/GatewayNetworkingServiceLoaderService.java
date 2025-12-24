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
