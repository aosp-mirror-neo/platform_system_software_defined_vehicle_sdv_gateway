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

import android.os.ParcelFileDescriptor;
import android.util.Log;
import java.io.ByteArrayInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.atomic.AtomicLong;
import javax.net.ssl.X509TrustManager;

/**
 * SdvGatewayClientWithOpaqueRpc is a convenience class that wraps the Binder stubs for accessing
 * the SDV Gateway AIDL service and the in-process JNI SDV Gateway with a common interface.
 */
public final class SdvGatewayClientWithOpaqueRpc<TServer, TServerService, TClient> {
  private static final String TAG = "SdvGatewayClient";

  /** Holds a RPC server and its listening port. */
  public static class OpaqueRpcServer<TServer> {
    public TServer server;
    public int listeningPort;
  }

  public static class OpaqueCredentialsParams {
    public X509TrustManager trustManager;
    public InputStream certChain;
    public InputStream privateKey;
    public String subjectAlternativeName;
  }

  public static interface OpaqueRpcFactory<TServer, TServerService, TClient> {
    void setFqin(String fqin) throws SdvGatewayRuntimeException;

    void checkRpcConnectPreconditions() throws SdvGatewayRuntimeException;

    OpaqueRpcServer<TServer> createOpaqueRpcServer(
        TServerService rpcServerImplementation,
        OpaqueCredentialsParams serverCredentialsParams,
        String serviceUnitName)
        throws SdvGatewayRuntimeException, IOException;

    TClient createOpaqueRpcClientChannel(
        String host, int listeningPort, OpaqueCredentialsParams params)
        throws SdvGatewayRuntimeException, IOException;
  }

  public static interface OpaqueRpcFactoryWithFd<TServer, TServerService, TClient> {
    void setFqin(String fqin) throws SdvGatewayRuntimeException;

    void checkRpcConnectPreconditions() throws SdvGatewayRuntimeException;

    OpaqueRpcServer<TServer> createOpaqueRpcServer(
        ParcelFileDescriptor serverSocketPFD,
        TServerService rpcServerImplementation,
        OpaqueCredentialsParams serverCredentialsParams,
        String serviceUnitName)
        throws SdvGatewayRuntimeException, IOException;

    TClient createOpaqueRpcClientChannel(
        ParcelFileDescriptor clientSocketPFD, OpaqueCredentialsParams params)
        throws SdvGatewayRuntimeException, IOException;
  }

  private OpaqueRpcFactoryWithFd<TServer, TServerService, TClient> mOpaqueRpcFactoryWithFd = null;
  private final OpaqueRpcFactory<TServer, TServerService, TClient> mOpaqueRpcFactory;
  private final JniClient mJniClient;
  private final AtomicLong mNextListenerId = new AtomicLong(1);

  /** Creates a client for interacting with the SDV Gateway service. */
  public SdvGatewayClientWithOpaqueRpc(
      OpaqueRpcFactory<TServer, TServerService, TClient> opaqueRpcFactory) {
    mOpaqueRpcFactory = opaqueRpcFactory;
    mJniClient = new JniClient();
  }

  /**
   * Set a FD based RPC factory that has a higher priority compared to the default one.
   */
  public void useOpaqueRpcFactoryWithFd(
      OpaqueRpcFactoryWithFd<TServer, TServerService, TClient> opaqueRpcFactoryWithFd) {
    if (opaqueRpcFactoryWithFd == null) {
      throw new IllegalArgumentException("opaqueRpcFactoryWithFd is null");
    }
    mOpaqueRpcFactoryWithFd = opaqueRpcFactoryWithFd;
  }

  /** See {@link SdvGatewayClient} for documentation. */
  public void setClientNotificationListener(ClientNotificationListener listener) {
    mJniClient.setClientNotificationListener(listener);
  }

  /** See {@link SdvGatewayClient} for documentation. */
  public String getVersion() {
    return "2.0";
  }

