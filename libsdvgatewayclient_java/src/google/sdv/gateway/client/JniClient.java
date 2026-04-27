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

import android.util.Log;
import java.util.List;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.atomic.AtomicReference;
import javax.net.ssl.X509TrustManager;

// JNI client - Provides the implementation for the Java client functionality.
final class JniClient {
  private static final String TAG = "SdvGatewayClient";

  // Must match the value of ASDVGateway_ClientNotificationType_Disconnected.
  private static final int CLIENT_NOTIFICATION_TYPE_DISCONNECTED = 3;
  // Must match the value of ASDVGateway_ClientNotificationType_RpcAvailabilityChanged.
  private static final int CLIENT_NOTIFICATION_TYPE_RPC_AVAILABILITY_CHANGED = 5;

  private final AtomicReference<ClientNotificationListener> mClientNotificationListener =
      new AtomicReference<ClientNotificationListener>();

  // Must match the value of ASDVGateway_ServiceUnitChangeEventType_REGISTERED.
  private static final int SERVICE_UNIT_CHANGE_EVENT_TYPE_REGISTERED = 1;
  // Must match the value of ASDVGateway_ServiceUnitChangeEventType_UNREGISTERED.
  private static final int SERVICE_UNIT_CHANGE_EVENT_TYPE_UNREGISTERED = 2;

  // Keep track of Java Data Tunnel subscription objects in order to enable JNI -> Java
  // notifications.
  private final ConcurrentHashMap<Long, Subscription> mSubscriptions =
      new ConcurrentHashMap<Long, Subscription>();

  // Keep track of Java Service Discovery listener objects in order to enable JNI -> Java listener
  // updates.
  private final ConcurrentHashMap<Long, ServiceUnitChangeListener> mServiceUnitChangeListeners =
      new ConcurrentHashMap<Long, ServiceUnitChangeListener>();

  private final SdvGatewayTrustManagerFactory mTrustManagerFactory =
      new SdvGatewayTrustManagerFactory();
  private final Object mRpcCredentialsLock = new Object();
  // The RPC credentials of the current application. Used when creating a secure server.
  // Null indicates that an insecure server should be created.
  private JniRpcCredentials mRpcCredentials;

  native void nativeInitComms(JniServiceBundleIdentifier bundleIdentifier);

  native void nativeClose();

  static native String nativeGetOwnServiceFqinAsString();

  static native boolean nativeVerifyRpcClientAuthorization(
      String clientSubjectAlternativeName, String clientFqinHeader, String serviceUnitName);

  static native boolean nativeIsProcessBoundToSdvRpcNetworkInterface();

  static native void nativeUnbindProcessFromSdvRpcNetworkInterface();

  static native void nativeBindProcessToSdvRpcNetworkInterface();

  static native void nativeRegisterRpcServer(JniServiceUnitDefinition definition);

  static native int nativeRegisterRpcServerWithFd(JniServiceUnitDefinition definition);

  static native int nativeSocketAccept(int socketFileDescriptor);

  static native void nativeFdSetBlocking(int socketFileDescriptor, boolean blocking);

  static native void nativeUnregisterRpcServer(String serviceUnitName);

  static native JniRpcServerUnitMetadata nativeFindRpcServer(JniServiceUnitIdentifier identifier);

  static native long nativeCreatePublication(JniServiceUnitDefinition definition);

  static native void nativePublishMessage(long publicationHandle, byte[] message, int messageSize);

  static native void nativeCloseSubscription(long publicationHandle);

  static native void nativeDestroyPublication(long publicationHandle);

  static native JniPublisherUnitMetadata nativeSubscribeToPublication(
      JniServiceUnitIdentifier identifier, long notificationTimeoutMs, boolean fetchLastMessage);

  static native byte[] nativeReadMessage(long publicationHandle, int messageSize);

  static native List<byte[]> nativeReadMessageList(
      long publicationHandle, int messageSize, int desiredMessageCount);

  static native List<byte[]> nativeReadLatestAvailableMessageList(
      long publicationHandle, int messageSize, int desiredMessageCount);

  static native long nativeRegisterListenerForServiceUnitChangeByName(
      long serviceUnitChangeListenerId, JniServiceUnitIdentifier unitNameDiscoveryArgs);

  static native void nativeUnregisterListenerForServiceUnitChangeByName(long listenerHandle);

  static native long nativeRegisterListenerForServiceUnitChangeByType(
      long serviceUnitChangeListenerId, JniUnitType unitType);

  static native void nativeUnregisterListenerForServiceUnitChangeByType(long listenerHandle);

  static native JniServiceUnitDefinition[] nativeListServiceUnitsByName(
      JniServiceUnitIdentifier unitNameDiscoveryArgs);

  static native JniServiceUnitDefinition[] nativeListServiceUnitsByType(JniUnitType unitType);

