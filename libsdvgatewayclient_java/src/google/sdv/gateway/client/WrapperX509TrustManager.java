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

import java.io.ByteArrayInputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.security.KeyStore;
import java.security.KeyStoreException;
import java.security.NoSuchAlgorithmException;
import java.security.cert.Certificate;
import java.security.cert.CertificateException;
import java.security.cert.CertificateFactory;
import java.security.cert.X509Certificate;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.atomic.AtomicReference;

import javax.net.ssl.TrustManager;
import javax.net.ssl.TrustManagerFactory;
import javax.net.ssl.X509TrustManager;

/**
 * Wraps an X509TrustManager and recreates the inner X509TrustManager when the certificate chain is
 * updated.
 */
final class WrapperX509TrustManager implements X509TrustManager {
  private static final String BEGIN_CERTIFICATE_MARKER = "-----BEGIN CERTIFICATE-----";

  private final AtomicReference<X509TrustManager> mTrustManagerRef =
      new AtomicReference<X509TrustManager>();

  /**
   * Updates the PEM certificate chain exposed by the trust manager. In case of error the old trust
   * manager remains unchanged.
   *
   * @param certChainPem the certificate chain to use.
   */
  public void updatePemCertChain(String certChainPem)
      throws KeyStoreException, CertificateException, IOException, NoSuchAlgorithmException {
    List<Certificate> certificates = parsePemCertificates(certChainPem);
    if (certificates.isEmpty()) {
      throw new SdvGatewayRuntimeException(
          SdvGatewayStatusCode.INTERNAL,
          "Parsed 0 certificates from certChainPem: " + certChainPem);
    }

    KeyStore keyStore = KeyStore.getInstance(KeyStore.getDefaultType());
    // Initialize an empty keystore, we manually add the certificates
    keyStore.load(/*stream*/ null, /*password*/ null);
    int certIndex = 0;
    for (Certificate certificate : certificates) {
      keyStore.setCertificateEntry("cert" + certIndex, certificate);
      certIndex++;
    }

    TrustManagerFactory trustManagerFactory =
        TrustManagerFactory.getInstance(TrustManagerFactory.getDefaultAlgorithm());
    trustManagerFactory.init(keyStore);
    for (TrustManager trustManager : trustManagerFactory.getTrustManagers()) {
      if (trustManager instanceof X509TrustManager) {
        mTrustManagerRef.set((X509TrustManager) trustManager);
        break;
      }
    }
  }

  @Override
  public void checkClientTrusted(X509Certificate[] chain, String authType)
      throws CertificateException {
    X509TrustManager trustManager = mTrustManagerRef.get();
    trustManager.checkClientTrusted(chain, authType);
  }

  @Override
  public void checkServerTrusted(X509Certificate[] chain, String authType)
      throws CertificateException {
    X509TrustManager trustManager = mTrustManagerRef.get();
    trustManager.checkServerTrusted(chain, authType);
  }

  @Override
  public X509Certificate[] getAcceptedIssuers() {
    X509TrustManager trustManager = mTrustManagerRef.get();
    return trustManager.getAcceptedIssuers();
  }

  private static List<Certificate> parsePemCertificates(String pemString)
      throws CertificateException {
    List<Certificate> certificates = new ArrayList<>();
    CertificateFactory certificateFactory = CertificateFactory.getInstance("X.509");

    for (String pemBlock : pemString.split(BEGIN_CERTIFICATE_MARKER)) {
      if (pemBlock.trim().isEmpty()) {
        continue;
      }

      String pemCert = (BEGIN_CERTIFICATE_MARKER + pemBlock).trim();
      Certificate certificate =
          certificateFactory.generateCertificate(
              new ByteArrayInputStream(pemCert.getBytes(StandardCharsets.UTF_8)));
      certificates.add(certificate);
    }
    return certificates;
  }
}
