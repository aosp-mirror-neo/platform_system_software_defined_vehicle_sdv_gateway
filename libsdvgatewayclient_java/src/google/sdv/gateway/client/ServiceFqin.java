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
 * ServiceFqin stores the Fully Qualified Instance Name (FQIN). The FQIN is the full human readable
 * name of a registered Service Bundle instance. A Service Bundle can have multiple multiple RPC
 * servers and Data Tunnel publishers. The RPC servers and Data Tunnel publishers share the same
 * FQIN and have different service unit names.
 */
public class ServiceFqin {
  /** The name of the SDV VM on which the Service Bundle instance is registered. */
  public final String sdvVmName;

  /** The name of the SDV Package Name within which this Service Bundle was deployed. */
  public final String sdvPackageName;

  /** The Service Bundle Name of the registered Service Bundle instance. */
  public final String serviceBundleName;

  /** The name of the service instance. */
  public final String serviceInstanceName;

  ServiceFqin(JniServiceBundleIdentifier sbi) {
    this.sdvVmName = sbi.sdvVmName;
    this.sdvPackageName = sbi.packageName;
    this.serviceBundleName = sbi.serviceBundleName;
    this.serviceInstanceName = sbi.instanceName;
  }

  @Override
  public String toString() {
    return String.format(
        "sdvVmName: %s, sdvPackageName: %s, serviceBundleName: %s, serviceInstanceName: %s",
        sdvVmName, sdvPackageName, serviceBundleName, serviceInstanceName);
  }
}