  /** See {@link SdvGatewayClient} for documentation. */
  public void initComms(String packageName, String serviceBundleName)
      throws SdvGatewayRuntimeException {
    if (mOpaqueRpcFactoryWithFd != null) {
      mOpaqueRpcFactoryWithFd.setFqin(null);
    } else if (mOpaqueRpcFactory != null) {
      mOpaqueRpcFactory.setFqin(null);
    }

    JniServiceBundleIdentifier initCommsParams = new JniServiceBundleIdentifier();
    initCommsParams.packageName = packageName;
    initCommsParams.serviceBundleName = serviceBundleName;
    mJniClient.nativeInitComms(initCommsParams);

    String fqin = mJniClient.nativeGetOwnServiceFqinAsString();
    if (mOpaqueRpcFactoryWithFd != null) {
      mOpaqueRpcFactoryWithFd.setFqin(fqin);
    } else if (mOpaqueRpcFactory != null) {
      mOpaqueRpcFactory.setFqin(fqin);
    }
  }

  /** See {@link SdvGatewayClient} for documentation. */
  public void close() throws SdvGatewayRuntimeException {
    mJniClient.nativeClose();
  }

  /** See {@link SdvGatewayClient} for documentation. */
  public AutoCloseable addListenerForServiceUnitChangeByType(
      UnitType unitType, ServiceUnitChangeListener listener) throws SdvGatewayRuntimeException {
    final long listenerId = mNextListenerId.getAndIncrement();
    mJniClient.setServiceUnitChangeListener(listenerId, listener);
    try {
      final long handle =
          mJniClient.nativeRegisterListenerForServiceUnitChangeByType(
              listenerId, new JniUnitType(unitType));
      return new AutoCloseable() {
        @Override
        public void close() throws Exception {
          try {
            mJniClient.nativeUnregisterListenerForServiceUnitChangeByType(handle);
          } finally {
            mJniClient.removeServiceUnitChangeListener(listenerId);
          }
        }
      };
    } catch (SdvGatewayRuntimeException e) {
      mJniClient.removeServiceUnitChangeListener(listenerId);
      throw e;
    }
  }

  /** See {@link SdvGatewayClient} for documentation. */
  public AutoCloseable addListenerForServiceUnitChangeByName(
      UnitNameDiscoveryArgs unitNameDiscoveryArgs, ServiceUnitChangeListener listener)
      throws SdvGatewayRuntimeException {
    final long listenerId = mNextListenerId.getAndIncrement();
    mJniClient.setServiceUnitChangeListener(listenerId, listener);
    try {
      final long handle =
          mJniClient.nativeRegisterListenerForServiceUnitChangeByName(
              listenerId, new JniServiceUnitIdentifier(unitNameDiscoveryArgs));
      return new AutoCloseable() {
        @Override
        public void close() throws Exception {
          try {
            mJniClient.nativeUnregisterListenerForServiceUnitChangeByName(handle);
          } finally {
            mJniClient.removeServiceUnitChangeListener(listenerId);
          }
        }
      };
    } catch (SdvGatewayRuntimeException e) {
      mJniClient.removeServiceUnitChangeListener(listenerId);
      throw e;
    }
  }

  /** See {@link SdvGatewayClient} for documentation. */
  public ServiceUnitDefinition[] listServiceUnitsByType(UnitType unitType)
      throws SdvGatewayRuntimeException {
    JniServiceUnitDefinition[] jniDefinitions =
        mJniClient.nativeListServiceUnitsByType(new JniUnitType(unitType));
    ServiceUnitDefinition[] result = new ServiceUnitDefinition[jniDefinitions.length];
    for (int i = 0; i < jniDefinitions.length; i++) {
      result[i] = new ServiceUnitDefinition(jniDefinitions[i]);
    }
    return result;
  }

