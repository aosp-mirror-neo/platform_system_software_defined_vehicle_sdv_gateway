// Copyright 2025 Google LLC
package google.sdv.gateway.client;

/** ServiceUnitIdentifier uniquely identifies a registered service unit. */
public class ServiceUnitIdentifier {
  /** Fully Qualified Instance Name of a registered Service Bundle instance. */
  public final ServiceFqin fqin;

  /** The name of the RPC server or Data Tunnel publisher service unit. */
  public final String serviceUnitName;

  ServiceUnitIdentifier(JniServiceUnitIdentifier sui) {
    this.fqin = new ServiceFqin(sui.serviceBundleIdentifier);
    this.serviceUnitName = sui.serviceUnitName;
  }

  @Override
  public String toString() {
    return String.format("fqin: {%s}, serviceUnitName: %s", fqin, serviceUnitName);
  }
}
