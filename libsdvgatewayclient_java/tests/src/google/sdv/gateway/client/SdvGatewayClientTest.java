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
import static org.junit.Assert.assertThrows;

import androidx.test.runner.AndroidJUnit4;
import com.android.sdv.sdvgrpclibrary.SunroofGrpc;
import com.android.sdv.sdvgrpclibrary.SunroofState;
import com.android.sdv.sdvgrpclibrary.SunroofStateResponse;
import com.google.protobuf.Empty;
import io.grpc.stub.StreamObserver;
import java.io.ByteArrayInputStream;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.Optional;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicReference;
import java.util.concurrent.locks.ReentrantLock;
import org.junit.After;
import org.junit.Test;
import org.junit.runner.RunWith;

@RunWith(AndroidJUnit4.class)
public class SdvGatewayClientTest {
  SdvGatewayClient mGatewayClient;

  @After
  public void after() {
    if (mGatewayClient != null) {
      mGatewayClient.close();
      mGatewayClient = null;
    }
  }

  @Test
  public void getVersion_noError() throws Exception {
    initComms();

    assertThat(mGatewayClient.getVersion()).isNotEmpty();
  }

  @Test
  public void initComms_success() throws Exception {
    mGatewayClient = new SdvGatewayClient();

    mGatewayClient.initComms("google.sdv.gateway.client", "SdvGatewayClientTest");
  }

  @Test
  public void initComms_onlyBundleName_willFail() throws Exception {
    mGatewayClient = new SdvGatewayClient();

    var thrown =
        assertThrows(
            SdvGatewayRuntimeException.class,
            () -> mGatewayClient.initComms("SdvGatewayClientTest"));

    assertThat(thrown)
        .hasMessageThat()
        .contains("SdvPackageName must be provided.");
  }

  @Test
  public void initComms_initTwice_willFail() throws Exception {
    mGatewayClient = new SdvGatewayClient();

    mGatewayClient.initComms("google.sdv.gateway.client", "SdvGatewayClientTest");

    var thrown =
        assertThrows(
            SdvGatewayRuntimeException.class,
            () -> mGatewayClient.initComms("google.sdv.gateway.client", "SdvGatewayClientTest"));
    assertThat(thrown)
        .hasMessageThat()
        .isEqualTo(
            "Native SDV Gateway client instance already created (statusCode 9:"
                + " FAILED_PRECONDITION)");
  }

  @Test
  public void close_closeTwice_willFail() throws Exception {
    var gatewayClient = new SdvGatewayClient();

    gatewayClient.initComms("google.sdv.gateway.client", "SdvGatewayClientTest");
    gatewayClient.close();

    assertThrows(SdvGatewayRuntimeException.class, () -> gatewayClient.close());
  }

  @Test
  public void addListenerForServiceUnitChangeByType_receivesChanged() throws Exception {
    initComms();
    var eventLock = new ReentrantLock();
    var eventCondition = eventLock.newCondition();
    var event = new AtomicReference<ServiceUnitChangeEventType>();
    var definition = new AtomicReference<ServiceUnitDefinition>();

    var closable =
        mGatewayClient.addListenerForServiceUnitChangeByType(
            new UnitType("package.name", "ServiceBundle", "TypeName"),
            new ServiceUnitChangeListener() {
              @Override
              public void onServiceUnitChanged(
                  ServiceUnitChangeEventType eventType,
                  ServiceUnitDefinition serviceUnitDefinition) {
                event.set(eventType);
                definition.set(serviceUnitDefinition);
              }
            });
    var server =
        mGatewayClient.createRpcServer(
            "server-unit-name",
            new UnitType("package.name", "ServiceBundle", "TypeName"),
            "metadata".getBytes(),
            /* appMetadataVersion= */ 1,
            /* gRpcServerImplementation= */ new SunroofGrpcImpl());

    eventLock.lock();
    eventCondition.await(1, TimeUnit.SECONDS);
    eventLock.unlock();
    closable.close();
    assertThat(event.get()).isEqualTo(ServiceUnitChangeEventType.Registered);
    assertThat(definition.get()).isNotNull();
    assertThat(definition.get().toString())
        .contains(
            "sdvPackageName: google.sdv.gateway.client, serviceBundleName: SdvGatewayClientTest,"
                + " serviceInstanceName: default}, serviceUnitName: server-unit-name}, unitType:"
                + " {sdvPackageName=package.name,"
                + " typeName=TypeName, rpcServerUnitMetadata: {version: 1, valueHolder: 6D 65 74 61"
                + " 64 61 74 61 }");
  }