  /** See {@link SdvGatewayClient} for documentation. */
  public ServiceUnitDefinition[] listServiceUnitsByName(UnitNameDiscoveryArgs unitNameDiscoveryArgs)
      throws SdvGatewayRuntimeException {
    JniServiceUnitDefinition[] jniDefinitions =
        mJniClient.nativeListServiceUnitsByName(
            new JniServiceUnitIdentifier(unitNameDiscoveryArgs));
    ServiceUnitDefinition[] result = new ServiceUnitDefinition[jniDefinitions.length];
    for (int i = 0; i < jniDefinitions.length; i++) {
      result[i] = new ServiceUnitDefinition(jniDefinitions[i]);
    }
    return result;
  }

  /**
   * Creates a RPC Server (e.g. io.grpc.Server) with a passed in server implementation (e.g.
   * io.grpc.BindableService), and registers this as an RPC server with SDV Gateway with the
   * provided parameters.
   *
   * @return TServer object that is created.
   * @param serviceUnitName The service unit name for the RPC server.
   * @param unitType A structure consisting of the server package, service bundle and type name.
   * @param appMetadataValueHolder The byte array corresponding to the valueHolder of the
   *     ApplicationMetadata this RPC server will register.
   * @param appMetadataVersion The version number of the ApplicationMetadata this RPC server will
   *     register.
   * @param rpcServerImplementation The RPC service implementation to be added to the server.
   * @throws SdvGatewayRuntimeException containing an error code and an error message in case of SDV
   *     Gateway specific failure.
   * @throws IOException if the RPC server can't be created or started.
   */
  public TServer createOpaqueRpcServer(
      String serviceUnitName,
      UnitType unitType,
      byte[] appMetadataValueHolder,
      int appMetadataVersion,
      TServerService rpcServerImplementation)
      throws SdvGatewayRuntimeException, IOException {
    JniRpcCredentials rpcCredentials = mJniClient.getRpcCredentials();
    OpaqueCredentialsParams opaqueCredentialsParams = null;
    if (rpcCredentials != null) {
      opaqueCredentialsParams = new OpaqueCredentialsParams();
      opaqueCredentialsParams.trustManager = mJniClient.getServerTrustManager();
      opaqueCredentialsParams.privateKey = inputStreamFromString(rpcCredentials.privateKeyPem);
      opaqueCredentialsParams.certChain = inputStreamFromString(rpcCredentials.certChainPem);
    }

    return createAndRegisterRpcServer(
        serviceUnitName,
        unitType,
        appMetadataValueHolder,
        appMetadataVersion,
        rpcServerImplementation,
        opaqueCredentialsParams);
  }

  /** See {@link SdvGatewayClient} for documentation. */
  public void unregisterRpcServer(String serviceUnitName) throws SdvGatewayRuntimeException {
    mJniClient.nativeUnregisterRpcServer(serviceUnitName);
  }

