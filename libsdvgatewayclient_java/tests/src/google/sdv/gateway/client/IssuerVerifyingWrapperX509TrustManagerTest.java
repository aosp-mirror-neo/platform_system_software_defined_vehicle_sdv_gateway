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
import static org.mockito.Mockito.mock;
import static org.mockito.Mockito.when;

import androidx.test.runner.AndroidJUnit4;
import java.io.ByteArrayInputStream;
import java.nio.charset.StandardCharsets;
import java.security.KeyStore;
import java.security.cert.CertificateException;
import java.security.cert.CertificateFactory;
import java.security.cert.X509Certificate;
import javax.net.ssl.TrustManagerFactory;
import javax.net.ssl.X509TrustManager;
import javax.security.auth.x500.X500Principal;
import org.junit.Test;
import org.junit.runner.RunWith;

@RunWith(AndroidJUnit4.class)
public final class IssuerVerifyingWrapperX509TrustManagerTest {

  private static final String ROOT_PEM = """
      -----BEGIN CERTIFICATE-----
      MIIC5DCCAcygAwIBAgIUPh8NFbAu+0WIVf2Ry2KGNXEopDgwDQYJKoZIhvcNAQEL
      BQAwETEPMA0GA1UEAwwGUm9vdENBMCAXDTI2MDUwNjExMzczMloYDzIxMjYwNDEy
      MTEzNzMyWjARMQ8wDQYDVQQDDAZSb290Q0EwggEiMA0GCSqGSIb3DQEBAQUAA4IB
      DwAwggEKAoIBAQCakUn36oriI2ldl3oTLecWz4I64Kn40zBTCu/0O2ikG92dzDMo
      XWFG+EzFXysbAbN7e1NaODm6k87hJusjIfMmugr9PlzLRfLKFLfBHOmOxqV9VbvR
      Su9snOVrnBOoi9PPkY8IqDxP6rY0qDfp0yBndIrYBxeYxNPIidjoQJXcgO1zQ1ah
      nnFSz+QhbtqHJbP/BzDAxS9su/xYBsKi7iEoT/UIjTJpieu2GHA/0QGad8zsgtyI
      LxnYw4Xmj3TGsQ7QLGNS6S1zIANGiO8JIqTYWvnwdJ+0DPMqcfBYAA8pDM04zRMJ
      36WV+XnXbPioHk8H0hcohnLCi+7VALbioY3lAgMBAAGjMjAwMA8GA1UdEwEB/wQF
      MAMBAf8wHQYDVR0OBBYEFLA/aeEK0JzAJw8H5Bohv0mysLR3MA0GCSqGSIb3DQEB
      CwUAA4IBAQCPHYWK4hpFUB2RPGHYp7hRa/z7LKvrRWOdcGywe4z4vKCyYAHOQq1+
      NvqwQbU8uuVFRUINFL08/0NNSpgXePTa7SH0HWYFS0VhwT0Yn8T7xhb3eblpo+vA
      p8YHPpoTfJsndlboJbgafSqEu3ovm5bU699nP1TFlQs/MOw5qSo9LU30LLbZzl0E
      zkY15DXxjb1TuZOJqG7fKqz9APPvIMcf6FarnFSqsL9iW7m9kvnrM2I93ELDft/R
      munknDQ6x9Gyo6O7nV4qz3a6qCQRlBV8zctoWIU7tnDPU/1LOo+DhWb7G8mrClF9
      yMcPCy6wV5l/t1ozonCL/IQFxXN1hIrD
      -----END CERTIFICATE-----
      """;

