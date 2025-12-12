// Copyright 2025 Google LLC
package google.sdv.gateway.client;

import io.grpc.CallOptions;
import io.grpc.Channel;
import io.grpc.ClientCall;
import io.grpc.ClientInterceptor;
import io.grpc.ForwardingClientCall.SimpleForwardingClientCall;
import io.grpc.Metadata;
import io.grpc.MethodDescriptor;

/**
 * HeaderClientInterceptor intercepts requests and merges the headers of the requests with a header
 * metadata set in the constructor. The custom headers is required by the server to verify if the
 * client is authorized.
 */
class HeaderClientInterceptor implements ClientInterceptor {
  private static final Metadata.Key<String> CUSTOM_HEADER_KEY =
      Metadata.Key.of("x-sdv-fqin", Metadata.ASCII_STRING_MARSHALLER);
  private final String mCustomHeaderValue;

  public HeaderClientInterceptor(String customHeaderValue) {
    this.mCustomHeaderValue = customHeaderValue;
  }

  @Override
  public <ReqT, RespT> ClientCall<ReqT, RespT> interceptCall(
      MethodDescriptor<ReqT, RespT> method, CallOptions callOptions, Channel next) {
    return new SimpleForwardingClientCall<ReqT, RespT>(next.newCall(method, callOptions)) {
      @Override
      public void start(Listener<RespT> responseListener, Metadata headers) {
        // Put the custom header in the request.
        headers.put(CUSTOM_HEADER_KEY, mCustomHeaderValue);
        super.start(responseListener, headers);
      }
    };
  }
}