  /**
   * Connects to an RPC server using SDV Gateway with the provided parameters and returns a
   * connected client (e.g. io.grpc.ManagedChannel) to the server.
   *
   * @return TClient which is created and connected to the RPC server.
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
  public TClient connectToOpaqueRpcServerByName(
      String sdvVmName, String packageName, String serviceBundleName, String serviceUnitName)
      throws SdvGatewayRuntimeException, IOException {
    TClient channel = null;
    if (mOpaqueRpcFactoryWithFd != null) {
      mOpaqueRpcFactoryWithFd.checkRpcConnectPreconditions();
      JniRpcServerUnitMetadata metadata =
          findRpcServerByName(sdvVmName, packageName, serviceBundleName, serviceUnitName);
      if (metadata == null) {
        throw new SdvGatewayRuntimeException(
            SdvGatewayStatusCode.INTERNAL, "native find result missing RPC metadata");
      }
      ParcelFileDescriptor clientSocketPFD = ParcelFileDescriptor.adoptFd(metadata.clientSocketFd);
      // The sockets created by the RPC agent are nonblocking.
      // Set to blocking to match the behavior expected by the Java layer.
      mJniClient.nativeFdSetBlocking(clientSocketPFD.getFd(), true);
      JniRpcCredentials remoteRpcCredentials = metadata.rpcCredentials;
      if (remoteRpcCredentials != null) {
        OpaqueCredentialsParams params = new OpaqueCredentialsParams();
        params.trustManager = mJniClient.getClientTrustManager(remoteRpcCredentials.vmName);
        params.privateKey = inputStreamFromString(remoteRpcCredentials.privateKeyPem);
        params.certChain = inputStreamFromString(remoteRpcCredentials.certChainPem);
        params.subjectAlternativeName = remoteRpcCredentials.subjectAlternativeName;
        channel = mOpaqueRpcFactoryWithFd.createOpaqueRpcClientChannel(clientSocketPFD, params);
      } else {
        channel = mOpaqueRpcFactoryWithFd.createOpaqueRpcClientChannel(clientSocketPFD, null);
      }
      Log.d(
          TAG,
          "Obtained connection string for "
              + packageName
              + "."
              + serviceBundleName
              + "#"
              + serviceUnitName
              + " FileDescriptor: "
              + clientSocketPFD.getFd());
    } else if (mOpaqueRpcFactory != null) {
      mOpaqueRpcFactory.checkRpcConnectPreconditions();
      JniRpcServerUnitMetadata metadata =
          findRpcServerByName(sdvVmName, packageName, serviceBundleName, serviceUnitName);
      if (metadata == null) {
        throw new SdvGatewayRuntimeException(
            SdvGatewayStatusCode.INTERNAL, "native find result missing RPC metadata");
      }
      JniRpcCredentials remoteRpcCredentials = metadata.rpcCredentials;
      if (remoteRpcCredentials != null) {
        OpaqueCredentialsParams params = new OpaqueCredentialsParams();
        params.trustManager = mJniClient.getClientTrustManager(remoteRpcCredentials.vmName);
        params.privateKey = inputStreamFromString(remoteRpcCredentials.privateKeyPem);
        params.certChain = inputStreamFromString(remoteRpcCredentials.certChainPem);
        params.subjectAlternativeName = remoteRpcCredentials.subjectAlternativeName;
        channel =
            mOpaqueRpcFactory.createOpaqueRpcClientChannel(
                metadata.host, metadata.listeningPort, params);
      } else {
        channel =
            mOpaqueRpcFactory.createOpaqueRpcClientChannel(
                metadata.host, metadata.listeningPort, null);
      }
      Log.d(
          TAG,
          "Obtained connection string for "
              + packageName
              + "."
              + serviceBundleName
              + "#"
              + serviceUnitName
              + " Server host: "
              + metadata.host
              + ", port: "
              + metadata.listeningPort);
    } else {
      throw new SdvGatewayRuntimeException(SdvGatewayStatusCode.INTERNAL, "no opaque RPC factory");
    }
    return channel;
  }

  /** See {@link SdvGatewayClient} for documentation. */
  public Publisher createPublication(
      String serviceUnitName, UnitType unitType, PublisherUnitMetadata publisherUnitMetadata)
      throws SdvGatewayRuntimeException {

    JniServiceUnitDefinition definition = new JniServiceUnitDefinition();
    definition.identifier = new JniServiceUnitIdentifier();
    definition.identifier.serviceUnitName = serviceUnitName;
    definition.unitType = new JniUnitType(unitType);
    definition.publisherUnitMetadata = new JniPublisherUnitMetadata(publisherUnitMetadata);

    long publicationHandle = mJniClient.nativeCreatePublication(definition);
    return new Publisher(publicationHandle, publisherUnitMetadata);
  }

