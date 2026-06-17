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

import org.junit.Test;
import org.junit.runner.RunWith;

@RunWith(AndroidJUnit4.class)
public class ServiceFqinTest {

  @Test
  public void builder_buildsSuccessfully_whenAllFieldsSet() {
    ServiceFqin fqin =
        new ServiceFqin.Builder()
            .setSdvVmName("my-vm")
            .setSdvPackageName("com.example.pkg")
            .setServiceBundleName("MyBundle")
            .setServiceInstanceName("default")
            .build();

    assertThat(fqin.sdvVmName).isEqualTo("my-vm");
    assertThat(fqin.sdvPackageName).isEqualTo("com.example.pkg");
    assertThat(fqin.serviceBundleName).isEqualTo("MyBundle");
    assertThat(fqin.serviceInstanceName).isEqualTo("default");
  }

  @Test
  public void builder_throwsException_whenVmNameMissing() {
    ServiceFqin.Builder builder =
        new ServiceFqin.Builder()
            .setSdvPackageName("com.example.pkg")
            .setServiceBundleName("MyBundle")
            .setServiceInstanceName("default");

    assertThrows(IllegalStateException.class, builder::build);
  }

  @Test
  public void builder_throwsException_whenPackageNameMissing() {
    ServiceFqin.Builder builder =
        new ServiceFqin.Builder()
            .setSdvVmName("my-vm")
            .setServiceBundleName("MyBundle")
            .setServiceInstanceName("default");

    assertThrows(IllegalStateException.class, builder::build);
  }

  @Test
  public void builder_throwsException_whenServiceBundleNameMissing() {
    ServiceFqin.Builder builder =
        new ServiceFqin.Builder()
            .setSdvVmName("my-vm")
            .setSdvPackageName("com.example.pkg")
            .setServiceInstanceName("default");

    assertThrows(IllegalStateException.class, builder::build);
  }

  @Test
  public void builder_throwsException_whenServiceInstanceNameMissing() {
    ServiceFqin.Builder builder =
        new ServiceFqin.Builder()
            .setSdvVmName("my-vm")
            .setSdvPackageName("com.example.pkg")
            .setServiceBundleName("MyBundle");

    assertThrows(IllegalStateException.class, builder::build);
  }
}