  @Test
  public void addListenerForServiceUnitChangeByName_noFailures() throws Exception {
    initComms();

    var closable =
        mGatewayClient.addListenerForServiceUnitChangeByName(
            new UnitNameDiscoveryArgs("vm-name", "package.name", "ServiceBundle", "UnitName"),
            new ServiceUnitChangeListener() {
              @Override
              public void onServiceUnitChanged(
                  ServiceUnitChangeEventType eventType,
                  ServiceUnitDefinition serviceUnitDefinition) {}
            });

    closable.close();
  }

  @Test
  public void listServiceUnitsByType_noFailures() throws Exception {
    initComms();

    var unusedServer =
        mGatewayClient.createRpcServer(
            "server-unit-name",
            new UnitType("package.name", "ServiceBundle", "TypeName"),
            "metadata".getBytes(),
            /* appMetadataVersion= */ 1,
            /* gRpcServerImplementation= */ new SunroofGrpcImpl());
    var listResult =
        mGatewayClient.listServiceUnitsByType(
            new UnitType("package.name", "ServiceBundle", "TypeName"));

    assertThat(listResult).hasLength(1);
    // The first part of the string contains vm name, so we just skip it and verify the remaining
    // part.
    assertThat(listResult[0].toString())
        .contains(
            "sdvPackageName: google.sdv.gateway.client, serviceBundleName: SdvGatewayClientTest,"
                + " serviceInstanceName: default}, serviceUnitName: server-unit-name}, unitType:"
                + " {sdvPackageName=package.name,"
                + " typeName=TypeName, rpcServerUnitMetadata: {version: 1, valueHolder: 6D 65 74 61"
                + " 64 61 74 61 }");
  }

  @Test
  public void listServiceUnitsByName_noFailures() throws Exception {
    initComms();
    var publisher =
        mGatewayClient.createPublication(
            "default-unit-name",
            new UnitType("package.name", "ServiceBundle", "TypeName"),
            new PublisherUnitMetadata(1, 42, 24, "VALUE_HOLDER".getBytes()));

    var listResult =
        mGatewayClient.listServiceUnitsByName(
            new UnitNameDiscoveryArgs(
                null, "google.sdv.gateway.client", "SdvGatewayClientTest", "default-unit-name"));

    assertThat(listResult).hasLength(1);
    // The first part of the string contains vm name, so we just skip it and verify the remaining
    // part.
    assertThat(listResult[0].toString())
        .contains(
            "sdvPackageName: google.sdv.gateway.client, serviceBundleName: SdvGatewayClientTest,"
                + " serviceInstanceName: default}, serviceUnitName: default-unit-name}, unitType:"
                + " {sdvPackageName=package.name,"
                + " typeName=TypeName, publisherUnitMetadata: {version: 1, messageSizeBytes: 42,"
                + " messageCount: 24, valueHolder: 56 41 4C 55 45 5F 48 4F 4C 44 45 52 }");
    publisher.destroyPublication();
  }

  @Test
  public void createPublication_noFailures() throws Exception {
    initComms();

    var publisher =
        mGatewayClient.createPublication(
            "default-unit-name",
            new UnitType("package.name", "ServiceBundle", "TypeName"),
            new PublisherUnitMetadata(1, 42, 24, "VALUE_HOLDER".getBytes()));
    publisher.publish(new byte[42]);

    publisher.destroyPublication();
  }

