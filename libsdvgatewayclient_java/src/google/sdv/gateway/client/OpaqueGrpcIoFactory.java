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

import io.grpc.BindableService;
import io.grpc.ChannelCredentials;
import io.grpc.Grpc;
import io.grpc.InsecureChannelCredentials;
import io.grpc.InsecureServerCredentials;
import io.grpc.ManagedChannel;
import io.grpc.Server;
import io.grpc.ServerCredentials;
import io.grpc.TlsChannelCredentials;
import io.grpc.TlsServerCredentials;
import io.grpc.okhttp.OkHttpServerBuilder;

import java.io.IOException;
import java.util.concurrent.atomic.AtomicReference;

/** gRPC IO implementation of the OpaqueRpcFactory for use in the SdvGatewayClient. */
class OpaqueGrpcIoFactory
    implements SdvGatewayClientWithOpaqueRpc.OpaqueRpcFactory<
        Server, BindableService, ManagedChannel> {
  private final AtomicReference<HeaderClientInterceptor> mHeaderClientInterceptor =
      new AtomicReference<HeaderClientInterceptor>();

  @Override
  public void setFqin(String fqin) throws SdvGatewayRuntimeException {
    mHeaderClientInterceptor.set(new HeaderClientInterceptor(fqin));
  }

  @Override
  public void checkRpcConnectPreconditions() throws SdvGatewayRuntimeException {
    if (mHeaderClientInterceptor.get() == null) {
      throw new SdvGatewayRuntimeException(
          SdvGatewayStatusCode.FAILED_PRECONDITION, "ServiceFqin missing. Client not initialized?");
    }
  }

  @Override
  public SdvGatewayClientWithOpaqueRpc.OpaqueRpcServer<Server> createOpaqueRpcServer(
      BindableService gRpcServerImplementation,
      SdvGatewayClientWithOpaqueRpc.OpaqueCredentialsParams serverCredentialsParams,
      String serviceUnitName)
      throws SdvGatewayRuntimeException, IOException {
    ServerCredentials serverCredentials = null;
    if (serverCredentialsParams == null) {
      serverCredentials = InsecureServerCredentials.create();
    } else {
      try {
        TlsServerCredentials.Builder builder = TlsServerCredentials.newBuilder();
        builder.trustManager(serverCredentialsParams.trustManager);
        builder.keyManager(serverCredentialsParams.certChain, serverCredentialsParams.privateKey);
        builder.clientAuth(TlsServerCredentials.ClientAuth.REQUIRE);
        serverCredentials = builder.build();
      } catch (IllegalArgumentException e) {
        throw new SdvGatewayRuntimeException(
            SdvGatewayStatusCode.INVALID_ARGUMENT, "Failed to build server credentials: " + e);
      }
    }

    // Setting the port as 0 causes the server to obtain a port number
    // dynamically assigned.
    final int bindAnyPort = 0;
    final Server server =
        OkHttpServerBuilder.forPort(bindAnyPort, serverCredentials)
            .intercept(new HeaderServerInterceptor(serviceUnitName))
            .addService(gRpcServerImplementation)
            .build()
            .start();

    final var opaqueRpcServer = new SdvGatewayClientWithOpaqueRpc.OpaqueRpcServer<Server>();
    opaqueRpcServer.server = server;
    opaqueRpcServer.listeningPort = server.getPort();
    return opaqueRpcServer;
  }

  @Override
  public ManagedChannel createOpaqueRpcClientChannel(
      String host,
      int listeningPort,
      SdvGatewayClientWithOpaqueRpc.OpaqueCredentialsParams opaqueCredentialsParams)
      throws SdvGatewayRuntimeException, IOException {
    HeaderClientInterceptor interceptor = mHeaderClientInterceptor.get();
    if (interceptor == null) {
      throw new SdvGatewayRuntimeException(
          SdvGatewayStatusCode.FAILED_PRECONDITION, "ServiceFqin missing. Client not initialized?");
    }

    ManagedChannel channel = null;
    if (opaqueCredentialsParams != null) {
      try {
        TlsChannelCredentials.Builder builder = TlsChannelCredentials.newBuilder();
        builder.trustManager(opaqueCredentialsParams.trustManager);
        builder.keyManager(opaqueCredentialsParams.certChain, opaqueCredentialsParams.privateKey);
        ChannelCredentials channelCredentials = builder.build();

        channel =
            Grpc.newChannelBuilderForAddress(host, listeningPort, channelCredentials)
                .intercept(interceptor)
                .overrideAuthority(opaqueCredentialsParams.subjectAlternativeName)
                .build();
      } catch (IllegalArgumentException e) {
        throw new SdvGatewayRuntimeException(
            SdvGatewayStatusCode.INVALID_ARGUMENT, "Failed to build channel credentials: " + e);
      }
    } else {
      channel =
          Grpc.newChannelBuilderForAddress(host, listeningPort, InsecureChannelCredentials.create())
              .intercept(interceptor)
              .build();
    }
    return channel;
  }
}
