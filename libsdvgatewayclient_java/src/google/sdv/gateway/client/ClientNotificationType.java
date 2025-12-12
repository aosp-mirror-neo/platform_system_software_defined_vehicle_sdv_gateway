// Copyright 2025 Google LLC
package google.sdv.gateway.client;

/** The type of notification surfaced by the client. */
public enum ClientNotificationType {
  /**
   * Client has disconnected from Data Tunnel agent. No more Data Tunnel notifications will be
   * received after this point.
   */
  DataTunnelDisconnected,
  /**
   * The state of the RPC availability has changed. Only triggered if there was a transition of the
   * availability state after the event listener for this notification was registered. Use
   * SdvGatewayClient.isProcessBoundToSdvRpcNetworkInterface() to determine if the RPC network is
   * available and the process is bound to the RPC network interface.
   */
  RpcAvailabilityChanged,
}
