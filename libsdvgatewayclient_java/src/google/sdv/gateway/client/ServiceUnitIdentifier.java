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

/** ServiceUnitIdentifier uniquely identifies a registered service unit. */
public class ServiceUnitIdentifier {
  /** Fully Qualified Instance Name of a registered Service Bundle instance. */
  public final ServiceFqin fqin;

  /** The name of the RPC server or Data Tunnel publisher service unit. */
  public final String serviceUnitName;

  /**
   * Constructs a ServiceUnitIdentifier with the given fqin and serviceUnitName)
   */
  public ServiceUnitIdentifier(ServiceFqin fqin, String serviceUnitName) {
    this.fqin = Objects.requireNonNull(fqin);
    this.serviceUnitName = Objects.requireNonNull(serviceUnitName);
  }

  ServiceUnitIdentifier(JniServiceUnitIdentifier sui) {
    this.fqin = new ServiceFqin(sui.serviceBundleIdentifier);
    this.serviceUnitName = sui.serviceUnitName;
  }

  @Override
  public String toString() {
    return String.format("fqin: {%s}, serviceUnitName: %s", fqin, serviceUnitName);
  }

  @Override
  public boolean equals(Object o) {
    if (this == o) {
      return true;
    }
    if (!(o instanceof ServiceUnitIdentifier)) {
      return false;
    }
    ServiceUnitIdentifier that = (ServiceUnitIdentifier) o;
    return Objects.equals(fqin, that.fqin) && Objects.equals(serviceUnitName, that.serviceUnitName);
  }

  @Override
  public int hashCode() {
    return Objects.hash(fqin, serviceUnitName);
  }
}