  private static final String INTER_PEM = """
      -----BEGIN CERTIFICATE-----
      MIIDDTCCAfWgAwIBAgIUDsy0yJEGH0SbX1TK0z2rVnN8Lt4wDQYJKoZIhvcNAQEL
      BQAwETEPMA0GA1UEAwwGUm9vdENBMCAXDTI2MDUwNjExMzczMloYDzIxMjYwNDEy
      MTEzNzMyWjAZMRcwFQYDVQQDDA5JbnRlcm1lZGlhdGVDQTCCASIwDQYJKoZIhvcN
      AQEBBQADggEPADCCAQoCggEBAMB6yKG3aBHe18Mxdc0vZGIEbLPLse0PShbOaxsj
      GJFJzGytSUvOjSk0HoIlpvBAFpunJWPRiPOzpcgfSW5UwmmrF5c6pZA4vDZmBTZU
      lRbK2hrc2WHkVmVf1XGQ3kIQILZXWyEazzscaHeCAU+4RrALcqL+W9/BvhFZX6pr
      tb3H/f1SpE7Md5cyNq4VrddWRxRsECctwnFPu8YP/7jOAyh+TIJFnAcB0GgIBtdg
      7ZzD2vwJ6TBkv+Xn2Q3Jzi3kbcs1m9wKYGu+12G1SPs72qdTeV645LTmX6qNwWZf
      gnWlAf7oNdZLpC9jorDcZ1kLZXI1y2a+QrJ9/Pf1++rwLC0CAwEAAaNTMFEwDwYD
      VR0TAQH/BAUwAwEB/zAdBgNVHQ4EFgQU5e6Ll1v7S8FqJI9Yt2iTP2v5W3YwHwYD
      VR0jBBgwFoAUsD9p4QrQnMAnDwfkGiG/SbKwtHcwDQYJKoZIhvcNAQELBQADggEB
      AAvy0BhDlw3gIlgyljTHSmhEfZ+2KVAum9KqDCThwoLIlzLmmlmGeXqRUShXkzjN
      Y+/jNF45jeTjBmi68pooHGDeP7llz7pEob0MhNpVBLahufAx2XY7mxoAuDXH0kOp
      IXSSDpb81+sgW0GlKRt4d2xSmsW848DiEWaxuje+ZTwyzhnh4+PLf6gHGzCsH7PO
      qNIa/laDUJL2hdvppN9DMspideGjOqJPKeY/Q19BqhkQlEVqtrwjiHmAEwlHOQdd
      kghWRraUcijHTKgci5Qub5wc+vd49z5IwbfqoKaZbiEyd9gH77wNdiHFU3bU1DqP
      5m7/fE40V+Cslke8AJ1asFI=
      -----END CERTIFICATE-----
      """;

  private static final String LEAF_INTER_PEM = """
      -----BEGIN CERTIFICATE-----
      MIIC/zCCAeegAwIBAgIUdNmsf/YtNGVlrDzoGmtVQ5NqsBgwDQYJKoZIhvcNAQEL
      BQAwGTEXMBUGA1UEAwwOSW50ZXJtZWRpYXRlQ0EwIBcNMjYwNTA2MTEzNzMyWhgP
      MjEyNjA0MTIxMTM3MzJaMBQxEjAQBgNVBAMMCUxlYWZJbnRlcjCCASIwDQYJKoZI
      hvcNAQEBBQADggEPADCCAQoCggEBALLHaFpTwaqDbcq0J2F6rngDoBj9l4j7q5e7
      0YU027M5rnCne+GArXzkXrok4k8QM7pR0q5L+3WNhrhFDlVv+Dw07N9j0phGzWO1
      0FBJ07XvCJ26HhWde6rgzNcUP7xTY49l0LoHp4zfkoBvNbooUbOlraWWy7fQVjJQ
      vuOFggf9wsOs7OQKe21Oj9h5GmCvs1B9Jx0ySAHxyvQPDQhUDyJkh2MdgD7Mn4LU
      n3UJvx4JrtjEj7w60371GGKPlIKtGyXv9wQ7mGSmd+63nWWzC84dYCGSOFKEO8Vw
      VyyZEuDKEc0WAxvzwbbMcLKtI34vNL/2ieH+uGLOhIY1q4fLp/ECAwEAAaNCMEAw
      HQYDVR0OBBYEFHVJQkhvs8gTp4n2Ryg06fDVy12BMB8GA1UdIwQYMBaAFOXui5db
      +0vBaiSPWLdokz9r+Vt2MA0GCSqGSIb3DQEBCwUAA4IBAQCxDAFhpenQt0brufm/
      uD1aFxRv0FBLfT7hQUIlljcy7HCjL4CwuEgAiPZH/4OQbhLgQD5zAqaOtE1v+jb1
      jG5U2yGO+Y/ZixbAZZn2a8+IO2wRfYdb94MN0rweH9++Gmvn5gi2ayteLFjz4Ney
      2d2dDJmWad9pZEORL8qe5bdAxKyUnuYUyggTW5e3S3AJrbCOxL1I3kmf8q7XMcOU
      EvQZuVZJGEhlthwD9wbjK5rsWyrQcs9tDCGWLtLc/K0jvH9yEGZ7DRYif0wAU7u+
      Wos8Kia+46pPtbxzTyVigptlwntZL484ZhOAW0b3B4qYWhU3v8PFN/vR+ge0wMLz
      D3ng
      -----END CERTIFICATE-----
      """;

