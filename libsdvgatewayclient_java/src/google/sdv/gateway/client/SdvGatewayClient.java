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

import io.grpc.BindableService;
import io.grpc.ManagedChannel;
import io.grpc.Server;

import java.io.IOException;

/**
 * SdvGatewayClient is a convenience class that wraps the Binder stubs for accessing the SDV Gateway
 * AIDL service and the in-process JNI SDV Gateway with a common interface.
 */
public final class SdvGatewayClient {
  private static final String TAG = "SdvGatewayClient";

  private final SdvGatewayClientWithOpaqueRpc<Server, BindableService, ManagedChannel> mClient;

  /**
   * Creates a convenience class that creates the stubs for interacting with the SDV Gateway
   * service.
   */
  public SdvGatewayClient() {
    // V1 clients supports only OpaqueGrpcIoFactory.
    mClient = new SdvGatewayClientWithOpaqueRpc<Server, BindableService, ManagedChannel>(new OpaqueGrpcIoFactory());

    // TODO: b/492410989 - Improve the version detection logic.
    if (!mClient.getVersion().startsWith("1.")) {
      mClient.useOpaqueRpcFactoryWithFd(new OpaqueGrpcIoWithFdFactory());
    }
  }

  /**
   * Sets a listener to receive notifications for the SDV Gateway client. Can be set before the
   * client is initialized. The listener will receive notifications only for new events that
   * occurred after the listener was set. Set to null to stop receiving notifications.
   */
  public void setClientNotificationListener(ClientNotificationListener listener) {
    mClient.setClientNotificationListener(listener);
  }

  /**
   * @return Version of the SDV Gateway as a string.
   * @throws SdvGatewayRuntimeException containing an error code and an error message in case of SDV
   *     Gateway specific failure.
   */
  public String getVersion() throws RemoteException {
    return mClient.getVersion();
  }

  /**
   * Initializes the SDV Gateway to enable bi-directional communication with remote SDV services for
   * the calling AAOS-IVI application. Creates a service identity for the calling application with
   * the provided service name and the PackageManager verified package name of the application, and
   * registers it with SDV Gateway.
   *
   * <p>If the application closes and want to re-init the SDV Gateway client again, it should use
   * the same parameters.
   *
   * @param packageName The package name of the calling application.
   * @param serviceBundleName The name of the calling application's Activity or subclass.
   * @throws SdvGatewayRuntimeException containing an error code and an error message in case of SDV
   *     Gateway specific failure.
   */
  public void initComms(String packageName, String serviceBundleName)
      throws SdvGatewayRuntimeException, RemoteException {
    mClient.initComms(packageName, serviceBundleName);
  }

  /**
   * Closes and de-initializes the SDV Gateway client.
   *
   * <p>The application should shutdown publications, subscriptions and RPC services before closing
   * the client, or the behavior is undefined. Once the service is closed, it can be re-initialized
   * by calling initComms with the same parameters.
   *
   * @throws SdvGatewayRuntimeException containing an error code and an error message in case of SDV
   *     Gateway specific failure.
   */
  public void close() throws SdvGatewayRuntimeException {
    mClient.close();
  }

  /**
   * Adds a listener that will receive registration/unregistration events for service units with the
   * specified unit type. The listener continues to receive events and a strong reference to the
   * listener is being held until {@link java.lang.AutoCloseable#close} is called on the returned
   * handle.
   *
   * <p>The listener receives events for all currently registered service units that match the unit
   * type directly after being added.
   *
   * @param unitType containing the package name, service bundle name, and unit type name for the
   *     service unit to listen for.
   * @param listener to notify when a service unit change event is available.
   * @return A handle that can be used to unregister the listener by calling close on the handle.
   * @throws SdvGatewayRuntimeException if the listener can't be registered.
   */
  public AutoCloseable addListenerForServiceUnitChangeByType(
      UnitType unitType, ServiceUnitChangeListener listener) throws SdvGatewayRuntimeException {
    return mClient.addListenerForServiceUnitChangeByType(unitType, listener);
  }

