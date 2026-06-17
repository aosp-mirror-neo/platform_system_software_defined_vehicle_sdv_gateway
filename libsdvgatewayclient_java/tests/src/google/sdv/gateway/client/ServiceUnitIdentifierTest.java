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

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertNotEquals;

import androidx.test.runner.AndroidJUnit4;

import org.junit.Test;
import org.junit.runner.RunWith;

@RunWith(AndroidJUnit4.class)
public class ServiceUnitIdentifierTest {

  @Test
  public void equals_sameValues_areEqual() {
    ServiceFqin fqin1 = new ServiceFqin.Builder()
        .setSdvVmName("vm")
        .setSdvPackageName("pkg")
        .setServiceBundleName("bundle")
        .setServiceInstanceName("instance")
        .build();
    ServiceUnitIdentifier id1 = new ServiceUnitIdentifier(fqin1, "unit");

    ServiceFqin fqin2 = new ServiceFqin.Builder()
        .setSdvVmName("vm")
        .setSdvPackageName("pkg")
        .setServiceBundleName("bundle")
        .setServiceInstanceName("instance")
        .build();
    ServiceUnitIdentifier id2 = new ServiceUnitIdentifier(fqin2, "unit");

    assertEquals(id1, id2);
  }

  @Test
  public void equals_differentValues_areNotEqual() {
    ServiceFqin fqin1 = new ServiceFqin.Builder()
        .setSdvVmName("vm")
        .setSdvPackageName("pkg")
        .setServiceBundleName("bundle")
        .setServiceInstanceName("instance")
        .build();
    ServiceUnitIdentifier id1 = new ServiceUnitIdentifier(fqin1, "unit");

    ServiceFqin fqin2 = new ServiceFqin.Builder()
        .setSdvVmName("vm2")
        .setSdvPackageName("pkg")
        .setServiceBundleName("bundle")
        .setServiceInstanceName("instance")
        .build();
    ServiceUnitIdentifier id2 = new ServiceUnitIdentifier(fqin2, "unit");

    assertNotEquals(id1, id2);

    ServiceUnitIdentifier id3 = new ServiceUnitIdentifier(fqin1, "unit2");
    assertNotEquals(id1, id3);
  }

  @Test
  public void hashCode_sameValues_haveSameHashCode() {
    ServiceFqin fqin1 = new ServiceFqin.Builder()
        .setSdvVmName("vm")
        .setSdvPackageName("pkg")
        .setServiceBundleName("bundle")
        .setServiceInstanceName("instance")
        .build();
    ServiceUnitIdentifier id1 = new ServiceUnitIdentifier(fqin1, "unit");

    ServiceFqin fqin2 = new ServiceFqin.Builder()
        .setSdvVmName("vm")
        .setSdvPackageName("pkg")
        .setServiceBundleName("bundle")
        .setServiceInstanceName("instance")
        .build();
    ServiceUnitIdentifier id2 = new ServiceUnitIdentifier(fqin2, "unit");

    assertEquals(id1.hashCode(), id2.hashCode());
  }
}
