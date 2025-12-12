// Copyright 2024 Google LLC
package google.sdv.gateway.client;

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

  @Override
  public String toString() {
    return String.format("sdvPackageName=%s, typeName=%s", sdvPackageName, typeName);
  }
}