  /**
   * Adds a listener that will receive registration/unregistration events for service units with a
   * matching name. The listener continues to receive events and a strong reference to the listener
   * is being held until {@link java.lang.AutoCloseable#close} is called on the returned handle.
   *
   * <p>The listener receives events for all currently registered service units that match the
   * service unit by name directly after being added.
   *
   * @param unitNameDiscoveryArgs containing package name, service bundle name, and service unit
   *     name for the service unit to listen for.
   * @param listener to notify when a service unit change event is available.
   * @return A handle that can be used to unregister the listener by calling close on the handle.
   * @throws SdvGatewayRuntimeException if the listener can't be registered.
   */
  public AutoCloseable addListenerForServiceUnitChangeByName(
      UnitNameDiscoveryArgs unitNameDiscoveryArgs, ServiceUnitChangeListener listener)
      throws SdvGatewayRuntimeException {
    return mClient.addListenerForServiceUnitChangeByName(unitNameDiscoveryArgs, listener);
  }

  /**
   * Returns the currently registered service units that have the specified unit type.
   *
   * @param unitType set on the listed service units.
   * @return The service units that are currently registered and have the specified unit type.
   * @throws SdvGatewayRuntimeException if the fetch operation fails.
   */
  public ServiceUnitDefinition[] listServiceUnitsByType(UnitType unitType)
      throws SdvGatewayRuntimeException {
    return mClient.listServiceUnitsByType(unitType);
  }

  /**
   * Returns the currently registered service units that match the specified name.
   *
   * @param unitNameDiscoveryArgs containing package name, service bundle name, and service unit
   *     name to filter by.
   * @return The service units that are currently registered and match the specified name.
   * @throws SdvGatewayRuntimeException if the fetch operation fails.
   */
  public ServiceUnitDefinition[] listServiceUnitsByName(UnitNameDiscoveryArgs unitNameDiscoveryArgs)
      throws SdvGatewayRuntimeException {
    return mClient.listServiceUnitsByName(unitNameDiscoveryArgs);
  }

  /**
   * Creates an io.grpc.Server with a passed in server implementation, and registers this as an RPC
   * server with SDV Gateway with the provided parameters.
   *
   * @return io.grpc.Server object that is created.
   * @param serviceUnitName The service unit name for the RPC server.
   * @param unitType A structure consisting of the server package, service bundle and type name.
   * @param appMetadataValueHolder The byte array corresponding to the valueHolder of the
   *     ApplicationMetadata this RPC server will register.
   * @param appMetadataVersion The version number of the ApplicationMetadata this RPC server will
   *     register.
   * @param gRpcServerImplementation The gRPC service implementation to be added to the server.
   * @throws SdvGatewayRuntimeException containing an error code and an error message in case of SDV
   *     Gateway specific failure.
   * @throws IOException if the gRPC server can't be created or started.
   */
  public Server createRpcServer(
      String serviceUnitName,
      UnitType unitType,
      byte[] appMetadataValueHolder,
      int appMetadataVersion,
      BindableService gRpcServerImplementation)
      throws SdvGatewayRuntimeException, IOException, RemoteException {
    return mClient.createOpaqueRpcServer(
        serviceUnitName,
        unitType,
        appMetadataValueHolder,
        appMetadataVersion,
        gRpcServerImplementation);
  }

  /**
   * Unregisters a service from service discovery.
   *
   * <p>The corresponding {@link Server} should be shutten down.
   *
   * @param serviceUnitName The service unit name of a registered RPC server.
   * @throws SdvGatewayRuntimeException containing an error code and an error message in case of SDV
   *     Gateway specific failure.
   */
  public void unregisterRpcServer(String serviceUnitName) throws SdvGatewayRuntimeException {
    mClient.unregisterRpcServer(serviceUnitName);
  }

