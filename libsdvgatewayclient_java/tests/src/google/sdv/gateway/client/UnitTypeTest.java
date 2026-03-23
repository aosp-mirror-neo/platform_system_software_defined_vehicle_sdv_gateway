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
public class UnitTypeTest {
    @Test
    public void toString_formatsString() throws Exception {
        var unitType = new UnitType("sdv.package.name", "serviceBundleName", "type.Name");

        assertEquals(unitType.toString(), "sdvPackageName=sdv.package.name, typeName=type.Name");
    }

    @Test
    public void constructor_fullyQualifiedNameWithDot_parsesCorrectly() {
        var unitType = UnitType.fromFullyQualifiedName("sdv.package.name.ServiceName");

        assertEquals(unitType.sdvPackageName, "sdv.package.name");
        assertEquals(unitType.serviceBundleName, "");
        assertEquals(unitType.typeName, "ServiceName");
    }

    @Test(expected = IllegalArgumentException.class)
    public void constructor_fullyQualifiedNameWithoutDot_throwsException() {
        UnitType.fromFullyQualifiedName("ServiceName");
    }

    @Test
    public void equals_sameValues_areEqual() {
        var unitType1 = new UnitType("sdv.package.name", "serviceBundleName", "type.Name");
        var unitType2 = new UnitType("sdv.package.name", "serviceBundleName", "type.Name");
        assertEquals(unitType1, unitType2);
    }

    @Test
    public void equals_differentValues_areNotEqual() {
        var unitType1 = new UnitType("sdv.package.name", "serviceBundleName", "type.Name");
        var unitType2 = new UnitType("sdv.package.name.other", "serviceBundleName", "type.Name");
        assertNotEquals(unitType1, unitType2);
    }

    @Test
    public void hashCode_sameValues_haveSameHashCode() {
        var unitType1 = new UnitType("sdv.package.name", "serviceBundleName", "type.Name");
        var unitType2 = new UnitType("sdv.package.name", "serviceBundleName", "type.Name");
        assertEquals(unitType1.hashCode(), unitType2.hashCode());
    }
}
