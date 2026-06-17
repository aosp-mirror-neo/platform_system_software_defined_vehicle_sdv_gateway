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

import android.annotation.Hide;

import java.security.cert.CertificateException;
import java.security.cert.X509Certificate;
import java.util.Objects;

import javax.net.ssl.X509TrustManager;
import javax.security.auth.x500.X500Principal;

@Hide
public final class IssuerVerifyingWrapperX509TrustManager implements X509TrustManager {
  private final X509TrustManager mBaseTrustManager;
  private final String mExpectedIssuer;

  public IssuerVerifyingWrapperX509TrustManager(
      X509TrustManager baseTrustManager, String expectedIssuer) {
    if (baseTrustManager == null) {
      throw new IllegalArgumentException("baseTrustManager cannot be null");
    }
    if (expectedIssuer == null) {
      throw new IllegalArgumentException("expectedIssuer cannot be null");
    }
    this.mBaseTrustManager = baseTrustManager;
    this.mExpectedIssuer = expectedIssuer;
  }

  @Override
  public void checkClientTrusted(X509Certificate[] chain, String authType)
      throws CertificateException {
    mBaseTrustManager.checkClientTrusted(chain, authType);
    checkNoIntermediateCerts(chain);
  }

  @Override
  public void checkServerTrusted(X509Certificate[] chain, String authType)
      throws CertificateException {
    mBaseTrustManager.checkServerTrusted(chain, authType);
    checkNoIntermediateCerts(chain);
    verifyCertIssuer(chain[0]);
  }

  @Override
  public X509Certificate[] getAcceptedIssuers() {
    return mBaseTrustManager.getAcceptedIssuers();
  }

  private void checkNoIntermediateCerts(X509Certificate[] chain) throws CertificateException {
    if (chain == null || chain.length < 1) {
      throw new CertificateException("Certificate chain should be non-empty");
    }
    if (chain.length > 2) {
      throw new CertificateException("Intermediate certificates are not allowed in the chain");
    }
    if (chain.length == 2) {
      X509Certificate lastCert = chain[1];
      if (!lastCert.getSubjectX500Principal().equals(lastCert.getIssuerX500Principal())) {
        throw new CertificateException("Intermediate certificates are not allowed in the chain");
      }
    }
  }

  private void verifyCertIssuer(X509Certificate certificate) throws CertificateException {
    X500Principal issuer = certificate.getIssuerX500Principal();
    if (issuer == null) {
      throw new CertificateException("Could not extract cert issuer");
    }
    String issuerName = issuer.getName();
    if (!Objects.equals(issuerName, mExpectedIssuer)) {
      throw new CertificateException(
          "Issuer " + issuerName + " not matching the expected issuer: " + mExpectedIssuer);
    }
  }
}
