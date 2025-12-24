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

import io.grpc.Grpc;
import io.grpc.Metadata;
import io.grpc.ServerCall;
import io.grpc.ServerCallHandler;
import io.grpc.ServerInterceptor;
import io.grpc.Status;
import java.security.cert.Certificate;
import java.security.cert.CertificateParsingException;
import java.security.cert.X509Certificate;
import java.util.Collection;
import java.util.List;
import javax.net.ssl.SSLPeerUnverifiedException;
import javax.net.ssl.SSLSession;
import javax.security.auth.x500.X500Principal;

/**
 * HeaderServerInterceptor checks if the calling client is authorized to communicate with the
 * server. The interceptor extracts the custom FQIN header and the SAN certificate field and calls
 * the native authorization check.
 */
class HeaderServerInterceptor implements ServerInterceptor {
  private static final Metadata.Key<String> CUSTOM_HEADER_KEY =
      Metadata.Key.of("x-sdv-fqin", Metadata.ASCII_STRING_MARSHALLER);
  private static final int DNS_SAN = 2;
  private static final String FQIN_VM_NAME_SEPARATOR = ":";

  private final String serviceUnitName;

  /** Creates a new HeaderServerInterceptor for an RPC server with specified service unit name. */
  public HeaderServerInterceptor(String serviceUnitName) {
    if (serviceUnitName == null) {
      throw new IllegalArgumentException("serviceUnitName cannot be null");
    }
    this.serviceUnitName = serviceUnitName;
  }

  @Override
  public <ReqT, RespT> ServerCall.Listener<ReqT> interceptCall(
      ServerCall<ReqT, RespT> call,
      final Metadata requestHeaders,
      ServerCallHandler<ReqT, RespT> next) {
    String clientFqin = requestHeaders.get(CUSTOM_HEADER_KEY);
    String subjectAltName = getPeerSubjectAlternativeName(call);

    String errorMessage = null;
    boolean isAuthorized = false;
    try {
      isAuthorized =
          JniClient.nativeVerifyRpcClientAuthorization(subjectAltName, clientFqin, serviceUnitName);
    } catch (SdvGatewayRuntimeException e) {
      // The authorization check did not occur, likely due to an internal error. Return the error
      // message in the response to the client.
      errorMessage = e.getMessage();
    }

    if (isAuthorized) {
      SSLSession sslSession = getSslSession(call);
      // For TLS session we need to check whether the issuer of the cert is
      // matching the client's VM.
      if (sslSession != null) {
        String vmName = getVmNameOfFqin(clientFqin);
        if (vmName == null) {
          isAuthorized = false;
        } else {
          Base32Encoder encoder = new Base32Encoder();
          String expectedIssuer = "CN=" + encoder.base32DnsSec(vmName);
          String issuerName = getPeerIssuerName(sslSession);
          isAuthorized = expectedIssuer.equals(issuerName);
        }
      }
    }

    if (isAuthorized) {
      return next.startCall(call, requestHeaders);
    } else {
      Status status =
          Status.PERMISSION_DENIED.withDescription(
              errorMessage == null ? "Client is not authorized" : errorMessage);
      call.close(status, new Metadata());
      return new ServerCall.Listener<ReqT>() {};
    }
  }

  /**
   * Returns the first (DNS) SAN value contained in the first peer certificate. Returns null on
   * error or if TLS is not enabled. The leaf certificate should contains the SAN field.
   */
  private <ReqT, RespT> String getPeerSubjectAlternativeName(ServerCall<ReqT, RespT> serverCall) {
    SSLSession sslSession = serverCall.getAttributes().get(Grpc.TRANSPORT_ATTR_SSL_SESSION);
    if (sslSession == null) {
      return null;
    }
    try {
      Certificate[] certs = sslSession.getPeerCertificates();
      if (certs == null || certs.length == 0) {
        return null;
      }
      X509Certificate cert = (X509Certificate) certs[0];
      if (cert == null) {
        return null;
      }
      Collection<List<?>> names = cert.getSubjectAlternativeNames();
      if (names == null) {
        return null;
      }
      String principalName = null;
      for (List<?> name : names) {
        if (DNS_SAN == (Integer) name.get(0)) {
          principalName = (String) name.get(1);
          break;
        }
      }
      return principalName;
    } catch (SSLPeerUnverifiedException | CertificateParsingException ex) {
      return null;
    }
  }

  /** Gets SSL session of a transport. */
  private <ReqT, RespT> SSLSession getSslSession(ServerCall<ReqT, RespT> serverCall) {
    return serverCall.getAttributes().get(Grpc.TRANSPORT_ATTR_SSL_SESSION);
  }

  /**
   * Returns the issuer name value contained in the first peer certificate. Returns null on error or
   * if TLS is not enabled.
   */
  private String getPeerIssuerName(SSLSession sslSession) {
    if (sslSession == null) {
      return null;
    }
    try {
      Certificate[] certs = sslSession.getPeerCertificates();
      if (certs == null || certs.length == 0) {
        return null;
      }
      X509Certificate cert = (X509Certificate) certs[0];
      if (cert == null) {
        return null;
      }
      X500Principal name = cert.getIssuerX500Principal();
      if (name == null) {
        return null;
      }
      return name.getName();
    } catch (SSLPeerUnverifiedException ex) {
      return null;
    }
  }

  /** Extracts the VM name out of the FQIN string. */
  private String getVmNameOfFqin(String fqin) {
    if (fqin == null) {
      return null;
    }

    int separatorIndex = fqin.indexOf(FQIN_VM_NAME_SEPARATOR);
    if (separatorIndex != -1) {
      return fqin.substring(0, separatorIndex);
    } else {
      return null;
    }
  }
}
