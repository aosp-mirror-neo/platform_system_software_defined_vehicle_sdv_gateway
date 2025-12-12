// Copyright 2025 Google LLC
package google.sdv.gateway.client;

import java.io.IOException;
import java.security.KeyStoreException;
import java.security.NoSuchAlgorithmException;
import java.security.cert.CertificateException;
import javax.net.ssl.X509TrustManager;

class SdvGatewayTrustManagerFactory {

  private final WrapperX509TrustManager mBaseTrustManager;
  private final Base32Encoder mBase32Encoder;

  public SdvGatewayTrustManagerFactory() {
    this.mBaseTrustManager = new WrapperX509TrustManager();
    this.mBase32Encoder = new Base32Encoder();
  }

  void updatePemCertChain(String certChainPem)
      throws KeyStoreException, CertificateException, IOException, NoSuchAlgorithmException {
    this.mBaseTrustManager.updatePemCertChain(certChainPem);
  }

  /** Creates a Trust Manager checking that server certificate is issued by the specified VM. */
  public X509TrustManager createIssuerVerifyingTrustManager(String vmName) {
    if (vmName == null) {
      throw new IllegalArgumentException("VM name can't be null");
    }
    String expectedIssuer = "CN=" + mBase32Encoder.base32DnsSec(vmName);
    return new IssuerVerifyingWrapperX509TrustManager(mBaseTrustManager, expectedIssuer);
  }

  public X509TrustManager createServerTrustManager() {
    return mBaseTrustManager;
  }
}
