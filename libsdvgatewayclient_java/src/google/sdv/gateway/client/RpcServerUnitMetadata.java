// Copyright 2025 Google LLC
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
  RpcServerUnitMetadata(int version, byte[] valueHolder) {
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