  /**
   * Connects to an RPC server using SDV Gateway with the provided parameters and returns a
   * connected io.grpc.ManagedChannel to the server.
   *
   * @return io.grpc.ManagedChannel which is created and connected to the RPC server.
   * @param sdvVmName the name of the VM where to look for the RPC server (could be left empty and a
   *     server will be searched on all VMs).
   * @param packageName the name of the server package.
   * @param serviceBundleName the name of the service bundle where the service to connect to is
   *     included.
   * @param serviceUnitName the service unit name for the RPC server to connect to.
   * @return channel A {@link Channel} that provides lifecycle management.
   * @throws SdvGatewayRuntimeException containing an error code and an error message in case of SDV
   *     Gateway specific failure.
   * @throws IOException if the RPC channel creation fails.
   */
  public ManagedChannel connectToRpcServerByName(
      String sdvVmName, String packageName, String serviceBundleName, String serviceUnitName)
      throws SdvGatewayRuntimeException, IOException, RemoteException {
    return mClient.connectToOpaqueRpcServerByName(
        sdvVmName, packageName, serviceBundleName, serviceUnitName);
  }

  /**
   * Registers a publisher service unit and creates the data tunnel publication for writing
   * messages. Messages must have the size specified in publisherUnitMetadata.
   *
   * @param serviceUnitName the service unit name of the SDV Data Tunnel publication to register.
   * @param unitType the (service/application independent) unit type of the SDV Data Tunnel
   *     publication to register.
   * @param publisherUnitMetadata the publisher version, message size in bytes, message count, and
   *     value holder .
   * @throws SdvGatewayRuntimeException containing an error code and an error message in case of SDV
   *     Gateway specific failure.
   */
  public Publisher createPublication(
      String serviceUnitName, UnitType unitType, PublisherUnitMetadata publisherUnitMetadata)
      throws SdvGatewayRuntimeException, RemoteException {
    return mClient.createPublication(serviceUnitName, unitType, publisherUnitMetadata);
  }

  /**
   * Returns true if the SDV-RPC VLAN network interface is the network of the process (also implies
   * that the device is ready for RPC APIs, see ASDVGateway_Client_isRpcAvailable).
   *
   * <p>New RPC server sockets and new RPC client socket must be created while the SDV-RPC VLAN is
   * the default network of the process.
   *
   * @throws SdvGatewayRuntimeException containing an error code and an error message in case of SDV
   *     Gateway specific failure.
   */
  public boolean isProcessBoundToSdvRpcNetworkInterface() throws SdvGatewayRuntimeException {
    return mClient.isProcessBoundToSdvRpcNetworkInterface();
  }

  /**
   * Unbinds the process from the SDV-RPC VLAN network interface.
   *
   * <p>The client library automatically binds the process to the SDV-RPC VLAN network interface.
   * Applications only need to use this API call if they must to clear the network binding of the
   * process in order to use the default network interface instead of the SDV-RPC network interface.
   * For example: if the SDV-RPC VLAN is restricted and connecting to the internet (using libraries
   * that does not give the caller control over the network interface) is only possible using the
   * default network interface (not SDV-RPC VLAN) a caller can do the steps:
   *
   * <ol>
   *   <li>Call this API to unbind SDV-RPC VLAN.
   *   <li>Open the sockets for the internet connection on the default network interface.
   *   <li>Call {@link bindProcessToSdvRpcNetworkInterface} to bind the process to SDV-RPC VLAN.
   * </ol>
   *
   * <p>After this API function has been called it's not possible to create new RPC server sockets
   * or to open any new RPC client socket's using SDV-RPC VLAN until {@link
   * bindProcessToSdvRpcNetworkInterface} is called. Internally calls
   * android_setprocnetwork(NETWORK_UNSPECIFIED). All sockets that were created prior to this API
   * call (for example RPC Server, or connections to RPC servers) remain valid and continue to use
   * the network interface from the time of their creation.
   *
   * <p>The call is successful if: the processes's network is already set to the desired value or if
   * the network was set successfully to the new value.
   *
   * @throws SdvGatewayRuntimeException containing an error code and an error message in case of SDV
   *     Gateway specific failure. Attempting to set the network to the SDV-RPC VLAN network before
   *     RPC is available results in a FAILED_PRECONDITION error status. If the underlying API call
   *     for switching the network fails and INTERNAL error status is set.
   */
  public void unbindProcessFromSdvRpcNetworkInterface() throws SdvGatewayRuntimeException {
    mClient.unbindProcessFromSdvRpcNetworkInterface();
  }