  JniClient() {
    String unused;
    // Force loading of Java classes instantiated from JNI functions before JNI code attempts to use
    // them. This must be done because JNI code can only instantiate objects types that are already
    // loaded by the JVM.
    unused = SdvGatewayRuntimeException.class.getCanonicalName();
    unused = JniRpcServerUnitMetadata.class.getCanonicalName();
    unused = JniPublisherUnitMetadata.class.getCanonicalName();
    loadLibraryWithFallback(new String[] {"sdvgatewayclient_jni"});
  }

  final void loadLibraryWithFallback(String[] libraryNames) throws UnsatisfiedLinkError {
    UnsatisfiedLinkError lastLoadLibraryException = null;
    boolean hasLoadedLibrary = false;
    for (String libraryName : libraryNames) {
      try {
        System.loadLibrary(libraryName);
        hasLoadedLibrary = true;
        Log.i(TAG, "Loaded: " + libraryName);
        break;
      } catch (UnsatisfiedLinkError e) {
        lastLoadLibraryException = e;
      }
    }
    if (!hasLoadedLibrary) {
      Log.e(TAG, "Failed to load JNI library, last error: ", lastLoadLibraryException);
      throw lastLoadLibraryException;
    }
  }

  void setClientNotificationListener(ClientNotificationListener listener) {
    mClientNotificationListener.set(listener);
  }

  /** Called from the JNI code informing that a client notification is available. */
  void onClientNotification(int notificationType) {
    ClientNotificationListener listener = mClientNotificationListener.get();
    if (listener == null) {
      return;
    }

    switch (notificationType) {
      case CLIENT_NOTIFICATION_TYPE_DISCONNECTED:
        listener.onClientNotification(ClientNotificationType.DataTunnelDisconnected);
        break;
      case CLIENT_NOTIFICATION_TYPE_RPC_AVAILABILITY_CHANGED:
        listener.onClientNotification(ClientNotificationType.RpcAvailabilityChanged);
        break;
      default:
        Log.e(TAG, "Ignoring unknown ClientNotificationType: " + notificationType);
        break;
    }
  }

  void setSubscription(long publicationHandle, Subscription subscription) {
    mSubscriptions.put(publicationHandle, subscription);
  }

  /** Called from the JNI code informing that data can be read for a particular publication */
  void onSubscriptionNotification(long publicationHandle, int notificationType) {
    Subscription subscription = mSubscriptions.get(publicationHandle);
    if (subscription == null) {
      Log.e(TAG, "Subscription name not found for publicationHandle: " + publicationHandle);
      return;
    }
    subscription.notify(notificationType);
  }

  /** Called from the JNI code informing that a subscription has been closed. */
  void onSubscriptionClosed(long publicationHandle) {
    mSubscriptions.remove(publicationHandle);
  }

  void setServiceUnitChangeListener(long listenerId, ServiceUnitChangeListener listener) {
    mServiceUnitChangeListeners.put(listenerId, listener);
  }

  void removeServiceUnitChangeListener(long listenerId) {
    mServiceUnitChangeListeners.remove(listenerId);
  }

  /** Called from the JNI code when an update is available for a listener. */
  void onServiceUnitChangeListenerCallback(
      long listenerId, int eventType, JniServiceUnitDefinition definition) {
    ServiceUnitChangeListener listener = mServiceUnitChangeListeners.get(listenerId);
    if (listener == null) {
      Log.w(
          TAG,
          "Listener with listenerId: "
              + listenerId
              + " not found for onServiceUnitChangeListenerCallback");
      return;
    }

    switch (eventType) {
      case SERVICE_UNIT_CHANGE_EVENT_TYPE_REGISTERED:
        listener.onServiceUnitChanged(
            ServiceUnitChangeEventType.Registered, new ServiceUnitDefinition(definition));
        break;
      case SERVICE_UNIT_CHANGE_EVENT_TYPE_UNREGISTERED:
        listener.onServiceUnitChanged(
            ServiceUnitChangeEventType.Unregistered, new ServiceUnitDefinition(definition));
        break;
      default:
        Log.e(TAG, "Unknown eventType: " + eventType + " for onServiceUnitChangeListenerCallback");
        break;
    }
  }

  /**
   * Called from the JNI code informing a RPC credentials config has changed. Called once during
   * initComms and whenever the root certs change. Never called in insecure mode.
   */
  void onRpcCredentialsChanged(JniRpcCredentials value) {
    synchronized (mRpcCredentialsLock) {
      mRpcCredentials = value;
    }
    try {
      mTrustManagerFactory.updatePemCertChain(value.rootCertsPem);
    } catch (Exception e) {
      Log.e(TAG, "updatePemCertChain failed: " + e.getMessage());
    }
  }

  JniRpcCredentials getRpcCredentials() {
    synchronized (mRpcCredentialsLock) {
      return mRpcCredentials;
    }
  }

  X509TrustManager getServerTrustManager() {
    return mTrustManagerFactory.createServerTrustManager();
  }

  X509TrustManager getClientTrustManager(String vmName) {
    return mTrustManagerFactory.createIssuerVerifyingTrustManager(vmName);
  }
}
