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

/**
 * UnitNameDiscoveryArgs is used to query the Service Discovery API for Service Units by package
 * name and Service Bundle name.
 *
 * <p>Optionally the VM name and the Service Unit name can be specified as part of the query.
 * Optional fields are ignored if the first char is set to the NUL (\0) character.
 */
public final class UnitNameDiscoveryArgs {
  /** Optional. The name of the SDV VM on which identified Service Units are registered. */
  public final String sdvVmName;

  /**
   * Required. The name of the SDV Package within which the identified Service Units (and containing
   * Bundle) were deployed.
   */
  public final String sdvPackageName;

  /** Required. The name of Service Bundle which registered the identified Service Units. */
  public final String serviceBundleName;

  /**
   * Optional. The service unit name which was used during the Data Tunnel publisher registration or
   * RPC server registration.
   */
  public final String serviceUnitName;

  /** Creates a new UnitNameDiscoveryArgs. */
  public UnitNameDiscoveryArgs(
      String sdvVmName, String sdvPackageName, String serviceBundleName, String serviceUnitName) {
    this.sdvVmName = sdvVmName;
    this.sdvPackageName = sdvPackageName;
    this.serviceBundleName = serviceBundleName;
    this.serviceUnitName = serviceUnitName;
  }
}
