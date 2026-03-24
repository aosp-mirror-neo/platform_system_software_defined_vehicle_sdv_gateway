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

import android.os.RemoteException;

import io.grpc.ManagedChannel;

import java.io.IOException;
import java.util.Objects;

/** Utility class for creating RPC channels from descriptors. */
public final class RpcChannels {
    private static final String TAG = "RpcChannels";

    private RpcChannels() {
        throw new UnsupportedOperationException(
                "This is a utility class and cannot be instantiated");
    }

    /**
     * Adds a {@link ChannelAvailabilityListener} that receives notifications about channel
     * availability.
     *
     * <p>The listener is invoked for any service unit that matches both the {@code serviceFullName}
     * and {@code channelName} provided in the {@code descriptor}. It will continue to receive
     * notifications until the returned {@link AutoCloseable} is closed.
     *
     * @param client the underlying SDV Gateway client.
     * @param descriptor The descriptor containing the {@code serviceFullName} and {@code
     *     channelName} to listen for.
     * @param listener The listener to be notified of channel availability.
     * @return An {@link AutoCloseable} handle to unregister the listener upon closing.
     * @throws SdvGatewayRuntimeException if the listener cannot be registered.
     * @throws NullPointerException if {@code client}, {@code descriptor}, or {@code listener} is
     *     null.
     * @throws IllegalArgumentException if the {@code serviceFullName} in the descriptor is not a
     *     fully-qualified name.
     */
    public static AutoCloseable addChannelAvailabilityListener(
            SdvGatewayClient client,
            RpcChannelDescriptor descriptor,
            ChannelAvailabilityListener listener)
            throws SdvGatewayRuntimeException {
        Objects.requireNonNull(client, "client cannot be null");
        Objects.requireNonNull(descriptor, "descriptor cannot be null");
        Objects.requireNonNull(listener, "listener cannot be null");
        return addChannelAvailabilityListener(
                new SdvGatewayClientAdapter(client), descriptor, listener);
    }

    /**
     * Adds a {@link ChannelAvailabilityListener} that receives notifications about channel
     * availability.
     *
     * <p>This method is not public to allow for unit testing with a fake {@link SdvComms}.
     *
     * @param sdvComms the underlying SDV communications interface.
     * @param descriptor The descriptor containing the {@code serviceFullName} and {@code
     *     channelName} to listen for.
     * @param listener The listener to be notified of channel availability.
     * @return An {@link AutoCloseable} handle to unregister the listener upon closing.
     * @throws SdvGatewayRuntimeException if the listener cannot be registered.
     * @throws IllegalArgumentException if the {@code serviceFullName} in the descriptor is not a
     *     fully-qualified name.
     */
    static AutoCloseable addChannelAvailabilityListener(
            SdvComms sdvComms,
            RpcChannelDescriptor descriptor,
            ChannelAvailabilityListener listener)
            throws SdvGatewayRuntimeException {
        UnitType unitType = UnitType.fromFullyQualifiedName(descriptor.getServiceFullName());
        String channelName = descriptor.getChannelName();

        // TODO b/495347964: Handle cases where multiple servers with the same unitType and
        // channelName exist.
        // Currently, if one server becomes unavailable while another is still available,
        // the listener will incorrectly receive an UNAVAILABLE event.
        ServiceUnitChangeListener wrappingListener =
                (eventType, serviceUnitDefinition) -> {
                    if (channelName.equals(
                            serviceUnitDefinition.serviceUnitIdentifier.serviceUnitName)) {
                        int event =
                                eventType == ServiceUnitChangeEventType.Registered
                                        ? ChannelAvailabilityListener.AVAILABLE
                                        : ChannelAvailabilityListener.UNAVAILABLE;
                        listener.onChannelAvailabilityChanged(
                                serviceUnitDefinition.serviceUnitIdentifier.serviceUnitName, event);
                    }
                };

        return sdvComms.addListenerForServiceUnitChangeByType(unitType, wrappingListener);
    }

    /**
     * Creates a ManagedChannel connecting based on the {@code descriptor}.
     *
     * @param client the underlying SDV Gateway client.
     * @param descriptor defines the routing configurations.
     * @return a channel connected according to the {@code descriptor}.
     * @throws IllegalArgumentException if the descriptor's serviceFullName is not fully-qualified.
     * @throws SdvGatewayRuntimeException if an SDV Gateway-specific error occurs.
     * @throws NullPointerException if {@code client} or {@code descriptor} is null.
     */
    public static ManagedChannel createChannel(
            SdvGatewayClient client, RpcChannelDescriptor descriptor)
            throws SdvGatewayRuntimeException {
        Objects.requireNonNull(client, "client cannot be null");
        Objects.requireNonNull(descriptor, "descriptor cannot be null");
        return createChannel(new SdvGatewayClientAdapter(client), descriptor);
    }

    /**
     * Creates a ManagedChannel connecting based on the {@code descriptor}.
     *
     * <p>This method is not public to allow for unit testing with a fake {@link SdvComms}.
     *
     * @param sdvComms the underlying SDV communications interface.
     * @param descriptor defines the routing configurations.
     * @return a channel connected according to the {@code descriptor}.
     * @throws IllegalArgumentException if the descriptor's serviceFullName is not fully-qualified.
     * @throws SdvGatewayRuntimeException if an SDV Gateway-specific error occurs.
     */
    static ManagedChannel createChannel(SdvComms sdvComms, RpcChannelDescriptor descriptor)
            throws SdvGatewayRuntimeException {

        UnitType unitType = UnitType.fromFullyQualifiedName(descriptor.getServiceFullName());

        ServiceUnitDefinition unit =
                findServiceUnit(sdvComms, unitType, descriptor.getChannelName());
        if (unit == null) {
            throw new SdvGatewayRuntimeException(
                    SdvGatewayStatusCode.NOT_FOUND,
                    "Service unit not found for channel name: " + descriptor.getChannelName());
        }

        ManagedChannel rawChannel;
        try {
            rawChannel =
                    sdvComms.connectToRpcServerByName(
                            unit.serviceUnitIdentifier.fqin.sdvVmName,
                            unit.serviceUnitIdentifier.fqin.sdvPackageName,
                            unit.serviceUnitIdentifier.fqin.serviceBundleName,
                            unit.serviceUnitIdentifier.serviceUnitName);
        } catch (IOException | RemoteException e) {
            throw new SdvGatewayRuntimeException(
                    SdvGatewayStatusCode.UNAVAILABLE, "Failed to connect to RPC server", e);
        }

        return rawChannel;
    }

    private static ServiceUnitDefinition findServiceUnit(
            SdvComms sdvComms, UnitType unitType, String channelName) {
        ServiceUnitDefinition[] units = sdvComms.listServiceUnitsByType(unitType);
        if (units != null) {
            // If multiple servers match the unitType and channelName, return the first one found.
            for (ServiceUnitDefinition unit : units) {
                if (unit.serviceUnitIdentifier.serviceUnitName.equals(channelName)) {
                    return unit;
                }
            }
        }
        return null;
    }
}