  @Test
  public void subscribeToPublicationByName_noFailures() throws Exception {
    initComms();
    var unusedPublisher =
        mGatewayClient.createPublication(
            "default-unit-name",
            new UnitType("package.name", "ServiceBundle", "TypeName"),
            new PublisherUnitMetadata(
                /* version= */ 1,
                /* messageBytes= */ 42,
                /* messageCount= */ 24,
                "VALUE_HOLDER".getBytes()));

    var subscription =
        mGatewayClient.subscribeToPublicationByName(
            /* sdvVmName= */ null,
            /* sdvPackageName= */ "google.sdv.gateway.client",
            /* serviceBundleName= */ "SdvGatewayClientTest",
            /* serviceUnitName= */ "default-unit-name",
            new SubscriptionNotificationListener() {
              @Override
              public void onSubscriptionNotification(
                  Subscription subscription, SubscriptionNotificationType notificationType) {
                // Do nothing
              }
            });

    assertThat(subscription).isNotNull();
    assertThat(subscription.metadata.toString())
        .isEqualTo("version: 0, messageSizeBytes: 42, messageCount: 24, valueHolder: null");
    assertThat(subscription.readMessage()).isNull();
    assertThat(subscription.readMessageList(1)).isNull();
    subscription.close();
  }

  @Test
  public void subscribeToPublicationByName_nullListener_noFailures() throws Exception {
    initComms();
    var unusedPublisher =
        mGatewayClient.createPublication(
            "default-unit-name-null-listener",
            new UnitType("package.name", "ServiceBundle", "TypeName"),
            new PublisherUnitMetadata(
                /* version= */ 1,
                /* messageBytes= */ 42,
                /* messageCount= */ 24,
                "VALUE_HOLDER".getBytes()));

    var subscription =
        mGatewayClient.subscribeToPublicationByName(
            /* sdvVmName= */ null,
            /* sdvPackageName= */ "google.sdv.gateway.client",
            /* serviceBundleName= */ "SdvGatewayClientTest",
            /* serviceUnitName= */ "default-unit-name-null-listener",
            /* SubscriptionNotificationListener= */ null);

    assertThat(subscription).isNotNull();
    assertThat(subscription.metadata.toString())
        .isEqualTo("version: 0, messageSizeBytes: 42, messageCount: 24, valueHolder: null");
    assertThat(subscription.readMessage()).isNull();
    assertThat(subscription.readMessageList(1)).isNull();
    subscription.close();
  }

  @Test
  public void subscribeToPublicationByName_fetchLastMessage_noFailures() throws Exception {
    initComms();
    var unusedPublisher =
        mGatewayClient.createPublication(
            "default-unit-name",
            new UnitType("package.name", "ServiceBundle", "TypeName"),
            new PublisherUnitMetadata(
                /* version= */ 1,
                /* messageBytes= */ 42,
                /* messageCount= */ 24,
                "VALUE_HOLDER".getBytes()));

    var subscription =
        mGatewayClient.subscribeToPublicationByName(
            /* sdvVmName= */ null,
            /* sdvPackageName= */ "google.sdv.gateway.client",
            /* serviceBundleName= */ "SdvGatewayClientTest",
            /* serviceUnitName= */ "default-unit-name",
            new SubscriptionNotificationListener() {
              @Override
              public void onSubscriptionNotification(
                  Subscription subscription, SubscriptionNotificationType notificationType) {
                // Do nothing
              }
            },
            /* fetchLastMessage= */ true);

    assertThat(subscription).isNotNull();
    assertThat(subscription.metadata.toString())
        .isEqualTo("version: 0, messageSizeBytes: 42, messageCount: 24, valueHolder: null");
    assertThat(subscription.readMessage()).isNull();
    assertThat(subscription.readMessageList(1)).isNull();
    subscription.close();
  }

  @Test
  public void subscribeToPublicationByName_fetchLastMessage_nullListener_noFailures()
      throws Exception {
    initComms();
    var unusedPublisher =
        mGatewayClient.createPublication(
            "default-unit-name-null-listener",
            new UnitType("package.name", "ServiceBundle", "TypeName"),
            new PublisherUnitMetadata(
                /* version= */ 1,
                /* messageBytes= */ 42,
                /* messageCount= */ 24,
                "VALUE_HOLDER".getBytes()));

    var subscription =
        mGatewayClient.subscribeToPublicationByName(
            /* sdvVmName= */ null,
            /* sdvPackageName= */ "google.sdv.gateway.client",
            /* serviceBundleName= */ "SdvGatewayClientTest",
            /* serviceUnitName= */ "default-unit-name-null-listener",
            /* SubscriptionNotificationListener= */ null,
            /* fetchLastMessage= */ true);

    assertThat(subscription).isNotNull();
    assertThat(subscription.metadata.toString())
        .isEqualTo("version: 0, messageSizeBytes: 42, messageCount: 24, valueHolder: null");
    assertThat(subscription.readMessage()).isNull();
    assertThat(subscription.readMessageList(1)).isNull();
    subscription.close();
  }

