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

import static com.google.common.truth.Truth.assertThat;

import static org.mockito.ArgumentMatchers.any;
import static org.mockito.ArgumentMatchers.eq;
import static org.mockito.Mockito.inOrder;
import static org.mockito.Mockito.mock;
import static org.mockito.Mockito.verify;
import static org.mockito.Mockito.when;

import androidx.test.runner.AndroidJUnit4;

import com.android.sdv.sdvgrpclibrary.SunroofGrpc;

import io.grpc.ManagedChannel;

import org.junit.Test;
import org.junit.runner.RunWith;
import org.mockito.ArgumentCaptor;
import org.mockito.InOrder;

@RunWith(AndroidJUnit4.class)
public class RpcChannelsTest {
    @Test
    public void createChannel_createsRpcChannelFromDescriptor() throws Exception {
        // Set up a ServiceUnitDefinition to be returned when listing available service units,
        // configure mockComms to return it, and provide a mockChannel when connecting.
        ServiceUnitDefinition mockUnit =
                new ServiceUnitDefinition.Builder()
                        .setServiceUnitIdentifier(
                                new ServiceUnitIdentifier(
                                        new ServiceFqin.Builder()
                                                .setSdvVmName("vm")
                                                .setSdvPackageName("com.android.sdv.sdvgrpclibrary")
                                                .setServiceBundleName("bundle")
                                                .setServiceInstanceName("inst")
                                                .build(),
                                        "my-channel"))
                        .setUnitType(UnitType.fromFullyQualifiedName(SunroofGrpc.SERVICE_NAME))
                        .setRpcServerUnitMetadata(new RpcServerUnitMetadata(1, new byte[0]))
                        .build();

        SdvComms mockComms = mock(SdvComms.class);
        when(mockComms.listServiceUnitsByType(any()))
                .thenReturn(new ServiceUnitDefinition[] {mockUnit});

        ManagedChannel mockChannel = mock(ManagedChannel.class);
        when(mockComms.connectToRpcServerByName(any(), any(), any(), any()))
                .thenReturn(mockChannel);

        // Create the RPC channel using the mock SdvComms and the provided descriptor.
        RpcChannelDescriptor descriptor =
                new RpcChannelDescriptor.Builder()
                        .setChannelName("my-channel")
                        .setServiceFullName(SunroofGrpc.SERVICE_NAME)
                        .build();
        ManagedChannel channel = RpcChannels.createChannel(mockComms, descriptor);

        // Verify that the exact mocked channel is returned and that the connection
        // was requested using the arguments extracted from the matching ServiceUnitDefinition.
        assertThat(channel).isNotNull();
        assertThat(channel).isSameInstanceAs(mockChannel);

        // Verify the correct sequence: listing service units must happen before connecting,
        // and both methods must be called with the expected parsed parameters.
        InOrder inOrder = inOrder(mockComms);
        inOrder.verify(mockComms)
                .listServiceUnitsByType(UnitType.fromFullyQualifiedName(SunroofGrpc.SERVICE_NAME));
        inOrder.verify(mockComms)
                .connectToRpcServerByName(
                        "vm", "com.android.sdv.sdvgrpclibrary", "bundle", "my-channel");
    }

    @Test
    public void addChannelAvailabilityListener_registersListener() throws Exception {
        // Set up mock SdvComms and a listener to be registered.
        SdvComms mockComms = mock(SdvComms.class);
        ChannelAvailabilityListener mockListener = mock(ChannelAvailabilityListener.class);

        RpcChannelDescriptor descriptor =
                new RpcChannelDescriptor.Builder()
                        .setChannelName("my-channel")
                        .setServiceFullName(SunroofGrpc.SERVICE_NAME)
                        .build();

        // Register the listener using the descriptor.
        RpcChannels.addChannelAvailabilityListener(mockComms, descriptor, mockListener);

        // Verify that the listener was registered with SdvComms for the correct UnitType.
        verify(mockComms)
                .addListenerForServiceUnitChangeByType(
                        eq(UnitType.fromFullyQualifiedName(SunroofGrpc.SERVICE_NAME)), any());
    }

