// Copyright 2025 Google LLC
package google.sdv.gateway.client;

/** ServiceUnitDefinition contains the information known about a service unit at registration. */
public class ServiceUnitDefinition {
  /** Identifies the RPC server or Data Tunnel publisher service unit. Mandatory. */
  public final ServiceUnitIdentifier serviceUnitIdentifier;

  /** The unit type of the service unit. Mandatory. */
  public final UnitType unitType;

  /**
   * Metadata specific to RPC servers including the value holder application metadata. Null if the
   * service unit is a Data Tunnel publisher.
   */
  public final RpcServerUnitMetadata rpcServerUnitMetadata;

  /**
   * Metadata specific to Data Tunnel publishers including the value holder application metadata.
   * Null if the service unit is a RPC server.
   */
  public final PublisherUnitMetadata publisherUnitMetadata;

  ServiceUnitDefinition(JniServiceUnitDefinition sud) {
    this.serviceUnitIdentifier = new ServiceUnitIdentifier(sud.identifier);
    this.unitType = new UnitType(sud.unitType);
    if (sud.rpcServerUnitMetadata != null) {
      this.rpcServerUnitMetadata =
          new RpcServerUnitMetadata(
              sud.rpcServerUnitMetadata.metadataVersion,
              sud.rpcServerUnitMetadata.metadataValueHolder);
      this.publisherUnitMetadata = null;
    } else if (sud.publisherUnitMetadata != null) {
      this.publisherUnitMetadata =
          new PublisherUnitMetadata(
              sud.publisherUnitMetadata.metadataVersion,
              sud.publisherUnitMetadata.messageSizeBytes,
              sud.publisherUnitMetadata.messageCount,
              sud.publisherUnitMetadata.metadataValueHolder);
      this.rpcServerUnitMetadata = null;
    } else {
      throw new SdvGatewayRuntimeException(
          SdvGatewayStatusCode.INTERNAL, "Either RPC server or publisher metadata must be present");
    }
  }

  @Override
  public String toString() {
    StringBuilder sb = new StringBuilder();
    sb.append("serviceUnitIdentifier: {");
    sb.append(serviceUnitIdentifier);
    sb.append("}, unitType: {");
    sb.append(unitType);
    if (rpcServerUnitMetadata != null) {
      sb.append(", rpcServerUnitMetadata: {");
      sb.append(rpcServerUnitMetadata);
      sb.append("}");
    }
    if (publisherUnitMetadata != null) {
      sb.append(", publisherUnitMetadata: {");
      sb.append(publisherUnitMetadata);
      sb.append("}");
    }
    return sb.toString();
  }
}