  /** See {@link SdvGatewayClient} for documentation. */
  public boolean isProcessBoundToSdvRpcNetworkInterface() throws SdvGatewayRuntimeException {
    return mJniClient.nativeIsProcessBoundToSdvRpcNetworkInterface();
  }

  /** See {@link SdvGatewayClient} for documentation. */
  public void unbindProcessFromSdvRpcNetworkInterface() throws SdvGatewayRuntimeException {
    mJniClient.nativeUnbindProcessFromSdvRpcNetworkInterface();
  }

  /** See {@link SdvGatewayClient} for documentation. */
  public void bindProcessToSdvRpcNetworkInterface() throws SdvGatewayRuntimeException {
    mJniClient.nativeBindProcessToSdvRpcNetworkInterface();
  }

  /** See {@link SdvGatewayClient} for documentation. */
  public Subscription subscribeToPublicationByName(
      String sdvVmName,
      String sdvPackageName,
      String serviceBundleName,
      String serviceUnitName,
      SubscriptionNotificationListener notificationListener,
      boolean fetchLastMessageOnSubscribe)
      throws SdvGatewayRuntimeException {
    JniServiceBundleIdentifier bundleIdentifier = new JniServiceBundleIdentifier();
    bundleIdentifier.sdvVmName = sdvVmName;
    bundleIdentifier.packageName = sdvPackageName;
    bundleIdentifier.serviceBundleName = serviceBundleName;
    JniServiceUnitIdentifier identifier = new JniServiceUnitIdentifier();
    identifier.serviceBundleIdentifier = bundleIdentifier;
    identifier.serviceUnitName = serviceUnitName;
    // Cause the JNI layer to disable notifications when the listener is null.
    long minIntervalMs = (notificationListener == null) ? -1 : 0;
    JniPublisherUnitMetadata metadata =
        mJniClient.nativeSubscribeToPublication(
            identifier, minIntervalMs, fetchLastMessageOnSubscribe);
    if (metadata == null) {
      throw new SdvGatewayRuntimeException(
          SdvGatewayStatusCode.INTERNAL, "native subscribe result missing Publication metadata");
    }
    final Subscription subscription =
        new Subscription(
            metadata.publicationHandle,
            new PublisherUnitMetadata(
                metadata.metadataVersion, metadata.messageSizeBytes,
                metadata.messageCount, metadata.metadataValueHolder),
            notificationListener);
    mJniClient.setSubscription(metadata.publicationHandle, subscription);
    return subscription;
  }

