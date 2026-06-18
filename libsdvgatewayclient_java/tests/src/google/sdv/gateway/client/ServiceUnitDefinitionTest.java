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
public class ServiceUnitDefinitionTest {

  @Test
  public void builder_buildsSuccessfully_withPublisherMetadata() {
    ServiceUnitIdentifier identifier =
        new ServiceUnitIdentifier(
            new ServiceFqin.Builder()
                .setSdvVmName("vm")
                .setSdvPackageName("pkg")
                .setServiceBundleName("bundle")
                .setServiceInstanceName("instance")
                .build(),
            "unit");
    UnitType unitType = new UnitType("pkg", "bundle", "type");
    PublisherUnitMetadata pubMeta = new PublisherUnitMetadata(1, 10, 10, null);

    ServiceUnitDefinition def =
        new ServiceUnitDefinition.Builder()
            .setServiceUnitIdentifier(identifier)
            .setUnitType(unitType)
            .setPublisherUnitMetadata(pubMeta)
            .build();

    assertThat(def.serviceUnitIdentifier).isEqualTo(identifier);
    assertThat(def.unitType).isEqualTo(unitType);
    assertThat(def.publisherUnitMetadata).isEqualTo(pubMeta);
    assertThat(def.rpcServerUnitMetadata).isNull();
  }

  @Test
  public void builder_buildsSuccessfully_withRpcMetadata() {
    ServiceUnitIdentifier identifier =
        new ServiceUnitIdentifier(
            new ServiceFqin.Builder()
                .setSdvVmName("vm")
                .setSdvPackageName("pkg")
                .setServiceBundleName("bundle")
                .setServiceInstanceName("instance")
                .build(),
            "unit");
    UnitType unitType = new UnitType("pkg", "bundle", "type");
    RpcServerUnitMetadata rpcMeta = new RpcServerUnitMetadata(1, null);

    ServiceUnitDefinition def =
        new ServiceUnitDefinition.Builder()
            .setServiceUnitIdentifier(identifier)
            .setUnitType(unitType)
            .setRpcServerUnitMetadata(rpcMeta)
            .build();

    assertThat(def.serviceUnitIdentifier).isEqualTo(identifier);
    assertThat(def.unitType).isEqualTo(unitType);
    assertThat(def.rpcServerUnitMetadata).isEqualTo(rpcMeta);
    assertThat(def.publisherUnitMetadata).isNull();
  }

  @Test
  public void builder_throwsException_whenMissingIdentifier() {
    UnitType unitType = new UnitType("pkg", "bundle", "type");
    PublisherUnitMetadata pubMeta = new PublisherUnitMetadata(1, 10, 10, null);

    ServiceUnitDefinition.Builder builder =
        new ServiceUnitDefinition.Builder()
            .setUnitType(unitType)
            .setPublisherUnitMetadata(pubMeta);

    assertThrows(IllegalStateException.class, builder::build);
  }

  @Test
  public void builder_throwsException_whenMissingUnitType() {
    ServiceUnitIdentifier identifier =
        new ServiceUnitIdentifier(
            new ServiceFqin.Builder()
                .setSdvVmName("vm")
                .setSdvPackageName("pkg")
                .setServiceBundleName("bundle")
                .setServiceInstanceName("instance")
                .build(),
            "unit");
    PublisherUnitMetadata pubMeta = new PublisherUnitMetadata(1, 10, 10, null);

    ServiceUnitDefinition.Builder builder =
        new ServiceUnitDefinition.Builder()
            .setServiceUnitIdentifier(identifier)
            .setPublisherUnitMetadata(pubMeta);

    assertThrows(IllegalStateException.class, builder::build);
  }

  @Test
  public void builder_throwsException_whenBothMetadataSet() {
    ServiceUnitIdentifier identifier =
        new ServiceUnitIdentifier(
            new ServiceFqin.Builder()
                .setSdvVmName("vm")
                .setSdvPackageName("pkg")
                .setServiceBundleName("bundle")
                .setServiceInstanceName("instance")
                .build(),
            "unit");
    UnitType unitType = new UnitType("pkg", "bundle", "type");
    PublisherUnitMetadata pubMeta = new PublisherUnitMetadata(1, 10, 10, null);
    RpcServerUnitMetadata rpcMeta = new RpcServerUnitMetadata(1, null);

    ServiceUnitDefinition.Builder builder =
        new ServiceUnitDefinition.Builder()
            .setServiceUnitIdentifier(identifier)
            .setUnitType(unitType)
            .setPublisherUnitMetadata(pubMeta)
            .setRpcServerUnitMetadata(rpcMeta);

    assertThrows(IllegalStateException.class, builder::build);
  }

  @Test
  public void builder_throwsException_whenNoMetadataSet() {
    ServiceUnitIdentifier identifier =
        new ServiceUnitIdentifier(
            new ServiceFqin.Builder()
                .setSdvVmName("vm")
                .setSdvPackageName("pkg")
                .setServiceBundleName("bundle")
                .setServiceInstanceName("instance")
                .build(),
            "unit");
    UnitType unitType = new UnitType("pkg", "bundle", "type");

    ServiceUnitDefinition.Builder builder =
        new ServiceUnitDefinition.Builder()
            .setServiceUnitIdentifier(identifier)
            .setUnitType(unitType);

    assertThrows(IllegalStateException.class, builder::build);
  }
}