    @Test
    public void addChannelAvailabilityListener_onRegistered_invokesListenerAvailable()
            throws Exception {
        // Set up mock SdvComms and register a listener, capturing the internal change listener.
        SdvComms mockComms = mock(SdvComms.class);
        ChannelAvailabilityListener mockListener = mock(ChannelAvailabilityListener.class);

        RpcChannelDescriptor descriptor =
                new RpcChannelDescriptor.Builder()
                        .setChannelName("my-channel")
                        .setServiceFullName(SunroofGrpc.SERVICE_NAME)
                        .build();

        RpcChannels.addChannelAvailabilityListener(mockComms, descriptor, mockListener);

        ArgumentCaptor<ServiceUnitChangeListener> captor =
                ArgumentCaptor.forClass(ServiceUnitChangeListener.class);
        verify(mockComms).addListenerForServiceUnitChangeByType(any(), captor.capture());

        ServiceUnitDefinition mockUnit = createMockServiceUnitDefinition();

        // Trigger a 'Registered' event for the matching service unit.
        captor.getValue().onServiceUnitChanged(ServiceUnitChangeEventType.Registered, mockUnit);

        // Verify that the external listener is notified that the channel is AVAILABLE.
        verify(mockListener)
                .onChannelAvailabilityChanged("my-channel", ChannelAvailabilityListener.AVAILABLE);
    }

    @Test
    public void addChannelAvailabilityListener_onUnregistered_invokesListenerUnavailable()
            throws Exception {
        // Set up mock SdvComms and register a listener, capturing the internal change listener.
        SdvComms mockComms = mock(SdvComms.class);
        ChannelAvailabilityListener mockListener = mock(ChannelAvailabilityListener.class);

        RpcChannelDescriptor descriptor =
                new RpcChannelDescriptor.Builder()
                        .setChannelName("my-channel")
                        .setServiceFullName(SunroofGrpc.SERVICE_NAME)
                        .build();

        RpcChannels.addChannelAvailabilityListener(mockComms, descriptor, mockListener);

        ArgumentCaptor<ServiceUnitChangeListener> captor =
                ArgumentCaptor.forClass(ServiceUnitChangeListener.class);
        verify(mockComms).addListenerForServiceUnitChangeByType(any(), captor.capture());

        ServiceUnitDefinition mockUnit = createMockServiceUnitDefinition();

        // Trigger an 'Unregistered' event for the matching service unit.
        captor.getValue().onServiceUnitChanged(ServiceUnitChangeEventType.Unregistered, mockUnit);

        // Verify that the external listener is notified that the channel is UNAVAILABLE.
        verify(mockListener)
                .onChannelAvailabilityChanged(
                        "my-channel", ChannelAvailabilityListener.UNAVAILABLE);
    }

    @Test
    public void addChannelAvailabilityListener_onClose_unregistersListener() throws Exception {
        // Set up mock SdvComms to return a handle when a listener is registered.
        SdvComms mockComms = mock(SdvComms.class);
        ChannelAvailabilityListener mockListener = mock(ChannelAvailabilityListener.class);
        AutoCloseable mockHandle = mock(AutoCloseable.class);
        when(mockComms.addListenerForServiceUnitChangeByType(any(), any())).thenReturn(mockHandle);

        RpcChannelDescriptor descriptor =
                new RpcChannelDescriptor.Builder()
                        .setChannelName("my-channel")
                        .setServiceFullName(SunroofGrpc.SERVICE_NAME)
                        .build();

        AutoCloseable handle =
                RpcChannels.addChannelAvailabilityListener(mockComms, descriptor, mockListener);

        // Close the handle returned by addChannelAvailabilityListener.
        handle.close();

        // Verify that the internal SdvComms handle was closed to unregister the listener.
        verify(mockHandle).close();
    }

    /** Helper method to create a mock ServiceUnitDefinition for testing. */
    private ServiceUnitDefinition createMockServiceUnitDefinition() {
        return new ServiceUnitDefinition.Builder()
                .setServiceUnitIdentifier(
                        new ServiceUnitIdentifier(
                                new ServiceFqin.Builder()
                                        .setSdvVmName("vm")
                                        .setSdvPackageName("com.android.sdv.sdvgrpclibrary")
                                        .setServiceBundleName("bundle")
                                        .setServiceInstanceName("inst")
                                        .build(),
                                "my-channel"))
                .setUnitType(UnitType.fromFullyQualifiedName(SunroofGrpc.SERVICE_NAME))
                .setRpcServerUnitMetadata(new RpcServerUnitMetadata(1, new byte[0]))
                .build();
    }
}