  private TServer createAndRegisterRpcServer(
      String serviceUnitName,
      UnitType unitType,
      byte[] appMetadataValueHolder,
      int appMetadataVersion,
      TServerService rpcServerImplementation,
      OpaqueCredentialsParams serverCredentials)
      throws IOException, SdvGatewayRuntimeException {
    if (mOpaqueRpcFactoryWithFd != null) {
      JniServiceUnitDefinition definition = new JniServiceUnitDefinition();
      definition.identifier = new JniServiceUnitIdentifier();
      definition.identifier.serviceUnitName = serviceUnitName;
      definition.unitType = new JniUnitType(unitType);
      definition.rpcServerUnitMetadata = new JniRpcServerUnitMetadata();
      definition.rpcServerUnitMetadata.metadataValueHolder = appMetadataValueHolder;
      definition.rpcServerUnitMetadata.metadataVersion = appMetadataVersion;
      definition.rpcServerUnitMetadata.listeningPort = -1;
      int fd = mJniClient.nativeRegisterRpcServerWithFd(definition);
      // The sockets created by the RPC agent are nonblocking.
      // Set to blocking to match the behavior expected by the Java layer.
      mJniClient.nativeFdSetBlocking(fd, true);

      final OpaqueRpcServer<TServer> container =
          mOpaqueRpcFactoryWithFd.createOpaqueRpcServer(
              ParcelFileDescriptor.adoptFd(fd),
              rpcServerImplementation,
              serverCredentials,
              serviceUnitName);
      if (container == null) {
        throw new SdvGatewayRuntimeException(SdvGatewayStatusCode.INTERNAL, "container is null");
      }
      if (container.server == null) {
        throw new SdvGatewayRuntimeException(
            SdvGatewayStatusCode.INTERNAL, "container.server is null");
      }
      if (container.listeningPort == 0) {
        throw new SdvGatewayRuntimeException(
            SdvGatewayStatusCode.INTERNAL, "container.listeningPort is zero");
      }
      Log.d(
          TAG,
          "Created RPC server with serviceUnitName:"
              + serviceUnitName
              + ", using fileDescriptor: "
              + fd);
      return container.server;
    } else if (mOpaqueRpcFactory != null) {
      final OpaqueRpcServer<TServer> container =
          mOpaqueRpcFactory.createOpaqueRpcServer(
              rpcServerImplementation, serverCredentials, serviceUnitName);
      if (container == null) {
        throw new SdvGatewayRuntimeException(SdvGatewayStatusCode.INTERNAL, "container is null");
      }
      if (container.server == null) {
        throw new SdvGatewayRuntimeException(
            SdvGatewayStatusCode.INTERNAL, "container.server is null");
      }
      if (container.listeningPort == 0) {
        throw new SdvGatewayRuntimeException(
            SdvGatewayStatusCode.INTERNAL, "container.listeningPort is zero");
      }

      JniServiceUnitDefinition definition = new JniServiceUnitDefinition();
      definition.identifier = new JniServiceUnitIdentifier();
      definition.identifier.serviceUnitName = serviceUnitName;
      definition.unitType = new JniUnitType(unitType);
      definition.rpcServerUnitMetadata = new JniRpcServerUnitMetadata();
      definition.rpcServerUnitMetadata.metadataValueHolder = appMetadataValueHolder;
      definition.rpcServerUnitMetadata.metadataVersion = appMetadataVersion;
      definition.rpcServerUnitMetadata.listeningPort = container.listeningPort;
      mJniClient.nativeRegisterRpcServer(definition);
      return container.server;
    } else {
      throw new SdvGatewayRuntimeException(SdvGatewayStatusCode.INTERNAL, "no opaque RPC factory");
    }
  }

  private JniRpcServerUnitMetadata findRpcServerByName(
      String sdvVmName, String packageName, String serviceBundleName, String serviceUnitName) {
    JniServiceBundleIdentifier bundleIdentifier = new JniServiceBundleIdentifier();
    bundleIdentifier.sdvVmName = sdvVmName;
    bundleIdentifier.packageName = packageName;
    bundleIdentifier.serviceBundleName = serviceBundleName;
    JniServiceUnitIdentifier identifier = new JniServiceUnitIdentifier();
    identifier.serviceBundleIdentifier = bundleIdentifier;
    identifier.serviceUnitName = serviceUnitName;
    return mJniClient.nativeFindRpcServer(identifier);
  }

  private InputStream inputStreamFromString(String value) {
    // The Java parser stops parsing certificates once it encounters additional
    // new line chars after
    // "-----END CERTIFICATE-----\n". Replace multiple empty new line chars with
    // a single one to ensure all certificates are parsed.
    return new ByteArrayInputStream(value.replaceAll("\n+", "\n").getBytes(StandardCharsets.UTF_8));
  }

  public static boolean verifyRpcClientAuthorization(
      String clientSubjectAlternativeName, String clientFqinHeader, String serviceUnitName) {
    return JniClient.nativeVerifyRpcClientAuthorization(
        clientSubjectAlternativeName, clientFqinHeader, serviceUnitName);
  }

  public static ParcelFileDescriptor socketAccept(ParcelFileDescriptor socketFileDescriptor) {
    return ParcelFileDescriptor.adoptFd(JniClient.nativeSocketAccept(socketFileDescriptor.getFd()));
  }
}
