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

import java.util.Objects;

/**
 * Named identifier for a specific Unit Type.
 *
 * <p>Example of a Unit Type: sdv.package.UnitType where:<br>
 * 1. sdv.package is a Package Name;<br>
 * 2. UnitType - is a Type Name.<br>
 */
public final class UnitType {
    /** The SDV Package that this Unit Type is defined in. */
    public final String sdvPackageName;

    /**
     * The Service Bundle (within the SDV Package) that this Unit Type is defined in.
     *
     * <p>This field is deprecated and will be set to an empty string.
     */
    public final String serviceBundleName;

    /** A unique identifier for this Unit Type (within the Service Bundle). */
    public final String typeName;

    /** Creates a new Unit Type. */
    public UnitType(String sdvPackageName, String serviceBundleName, String typeName) {
        this.sdvPackageName = sdvPackageName;
        // service bundle ownership of unit types is deprecated, so this field stays empty
        this.serviceBundleName = "";
        this.typeName = typeName;
    }

    UnitType(JniUnitType jniUnitType) {
        this.sdvPackageName = jniUnitType.packageName;
        // service bundle ownership of unit types is deprecated, so this field stays empty
        this.serviceBundleName = "";
        this.typeName = jniUnitType.unitTypeName;
    }

    /**
     * Creates a new Unit Type from a fully-qualified service or message name.
     *
     * @param fullyQualifiedName The fully-qualified name of the service or message.
     */
    public static UnitType fromFullyQualifiedName(String fullyQualifiedName) {
        int lastDotIndex = fullyQualifiedName.lastIndexOf('.');
        if (lastDotIndex == -1) {
            throw new IllegalArgumentException("The argument must be a fully-qualified name.");
        }
        return new UnitType(
                fullyQualifiedName.substring(0, lastDotIndex),
                "",
                fullyQualifiedName.substring(lastDotIndex + 1));
    }

    @Override
    public String toString() {
        return String.format("sdvPackageName=%s, typeName=%s", sdvPackageName, typeName);
    }

    @Override
    public boolean equals(Object o) {
        if (this == o) {
            return true;
        }
        if (o == null || getClass() != o.getClass()) {
            return false;
        }
        UnitType unitType = (UnitType) o;
        return Objects.equals(sdvPackageName, unitType.sdvPackageName)
                && Objects.equals(serviceBundleName, unitType.serviceBundleName)
                && Objects.equals(typeName, unitType.typeName);
    }

    @Override
    public int hashCode() {
        return Objects.hash(sdvPackageName, serviceBundleName, typeName);
    }
}