  /**
   * Binds the process to the SDV-RPC VLAN network interface.
   *
   * <p>The client library automatically binds the process to the SDV-RPC VLAN network interface.
   * Applications only need to use this API call if they have called {@link
   * unbindProcessFromSdvRpcNetworkInterface} to unbind the process's network and would like to
   * re-bind it to the SDV-RPC VLAN network interface. Internally calls android_setprocnetwork(...).
   * All sockets that were created prior to this API call (for example RPC Server, or connections to
   * RPC servers) remain valid and continue to use the network interface from the time of their
   * creation.
   *
   * <p>The call is successful if: the processes's network is already set to the desired value or if
   * the network was set successfully to the new value.
   *
   * @throws SdvGatewayRuntimeException containing an error code and an error message in case of SDV
   *     Gateway specific failure. Attempting to set the network to the SDV-RPC VLAN network before
   *     RPC is available results in a FAILED_PRECONDITION error status. If the underlying API call
   *     for switching the network fails and INTERNAL error status is set.
   */
  public void bindProcessToSdvRpcNetworkInterface() throws SdvGatewayRuntimeException {
    mClient.bindProcessToSdvRpcNetworkInterface();
  }

  /**
   * Subscribes to a Data Tunnel publication identified by name (sdvVmName, sdvPackageName,
   * serviceBundleName, serviceUnitName).
   *
   * @param sdvVmName the SDV VM instance (of the publisher) to subscribe to. Mandatory if there are
   *     multiple VM instances that contain an exact match for the sdvPackageName,
   *     serviceBundleName, and serviceUnitName. Can be set to null if the publication is available
   *     on a single VM.
   * @param sdvPackageName the SDV Package Name (of the publisher) to subscribe to.
   * @param serviceBundleName the Service Bundle Name as declared in the publisher package's
   *     manifest.
   * @param serviceUnitName the service unit name (of the publisher) to subscribe to.
   * @param notificationListener the event listener for Data Tunnel. A null notificationListener
   *     parameter disables the notifications from the agent to client, minimizing the number of
   *     wake ups of the client notification thread.
   * @throws SdvGatewayRuntimeException containing an error code and an error message in case of SDV
   *     Gateway specific failure.
   */
  public Subscription subscribeToPublicationByName(
      String sdvVmName,
      String sdvPackageName,
      String serviceBundleName,
      String serviceUnitName,
      SubscriptionNotificationListener notificationListener)
      throws SdvGatewayRuntimeException, RemoteException {
    return mClient.subscribeToPublicationByName(
        sdvVmName, sdvPackageName, serviceBundleName, serviceUnitName, notificationListener, false);
  }

  /**
   * Subscribes to a Data Tunnel publication identified by name (sdvVmName, sdvPackageName,
   * serviceBundleName, serviceUnitName).
   *
   * @param sdvVmName the SDV VM instance (of the publisher) to subscribe to. Mandatory if there are
   *     multiple VM instances that contain an exact match for the sdvPackageName,
   *     serviceBundleName, and serviceUnitName. Can be set to null if the publication is available
   *     on a single VM.
   * @param sdvPackageName the SDV Package Name (of the publisher) to subscribe to.
   * @param serviceBundleName the Service Bundle Name as declared in the publisher package's
   *     manifest.
   * @param serviceUnitName the service unit name (of the publisher) to subscribe to.
   * @param notificationListener the event listener for Data Tunnel. A null notificationListener
   *     parameter disables the notifications from the agent to client, minimizing the number of
   *     wake ups of the client notification thread.
   * @param fetchLastMessageOnSubscribe the flag that determines whether the subscriber is able to
   *     read the last message that was published to the publication before this method is called.
   * @throws SdvGatewayRuntimeException containing an error code and an error message in case of SDV
   *     Gateway specific failure.
   */
  public Subscription subscribeToPublicationByName(
      String sdvVmName,
      String sdvPackageName,
      String serviceBundleName,
      String serviceUnitName,
      SubscriptionNotificationListener notificationListener,
      boolean fetchLastMessageOnSubscribe)
      throws SdvGatewayRuntimeException {
    return mClient.subscribeToPublicationByName(
        sdvVmName,
        sdvPackageName,
        serviceBundleName,
        serviceUnitName,
        notificationListener,
        fetchLastMessageOnSubscribe);
  }
}
