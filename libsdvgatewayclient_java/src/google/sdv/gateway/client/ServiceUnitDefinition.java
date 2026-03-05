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

import java.util.Objects;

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

  /**
   * Builder for {@link ServiceUnitDefinition}.
   */
  public static final class Builder {
    private ServiceUnitIdentifier serviceUnitIdentifier;
    private UnitType unitType;
    private RpcServerUnitMetadata rpcServerUnitMetadata;
    private PublisherUnitMetadata publisherUnitMetadata;

    /** Default constructor. */
    public Builder() {}

    /**
     * Sets the service unit identifier.
     *
     * @param serviceUnitIdentifier Identifies the RPC server or Data Tunnel publisher service unit.
     * @return This builder instance.
     */
    public Builder setServiceUnitIdentifier(ServiceUnitIdentifier serviceUnitIdentifier) {
      this.serviceUnitIdentifier = Objects.requireNonNull(serviceUnitIdentifier);
      return this;
    }

    /**
     * Sets the unit type.
     *
     * @param unitType The unit type of the service unit.
     * @return This builder instance.
     */
    public Builder setUnitType(UnitType unitType) {
      this.unitType = Objects.requireNonNull(unitType);
      return this;
    }

    /**
     * Sets the RPC server unit metadata.
     *
     * @param rpcServerUnitMetadata Metadata specific to RPC servers.
     * @return This builder instance.
     */
    public Builder setRpcServerUnitMetadata(RpcServerUnitMetadata rpcServerUnitMetadata) {
      this.rpcServerUnitMetadata = rpcServerUnitMetadata;
      return this;
    }

    /**
     * Sets the publisher unit metadata.
     *
     * @param publisherUnitMetadata Metadata specific to Data Tunnel publishers.
     * @return This builder instance.
     */
    public Builder setPublisherUnitMetadata(PublisherUnitMetadata publisherUnitMetadata) {
      this.publisherUnitMetadata = publisherUnitMetadata;
      return this;
    }

    /**
     * Builds and returns a {@link ServiceUnitDefinition} instance.
     *
     * @return A new {@link ServiceUnitDefinition} instance.
     * @throws IllegalStateException if {@code serviceUnitIdentifier} or {@code unitType} is null,
     *     or if both or neither of {@code rpcServerUnitMetadata} and
     *     {@code publisherUnitMetadata} are set.
     */
    public ServiceUnitDefinition build() {
      if (serviceUnitIdentifier == null) {
        throw new IllegalStateException("serviceUnitIdentifier must be set");
      }
      if (unitType == null) {
        throw new IllegalStateException("unitType must be set");
      }

      boolean hasRpc = rpcServerUnitMetadata != null;
      boolean hasPublisher = publisherUnitMetadata != null;

      if (hasRpc == hasPublisher) {
        throw new IllegalStateException(
            "Exactly one of rpcServerUnitMetadata or publisherUnitMetadata must be set");
      }

      return new ServiceUnitDefinition(
          serviceUnitIdentifier, unitType, rpcServerUnitMetadata, publisherUnitMetadata);
    }
  }

  ServiceUnitDefinition(
      ServiceUnitIdentifier serviceUnitIdentifier,
      UnitType unitType,
      RpcServerUnitMetadata rpcServerUnitMetadata,
      PublisherUnitMetadata publisherUnitMetadata) {
    this.serviceUnitIdentifier = serviceUnitIdentifier;
    this.unitType = unitType;
    this.rpcServerUnitMetadata = rpcServerUnitMetadata;
    this.publisherUnitMetadata = publisherUnitMetadata;
  }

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
              sud.publisherUnitMetadata.metadataValueHolder,
              sud.publisherUnitMetadata.topicName);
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