  private static final String LEAF_ROOT_PEM = """
      -----BEGIN CERTIFICATE-----
      MIIC9jCCAd6gAwIBAgIUDsy0yJEGH0SbX1TK0z2rVnN8Lt8wDQYJKoZIhvcNAQEL
      BQAwETEPMA0GA1UEAwwGUm9vdENBMCAXDTI2MDUwNjExMzczM1oYDzIxMjYwNDEy
      MTEzNzMzWjATMREwDwYDVQQDDAhMZWFmUm9vdDCCASIwDQYJKoZIhvcNAQEBBQAD
      ggEPADCCAQoCggEBAI1t6XryCKD3IPtQpkMyMp63xjwmqas+FzPcDGKvjPkVZ3YQ
      V42HdiDA2aa2B1Yvuu9PAgVh3FxE6txzpKmA0xghcw+wN3DcGvqgT3ssFZSgvdH5
      MKu31TlcwzRN2xJtCIdA5lJJ40I5ZJLFaOiNH4HRaPnwORkgFN+Wnp3bpJrtpfVS
      p1ueLDpm+ylEBxAmmskq9EmMa9XI9/DW8M8wZtCKzY4xHO5ikyaq9HgHvGPD5pTs
      EnNoc4lL0D0LQQ2iKNIfAY0o/gHVcurkBlW6SOKO5vfz13i4XiAMp5KhICsof0RA
      r9nZGCLKrIBPoDpm3pw2F8XnTN4NDXyOSQt20ZcCAwEAAaNCMEAwHQYDVR0OBBYE
      FKuZePu5gQy/YCH8b3Pda1ONi7hjMB8GA1UdIwQYMBaAFLA/aeEK0JzAJw8H5Boh
      v0mysLR3MA0GCSqGSIb3DQEBCwUAA4IBAQCQVJgbY2rRpJKr01qy3zf3CMJ8z6F8
      VzRuRw6C5KaXhhiCfLBACfD69wAKo9tN03eJB/hq5VGyT71ShNNMxtppdMa5aQkn
      IFFdm3+rXEJ5Ih0IM5OHA5A6Klq9yFdggQpXvH1HXalRVYP2/ZL6piYM3ZhlpL9E
      cJpZbhe41siN6l8dZ+ib3ubkBfCuIJu3T3a2nskr9r517vznyfSVJQbOdE7pPlON
      ehVvNCL/mYpVn9A3w3mUqQlgscN4O0InPTRbCp/ZajSwCYMLyVF7P2TR+2kfdun+
      NkwaQquKlfyyMkrFX2seG03OkSvTgrny2Sd2Ip8bEpYWUQyCDPCIaOaW
      -----END CERTIFICATE-----
      """;

  @Test
  public void checkServerTrusted_withOnlyLeaf_succeeds() throws Exception {
    X509Certificate leaf = mock(X509Certificate.class);
    X500Principal issuer = new X500Principal("CN=ExpectedIssuer");
    when(leaf.getIssuerX500Principal()).thenReturn(issuer);

    X509Certificate[] chain = new X509Certificate[] {leaf};

    X509TrustManager mockBase = mock(X509TrustManager.class);
    IssuerVerifyingWrapperX509TrustManager trustManager =
        new IssuerVerifyingWrapperX509TrustManager(mockBase, "CN=ExpectedIssuer");

    trustManager.checkServerTrusted(chain, "RSA");
    // Expect no exception
  }

