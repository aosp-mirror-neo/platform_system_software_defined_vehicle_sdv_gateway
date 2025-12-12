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