  @Test
  public void isProcessBoundToSdvRpcNetworkInterface_returnsTrue() throws Exception {
    initComms();

    assertThat(mGatewayClient.isProcessBoundToSdvRpcNetworkInterface()).isEqualTo(true);
  }

  @Test
  public void unbindAndBindNetworkInterface_noErrors() throws Exception {
    initComms();

    mGatewayClient.unbindProcessFromSdvRpcNetworkInterface();
    mGatewayClient.bindProcessToSdvRpcNetworkInterface();
  }

  @Test
  public void createRpcServer_createsRpcServer() throws Exception {
    initComms();

    var server =
        mGatewayClient.createRpcServer(
            "server-unit-name",
            new UnitType("package.name", "ServiceBundle", "TypeName"),
            "metadata".getBytes(),
            /* appMetadataVersion= */ 1,
            /* gRpcServerImplementation= */ new SunroofGrpcImpl());

    server.shutdown();
  }

  @Test
  public void createRpcServer_validArguments_noErrors() throws Exception {
    initComms();

    var server =
        mGatewayClient.createRpcServer(
            "server-unit-name",
            new UnitType("package.name", "ServiceBundle", "TypeName"),
            "metadata".getBytes(),
            /* appMetadataVersion= */ 1,
            /* secureServer= */ true,
            /* rootCerts= */ Optional.of(inputStreamFromString(ROOT_CERT)),
            /* certChain= */ Optional.of(inputStreamFromString(LEAF_CERT)),
            /* privateKey= */ Optional.of(inputStreamFromString(LEAF_CERT_PKEY)),
            /* gRpcServerImplementation= */ new SunroofGrpcImpl());

    server.shutdown();
  }

  @Test
  public void unregisterRpcServer_serverExists_noErrors() throws Exception {
    initComms();

    var server =
        mGatewayClient.createRpcServer(
            "server-unit-name",
            new UnitType("package.name", "ServiceBundle", "TypeName"),
            "metadata".getBytes(),
            /* appMetadataVersion= */ 1,
            /* secureServer= */ true,
            /* rootCerts= */ Optional.of(inputStreamFromString(ROOT_CERT)),
            /* certChain= */ Optional.of(inputStreamFromString(LEAF_CERT)),
            /* privateKey= */ Optional.of(inputStreamFromString(LEAF_CERT_PKEY)),
            /* gRpcServerImplementation= */ new SunroofGrpcImpl());
    server.shutdown();
    mGatewayClient.unregisterRpcServer("server-unit-name");
  }

  @Test
  public void unregisterRpcServer_serverNotExists_throwsException() throws Exception {
    initComms();

    var server =
        mGatewayClient.createRpcServer(
            "server-unit-name",
            new UnitType("package.name", "ServiceBundle", "TypeName"),
            "metadata".getBytes(),
            /* appMetadataVersion= */ 1,
            /* secureServer= */ true,
            /* rootCerts= */ Optional.of(inputStreamFromString(ROOT_CERT)),
            /* certChain= */ Optional.of(inputStreamFromString(LEAF_CERT)),
            /* privateKey= */ Optional.of(inputStreamFromString(LEAF_CERT_PKEY)),
            /* gRpcServerImplementation= */ new SunroofGrpcImpl());

    server.shutdown();
    assertThrows(
        SdvGatewayRuntimeException.class,
        () -> mGatewayClient.unregisterRpcServer("another-server-unit-name"));
  }

  @Test
  public void connectToRpcServerByName_canConnectToServer() throws Exception {
    initComms();
    var server =
        mGatewayClient.createRpcServer(
            "server-unit-name",
            new UnitType("package.name", "ServiceBundle", "TypeName"),
            "metadata".getBytes(),
            /* appMetadataVersion= */ 1,
            /* gRpcServerImplementation= */ new SunroofGrpcImpl());

    var channel =
        mGatewayClient.connectToRpcServerByName(
            /* sdvVmName= */ null,
            "google.sdv.gateway.client",
            "SdvGatewayClientTest",
            "server-unit-name");
    var rpcStub = SunroofGrpc.newBlockingStub(channel);
    var sunRoofState = rpcStub.getSunroofState(Empty.getDefaultInstance());

    assertThat(sunRoofState)
        .isEqualTo(
            SunroofStateResponse.newBuilder()
                .setSunroofState(SunroofState.SUNROOF_STATE_PARTIALLY_OPEN)
                .build());
    server.shutdown();
  }