  @Test
  public void checkServerTrusted_withLeafAndRoot_succeeds() throws Exception {
    X509Certificate leaf = mock(X509Certificate.class);
    X509Certificate root = mock(X509Certificate.class);

    X500Principal leafIssuer = new X500Principal("CN=ExpectedIssuer");
    X500Principal rootSubject = new X500Principal("CN=ExpectedIssuer");
    X500Principal rootIssuer = new X500Principal("CN=ExpectedIssuer"); // Self-signed

    when(leaf.getIssuerX500Principal()).thenReturn(leafIssuer);
    when(root.getSubjectX500Principal()).thenReturn(rootSubject);
    when(root.getIssuerX500Principal()).thenReturn(rootIssuer);

    X509Certificate[] chain = new X509Certificate[] {leaf, root};

    X509TrustManager mockBase = mock(X509TrustManager.class);
    IssuerVerifyingWrapperX509TrustManager trustManager =
        new IssuerVerifyingWrapperX509TrustManager(mockBase, "CN=ExpectedIssuer");

    trustManager.checkServerTrusted(chain, "RSA");
    // Expect no exception
  }

  @Test
  public void checkServerTrusted_withIntermediateLength3_throwsCertificateException()
      throws Exception {
    X509Certificate leaf = mock(X509Certificate.class);
    X509Certificate intermediate = mock(X509Certificate.class);
    X509Certificate root = mock(X509Certificate.class);

    X500Principal leafIssuer = new X500Principal("CN=ExpectedIssuer");
    when(leaf.getIssuerX500Principal()).thenReturn(leafIssuer);

    X509Certificate[] chain = new X509Certificate[] {leaf, intermediate, root};

    X509TrustManager mockBase = mock(X509TrustManager.class);
    IssuerVerifyingWrapperX509TrustManager trustManager =
        new IssuerVerifyingWrapperX509TrustManager(mockBase, "CN=ExpectedIssuer");

    CertificateException exception = assertThrows(
        CertificateException.class,
        () -> {
          trustManager.checkServerTrusted(chain, "RSA");
        });
    assertThat(exception)
        .hasMessageThat()
        .contains("Intermediate certificates are not allowed in the chain");
  }

  @Test
  public void checkServerTrusted_withIntermediateLength2_throwsCertificateException()
      throws Exception {
    X509Certificate leaf = mock(X509Certificate.class);
    X509Certificate intermediate = mock(X509Certificate.class);

    X500Principal leafIssuer = new X500Principal("CN=ExpectedIssuer");
    X500Principal intermediateSubject = new X500Principal("CN=ExpectedIssuer");
    X500Principal intermediateIssuer = new X500Principal("CN=OtherIssuer"); // Not self-signed

    when(leaf.getIssuerX500Principal()).thenReturn(leafIssuer);
    when(intermediate.getSubjectX500Principal()).thenReturn(intermediateSubject);
    when(intermediate.getIssuerX500Principal()).thenReturn(intermediateIssuer);

    X509Certificate[] chain = new X509Certificate[] {leaf, intermediate};

    X509TrustManager mockBase = mock(X509TrustManager.class);
    IssuerVerifyingWrapperX509TrustManager trustManager =
        new IssuerVerifyingWrapperX509TrustManager(mockBase, "CN=ExpectedIssuer");

    CertificateException exception = assertThrows(
        CertificateException.class,
        () -> {
          trustManager.checkServerTrusted(chain, "RSA");
        });
    assertThat(exception)
        .hasMessageThat()
        .contains("Intermediate certificates are not allowed in the chain");
  }

  @Test
  public void checkClientTrusted_withOnlyLeaf_succeeds() throws Exception {
    X509Certificate leaf = mock(X509Certificate.class);
    X509Certificate[] chain = new X509Certificate[] {leaf};

    X509TrustManager mockBase = mock(X509TrustManager.class);
    IssuerVerifyingWrapperX509TrustManager trustManager =
        new IssuerVerifyingWrapperX509TrustManager(mockBase, "CN=ExpectedIssuer");

    trustManager.checkClientTrusted(chain, "RSA");
    // Expect no exception
  }

