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
import com.android.sdv.test.grpclibrary.TestRequest;
import com.android.sdv.test.grpclibrary.TestResponse;
import com.android.sdv.test.grpclibrary.TestUnaryAndStreamingServiceGrpc;

import com.google.protobuf.Empty;

import io.grpc.stub.StreamObserver;

import org.junit.After;
import org.junit.Test;
import org.junit.runner.RunWith;

import java.io.ByteArrayInputStream;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.concurrent.atomic.AtomicReference;
import java.util.concurrent.locks.ReentrantLock;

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

    server.shutdown();
    mGatewayClient.unregisterRpcServer("server-unit-name");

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

    unusedServer.shutdown();
    mGatewayClient.unregisterRpcServer("server-unit-name");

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
    var unitDef = listResult[0];
    assertThat(unitDef.serviceUnitIdentifier.fqin.sdvPackageName)
        .isEqualTo("google.sdv.gateway.client");
    assertThat(unitDef.serviceUnitIdentifier.fqin.serviceBundleName)
        .isEqualTo("SdvGatewayClientTest");
    assertThat(unitDef.serviceUnitIdentifier.fqin.serviceInstanceName).isEqualTo("default");
    assertThat(unitDef.serviceUnitIdentifier.serviceUnitName).isEqualTo("default-unit-name");
    assertThat(unitDef.unitType.sdvPackageName).isEqualTo("package.name");
    assertThat(unitDef.unitType.typeName).isEqualTo("TypeName");
    assertThat(unitDef.publisherUnitMetadata.version).isEqualTo(1);
    assertThat(unitDef.publisherUnitMetadata.messageSizeBytes).isEqualTo(42);
    assertThat(unitDef.publisherUnitMetadata.messageCount).isEqualTo(24);
    assertThat(unitDef.publisherUnitMetadata.valueHolder).isEqualTo("VALUE_HOLDER".getBytes());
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
  public void createPublicationWithTopic_noFailures() throws Exception {
    initComms();

    var publisher =
        mGatewayClient.createPublication(
            "default-unit-name",
            new UnitType("package.name", "ServiceBundle", "TypeName"),
            new PublisherUnitMetadata(1, 42, 24, "VALUE_HOLDER".getBytes(), "i_love_topics"));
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

    // TODO: b/486858674 - version should have been 1 instead
    assertThat(subscription.metadata.version).isEqualTo(0);

    assertThat(subscription.metadata.messageSizeBytes).isEqualTo(42);
    assertThat(subscription.metadata.messageCount).isEqualTo(24);

    // TODO: b/486858674 - valueHolder should have been "VALUE_HOLDER" instead
    assertThat(subscription.metadata.valueHolder).isNull();

    // No topic specified, hence default to an empty string.
    assertThat(subscription.metadata.topicName).isEqualTo("");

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

    // TODO: b/486858674 - version should have been 1 instead
    assertThat(subscription.metadata.version).isEqualTo(0);

    assertThat(subscription.metadata.messageSizeBytes).isEqualTo(42);
    assertThat(subscription.metadata.messageCount).isEqualTo(24);

    // TODO: b/486858674 - valueHolder should have been "VALUE_HOLDER" instead
    assertThat(subscription.metadata.valueHolder).isNull();

    // No topic specified, hence default to an empty string.
    assertThat(subscription.metadata.topicName).isEqualTo("");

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

    // TODO: b/486858674 - version should have been 1 instead
    assertThat(subscription.metadata.version).isEqualTo(0);

    assertThat(subscription.metadata.messageSizeBytes).isEqualTo(42);
    assertThat(subscription.metadata.messageCount).isEqualTo(24);

    // TODO: b/486858674 - valueHolder should have been "VALUE_HOLDER" instead
    assertThat(subscription.metadata.valueHolder).isNull();

    // No topic specified, hence default to an empty string.
    assertThat(subscription.metadata.topicName).isEqualTo("");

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

    // TODO: b/486858674 - version should have been 1 instead
    assertThat(subscription.metadata.version).isEqualTo(0);

    assertThat(subscription.metadata.messageSizeBytes).isEqualTo(42);
    assertThat(subscription.metadata.messageCount).isEqualTo(24);

    // TODO: b/486858674 - valueHolder should have been "VALUE_HOLDER" instead
    assertThat(subscription.metadata.valueHolder).isNull();

    // No topic specified, hence default to an empty string.
    assertThat(subscription.metadata.topicName).isEqualTo("");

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
  public void createRpcServer_validArguments_noErrors() throws Exception {
    initComms();

    var server =
        mGatewayClient.createRpcServer(
            "server-unit-name",
            new UnitType("package.name", "ServiceBundle", "TypeName"),
            "metadata".getBytes(),
            /* appMetadataVersion= */ 1,
            /* gRpcServerImplementation= */ new SunroofGrpcImpl());

    server.shutdown();
    mGatewayClient.unregisterRpcServer("server-unit-name");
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
    mGatewayClient.unregisterRpcServer("server-unit-name");
  }

  @Test
  public void connectToRpcServerByName_canDoStreamingRpcCalls() throws Exception {
    initComms();
    var server =
        mGatewayClient.createRpcServer(
            "streaming-server-unit-name",
            new UnitType("package.name", "ServiceBundle", "TypeName"),
            "metadata".getBytes(),
            /* appMetadataVersion= */ 1,
            /* gRpcServerImplementation= */ new TestUnaryAndStreamingServiceImpl());

    var channel =
        mGatewayClient.connectToRpcServerByName(
            /* sdvVmName= */ null,
            "google.sdv.gateway.client",
            "SdvGatewayClientTest",
            "streaming-server-unit-name");
    var blockingRpcStub = TestUnaryAndStreamingServiceGrpc.newBlockingStub(channel);

    // verify that unary calls work.
    assertThat(blockingRpcStub.doUnaryCall(TestRequest.newBuilder().setRequest("#42").build()))
        .isEqualTo(TestResponse.newBuilder().setResponse("Unary response for #42").build());

    // verify that client streaming calls work.
    var asyncRpcStub = TestUnaryAndStreamingServiceGrpc.newStub(channel);
    var responseReceived = new AtomicBoolean(false);
    var lock = new ReentrantLock();
    var condition = lock.newCondition();

    var responseObserver =
        new StreamObserver<TestResponse>() {
          @Override
          public void onNext(TestResponse value) {
            assertThat(value)
                .isEqualTo(
                    TestResponse.newBuilder()
                        .setResponse("Client streaming response for 3 messages: #40 #41 #42")
                        .build());
            responseReceived.set(true);
          }

          @Override
          public void onError(Throwable t) {}

          @Override
          public void onCompleted() {
            lock.lock();
            condition.signal();
            lock.unlock();
          }
        };
    var requestObserver = asyncRpcStub.doClientStreamingCall(responseObserver);
    requestObserver.onNext(TestRequest.newBuilder().setRequest("#40").build());
    requestObserver.onNext(TestRequest.newBuilder().setRequest("#41").build());
    requestObserver.onNext(TestRequest.newBuilder().setRequest("#42").build());
    requestObserver.onCompleted();
    lock.lock();
    condition.await(1, TimeUnit.SECONDS);
    lock.unlock();
    assertThat(responseReceived.get()).isTrue();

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
}