  @Test
  public void connectToRpcServerByName_validArguments_canConnectToServer() throws Exception {
    initComms();
    var server =
        mGatewayClient.createRpcServer(
            "server-unit-name",
            new UnitType("package.name", "ServiceBundle", "TypeName"),
            "metadata".getBytes(),
            /* appMetadataVersion= */ 1,
            /* gRpcServerImplementation= */ new SunroofGrpcImpl());

    var channel =
        mGatewayClient.connectToRpcServerByName(
            /* sdvVmName= */ null,
            "google.sdv.gateway.client",
            "SdvGatewayClientTest",
            "server-unit-name",
            /* secureChannel= */ true,
            /* rootCerts= */ Optional.of(inputStreamFromString(ROOT_CERT)),
            /* certChain= */ Optional.of(inputStreamFromString(LEAF_CERT)),
            /* privateKey= */ Optional.of(inputStreamFromString(LEAF_CERT_PKEY)));

    // The RPC will fail since the cert is not actually trusted.
    server.shutdown();
  }

  @Test
  public void connectToRpcServerByName_untrustedServer_willNotMakeCall() throws Exception {
    initComms();
    var server =
        mGatewayClient.createRpcServer(
            "server-unit-name",
            new UnitType("package.name", "ServiceBundle", "TypeName"),
            "metadata".getBytes(),
            /* appMetadataVersion= */ 1,
            /* secureServer= */ true,
            /* rootCerts= */ Optional.of(inputStreamFromString(ROOT_CERT)),
            /* certChain= */ Optional.of(inputStreamFromString(LEAF_CERT)),
            /* privateKey= */ Optional.of(inputStreamFromString(LEAF_CERT_PKEY)),
            /* gRpcServerImplementation= */ new SunroofGrpcImpl());

    var channel =
        mGatewayClient.connectToRpcServerByName(
            /* sdvVmName= */ null,
            "google.sdv.gateway.client",
            "SdvGatewayClientTest",
            "server-unit-name");
    var rpcStub = SunroofGrpc.newBlockingStub(channel);

    assertThrows(
        io.grpc.StatusRuntimeException.class,
        () -> rpcStub.getSunroofState(Empty.getDefaultInstance()));
    server.shutdown();
  }

  @Test
  public void connectToRpcServerByName_untrustedClient_willNotAcceptCall() throws Exception {
    initComms();
    var server =
        mGatewayClient.createRpcServer(
            "server-unit-name",
            new UnitType("package.name", "ServiceBundle", "TypeName"),
            "metadata".getBytes(),
            /* appMetadataVersion= */ 1,
            /* gRpcServerImplementation= */ new SunroofGrpcImpl());

    var channel =
        mGatewayClient.connectToRpcServerByName(
            /* sdvVmName= */ null,
            "google.sdv.gateway.client",
            "SdvGatewayClientTest",
            "server-unit-name",
            /* secureChannel= */ false,
            /* rootCerts= */ Optional.empty(),
            /* certChain= */ Optional.empty(),
            /* privateKey= */ Optional.empty());
    var rpcStub = SunroofGrpc.newBlockingStub(channel);

    assertThrows(
        io.grpc.StatusRuntimeException.class,
        () -> rpcStub.getSunroofState(Empty.getDefaultInstance()));
    server.shutdown();
  }

  private void initComms() throws Exception {
    mGatewayClient = new SdvGatewayClient();
    mGatewayClient.initComms("google.sdv.gateway.client", "SdvGatewayClientTest");
  }

  static class SunroofGrpcImpl extends SunroofGrpc.SunroofImplBase {
    @Override
    public void getSunroofState(
        Empty empty, StreamObserver<SunroofStateResponse> responseObserver) {
      SunroofStateResponse reply =
          SunroofStateResponse.newBuilder()
              .setSunroofState(SunroofState.SUNROOF_STATE_PARTIALLY_OPEN)
              .build();
      responseObserver.onNext(reply);
      responseObserver.onCompleted();
    }
  }

