// Copyright 2025 Google LLC
package google.sdv.gateway.client;

import java.security.cert.CertificateException;
import java.security.cert.X509Certificate;
import java.util.Objects;
import javax.net.ssl.X509TrustManager;
import javax.security.auth.x500.X500Principal;

final class IssuerVerifyingWrapperX509TrustManager implements X509TrustManager {
  private final WrapperX509TrustManager mBaseTrustManager;
  private final String mExpectedIssuer;

  public IssuerVerifyingWrapperX509TrustManager(
      WrapperX509TrustManager baseTrustManager, String expectedIssuer) {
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
  }

  @Override
  public void checkServerTrusted(X509Certificate[] chain, String authType)
      throws CertificateException {
    mBaseTrustManager.checkServerTrusted(chain, authType);
    if (chain.length < 1) {
      throw new CertificateException("Certificate chain should be non-empty");
    }
    verifyCertIssuer(chain[0]);
  }

  @Override
  public X509Certificate[] getAcceptedIssuers() {
    return mBaseTrustManager.getAcceptedIssuers();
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