  @Test
  public void checkClientTrusted_withLeafAndRoot_succeeds() throws Exception {
    X509Certificate leaf = mock(X509Certificate.class);
    X509Certificate root = mock(X509Certificate.class);

    X500Principal rootSubject = new X500Principal("CN=ExpectedIssuer");
    X500Principal rootIssuer = new X500Principal("CN=ExpectedIssuer"); // Self-signed

    when(root.getSubjectX500Principal()).thenReturn(rootSubject);
    when(root.getIssuerX500Principal()).thenReturn(rootIssuer);

    X509Certificate[] chain = new X509Certificate[] {leaf, root};

    X509TrustManager mockBase = mock(X509TrustManager.class);
    IssuerVerifyingWrapperX509TrustManager trustManager =
        new IssuerVerifyingWrapperX509TrustManager(mockBase, "CN=ExpectedIssuer");

    trustManager.checkClientTrusted(chain, "RSA");
    // Expect no exception
  }

  @Test
  public void checkClientTrusted_withIntermediateLength2_throwsCertificateException()
      throws Exception {
    X509Certificate leaf = mock(X509Certificate.class);
    X509Certificate intermediate = mock(X509Certificate.class);

    X500Principal leafIssuer = new X500Principal("CN=ExpectedIssuer");
    X500Principal intermediateSubject = new X500Principal("CN=ExpectedIssuer");
    X500Principal intermediateIssuer = new X500Principal("CN=OtherIssuer"); // Not self-signed

    when(leaf.getIssuerX500Principal()).thenReturn(leafIssuer);
    when(intermediate.getSubjectX500Principal()).thenReturn(intermediateSubject);
    when(intermediate.getIssuerX500Principal()).thenReturn(intermediateIssuer);

    X509Certificate[] chain = new X509Certificate[] {leaf, intermediate};

    X509TrustManager mockBase = mock(X509TrustManager.class);
    IssuerVerifyingWrapperX509TrustManager trustManager =
        new IssuerVerifyingWrapperX509TrustManager(mockBase, "CN=ExpectedIssuer");

    CertificateException exception = assertThrows(
        CertificateException.class,
        () -> {
          trustManager.checkClientTrusted(chain, "RSA");
        });
    assertThat(exception)
        .hasMessageThat()
        .contains("Intermediate certificates are not allowed in the chain");
  }

  @Test
  public void checkClientTrusted_withIntermediateLength3_throwsCertificateException()
      throws Exception {
    X509Certificate leaf = mock(X509Certificate.class);
    X509Certificate intermediate = mock(X509Certificate.class);
    X509Certificate root = mock(X509Certificate.class);

    X509Certificate[] chain = new X509Certificate[] {leaf, intermediate, root};

    X509TrustManager mockBase = mock(X509TrustManager.class);
    IssuerVerifyingWrapperX509TrustManager trustManager =
        new IssuerVerifyingWrapperX509TrustManager(mockBase, "CN=ExpectedIssuer");

    CertificateException exception = assertThrows(
        CertificateException.class,
        () -> {
          trustManager.checkClientTrusted(chain, "RSA");
        });
    assertThat(exception)
        .hasMessageThat()
        .contains("Intermediate certificates are not allowed in the chain");
  }

  @Test
  public void checkServerTrusted_withRealCertificateChain_succeeds() throws Exception {
    CertificateFactory factory = CertificateFactory.getInstance("X.509");
    X509Certificate root =
        (X509Certificate)
            factory.generateCertificate(
                new ByteArrayInputStream(ROOT_PEM.getBytes(StandardCharsets.UTF_8)));
    X509Certificate leaf =
        (X509Certificate)
            factory.generateCertificate(
                new ByteArrayInputStream(LEAF_ROOT_PEM.getBytes(StandardCharsets.UTF_8)));

    X509Certificate[] chain = new X509Certificate[] {leaf, root};

    X509TrustManager realBase = createRealTrustManager(ROOT_PEM);
    IssuerVerifyingWrapperX509TrustManager trustManager =
        new IssuerVerifyingWrapperX509TrustManager(realBase, "CN=RootCA");

    trustManager.checkServerTrusted(chain, "RSA");
    // Expect no exception
  }

