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
