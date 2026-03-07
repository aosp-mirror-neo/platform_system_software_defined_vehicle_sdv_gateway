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

/** Metadata about a RPC Server unit registered with Service Discovery. */
public final class RpcServerUnitMetadata {
  public final int version;

  /** The value holder property for the RPC server. */
  public final byte[] valueHolder;

  /**
   * Creates RPC Server unit metadata.
   *
   * @param version of the RPC Server service unit.
   * @param valueHolder a metadata byte array for the RPC Server service that can be read by
   *     clients.
   */
  public RpcServerUnitMetadata(int version, byte[] valueHolder) {
    this.version = version;
    this.valueHolder = valueHolder;
  }

  @Override
  public String toString() {
    StringBuilder sb = new StringBuilder();
    sb.append("version: ");
    sb.append(version);
    sb.append(", valueHolder: ");
    if (valueHolder == null) {
      sb.append("null");
    } else {
      for (byte b : valueHolder) {
        sb.append(String.format("%02X ", b));
      }
    }
    return sb.toString();
  }
}
