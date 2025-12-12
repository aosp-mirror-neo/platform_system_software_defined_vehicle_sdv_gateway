// Copyright 2025 Google LLC

package com.google.sdv.gateway.networking;

/**
 * GatewayNetworkingJniInterface defines JNI methods for interacting with the SDV Gateway's
 * IPrivilegedGatewayNetworking AIDL API and enables testing without linking real JNI library.
 */
public interface GatewayNetworkingJniInterface {
  String getRpcNetworkInterfaceName() throws Exception;
  void setRpcNetworkHandle(long networkHandle) throws Exception;
  void onCarPowerStateChanged(int networkHandle) throws Exception;
}