  private InputStream inputStreamFromString(String value) {
    return new ByteArrayInputStream(value.replaceAll("\n+", "\n").getBytes(StandardCharsets.UTF_8));
  }

  private static final String ROOT_CERT =
      "-----BEGIN CERTIFICATE-----\n"
          + "MIIBkTCCATegAwIBAgIBADAKBggqhkjOPQQDAjAnMSUwIwYDVQQDDBxlcG1qMGVp\n"
          + "M2NscDc4Z2JsZWhrNnVzajllaHNnMCIYDzE5NzAwMTAxMDAwMDAwWhgPOTk5OTEy\n"
          + "MzEyMzU5NTlaMCcxJTAjBgNVBAMMHGVwbWowZWkzY2xwNzhnYmxlaGs2dXNqOWVo\n"
          + "c2cwWTATBgcqhkjOPQIBBggqhkjOPQMBBwNCAATJ2TGa68VmFxXHVbq47cAoFp6m\n"
          + "uxvz+Ykz+SHB2BF0YhnQ56ftyd8FJ+eh7AoaMcOzl+EFjfFWbzDi6NLMQCA1o1Aw\n"
          + "TjALBgNVHQ8EBAMCAgQwPwYDVR0RBDgwNoI0aDNpOTlyOXJhOXFsMDUwcGRjNmc4\n"
          + "djhhOTJqMDhmNjB1dTZ0MzZpZW1kdnZ2dTJ0ODMyZzAKBggqhkjOPQQDAgNIADBF\n"
          + "AiBIP7gGwM8wSmeYe5gsPwgJX/W71semEHX/99O/6tfDKQIhANl83eCCalND/GJA\n"
          + "j+idI+17xzlXwZxmgqOayuJCdny9\n"
          + "-----END CERTIFICATE-----\n";
  private static final String LEAF_CERT =
      "-----BEGIN CERTIFICATE-----\n"
          + "MIIBjTCCATOgAwIBAgIBADAKBggqhkjOPQQDAjAnMSUwIwYDVQQDDBxlcG1qMGVp\n"
          + "M2NscDc4Z2JsZWhrNnVzajllaHNnMCIYDzE5NzAwMTAxMDAwMDAwWhgPOTk5OTEy\n"
          + "MzEyMzU5NTlaMCMxITAfBgNVBAMMGDhwZ21tcGFqZWxoNmtwYjNlaDc2MnJiNTBZ\n"
          + "MBMGByqGSM49AgEGCCqGSM49AwEHA0IABBaXkefzA9uU2jZMtsCptTcebo/croNe\n"
          + "uXGRo9nS9FTQgCl/umtIaZuzCA42fuaQPjld969jsR85s6X7N/4OrgujUDBOMAsG\n"
          + "A1UdDwQEAwIHgDA/BgNVHREEODA2gjR2YzFpMHNudTVtOWlzNDhyODJiZGZsdTJp\n"
          + "cWc0Zzczcjh1bzk4YmZsdWhpcDF1MTAzZ2pnMAoGCCqGSM49BAMCA0gAMEUCIQCU\n"
          + "0M/hpNkZ6NE/Hi8pIQ3RbuV7zsVk1CrHajOCbywubgIgGni4OoweDPPho/dGcqZA\n"
          + "i+eFeKPbUpifyv9t3olovck=\n"
          + "-----END CERTIFICATE-----\n";
  private static final String LEAF_CERT_PKEY =
      "-----BEGIN PRIVATE KEY-----\n"
          + "MIGHAgEAMBMGByqGSM49AgEGCCqGSM49AwEHBG0wawIBAQQgUqchMupeQvixJiio\n"
          + "m3/MdM/9wnaJFTQldVM0zM9fpSehRANCAAQWl5Hn8wPblNo2TLbAqbU3Hm6P3K6D\n"
          + "XrlxkaPZ0vRU0IApf7prSGmbswgONn7mkD45XfevY7EfObOl+zf+Dq4L\n"
          + "-----END PRIVATE KEY-----\n";
}