  @Test
  public void checkServerTrusted_withLeafIntermediateRoot_throwsCertificateException()
      throws Exception {
    CertificateFactory factory = CertificateFactory.getInstance("X.509");
    X509Certificate root =
        (X509Certificate)
            factory.generateCertificate(
                new ByteArrayInputStream(ROOT_PEM.getBytes(StandardCharsets.UTF_8)));
    X509Certificate inter =
        (X509Certificate)
            factory.generateCertificate(
                new ByteArrayInputStream(INTER_PEM.getBytes(StandardCharsets.UTF_8)));
    X509Certificate leaf =
        (X509Certificate)
            factory.generateCertificate(
                new ByteArrayInputStream(LEAF_INTER_PEM.getBytes(StandardCharsets.UTF_8)));

    X509Certificate[] chain = new X509Certificate[] {leaf, inter, root};

    X509TrustManager realBase = createRealTrustManager(ROOT_PEM);
    IssuerVerifyingWrapperX509TrustManager trustManager =
        new IssuerVerifyingWrapperX509TrustManager(realBase, "CN=IntermediateCA");

    CertificateException exception =
        assertThrows(
            CertificateException.class,
            () -> {
              trustManager.checkServerTrusted(chain, "RSA");
            });
    assertThat(exception)
        .hasMessageThat()
        .contains("Intermediate certificates are not allowed in the chain");
  }

  @Test
  public void checkClientTrusted_withRealCertificateChain_succeeds() throws Exception {
    CertificateFactory factory = CertificateFactory.getInstance("X.509");
    X509Certificate root =
        (X509Certificate)
            factory.generateCertificate(
                new ByteArrayInputStream(ROOT_PEM.getBytes(StandardCharsets.UTF_8)));
    X509Certificate leaf =
        (X509Certificate)
            factory.generateCertificate(
                new ByteArrayInputStream(LEAF_ROOT_PEM.getBytes(StandardCharsets.UTF_8)));

    X509Certificate[] chain = new X509Certificate[] {leaf, root};

    X509TrustManager realBase = createRealTrustManager(ROOT_PEM);
    IssuerVerifyingWrapperX509TrustManager trustManager =
        new IssuerVerifyingWrapperX509TrustManager(realBase, "CN=RootCA");

    trustManager.checkClientTrusted(chain, "RSA");
    // Expect no exception
  }

  @Test
  public void checkClientTrusted_withLeafIntermediateRoot_throwsCertificateException()
      throws Exception {
    CertificateFactory factory = CertificateFactory.getInstance("X.509");
    X509Certificate root =
        (X509Certificate)
            factory.generateCertificate(
                new ByteArrayInputStream(ROOT_PEM.getBytes(StandardCharsets.UTF_8)));
    X509Certificate inter =
        (X509Certificate)
            factory.generateCertificate(
                new ByteArrayInputStream(INTER_PEM.getBytes(StandardCharsets.UTF_8)));
    X509Certificate leaf =
        (X509Certificate)
            factory.generateCertificate(
                new ByteArrayInputStream(LEAF_INTER_PEM.getBytes(StandardCharsets.UTF_8)));

    X509Certificate[] chain = new X509Certificate[] {leaf, inter, root};

    X509TrustManager realBase = createRealTrustManager(ROOT_PEM);
    IssuerVerifyingWrapperX509TrustManager trustManager =
        new IssuerVerifyingWrapperX509TrustManager(realBase, "CN=IntermediateCA");

    CertificateException exception =
        assertThrows(
            CertificateException.class,
            () -> {
              trustManager.checkClientTrusted(chain, "RSA");
            });
    assertThat(exception)
        .hasMessageThat()
        .contains("Intermediate certificates are not allowed in the chain");
  }

  private X509TrustManager createRealTrustManager(String trustedRootPem) throws Exception {
    KeyStore keyStore = KeyStore.getInstance(KeyStore.getDefaultType());
    keyStore.load(null, null);
    CertificateFactory factory = CertificateFactory.getInstance("X.509");
    X509Certificate root =
        (X509Certificate)
            factory.generateCertificate(
                new ByteArrayInputStream(trustedRootPem.getBytes(StandardCharsets.UTF_8)));
    keyStore.setCertificateEntry("root", root);

    TrustManagerFactory tmf =
        TrustManagerFactory.getInstance(TrustManagerFactory.getDefaultAlgorithm());
    tmf.init(keyStore);
    for (javax.net.ssl.TrustManager tm : tmf.getTrustManagers()) {
      if (tm instanceof X509TrustManager) {
        return (X509TrustManager) tm;
      }
    }
    throw new IllegalStateException("No X509TrustManager found");
  }
}
