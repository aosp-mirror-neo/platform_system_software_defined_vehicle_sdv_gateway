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

  /** Non-public constructor for the builder. */
  ServiceFqin(Builder builder) {
    this.sdvVmName = builder.sdvVmName;
    this.sdvPackageName = builder.sdvPackageName;
    this.serviceBundleName = builder.serviceBundleName;
    this.serviceInstanceName = builder.serviceInstanceName;
  }

  @Override
  public String toString() {
    return String.format(
        "sdvVmName: %s, sdvPackageName: %s, serviceBundleName: %s, serviceInstanceName: %s",
        sdvVmName, sdvPackageName, serviceBundleName, serviceInstanceName);
  }

  @Override
  public boolean equals(Object o) {
    if (this == o) {
      return true;
    }
    if (!(o instanceof ServiceFqin)) {
      return false;
    }
    ServiceFqin that = (ServiceFqin) o;
    return Objects.equals(sdvVmName, that.sdvVmName)
        && Objects.equals(sdvPackageName, that.sdvPackageName)
        && Objects.equals(serviceBundleName, that.serviceBundleName)
        && Objects.equals(serviceInstanceName, that.serviceInstanceName);
  }

  @Override
  public int hashCode() {
    return Objects.hash(sdvVmName, sdvPackageName, serviceBundleName, serviceInstanceName);
  }

  /**
   * Builder for {@link ServiceFqin} instances.
   */
  public static final class Builder {
    private String sdvVmName;
    private String sdvPackageName;
    private String serviceBundleName;
    private String serviceInstanceName;

    /** Default constructor. */
    public Builder() {}

    /**
     * Sets the SDV VM name.
     *
     * @param sdvVmName The name of the SDV VM.
     * @return The same Builder instance.
     */
    public Builder setSdvVmName(String sdvVmName) {
      this.sdvVmName = Objects.requireNonNull(sdvVmName, "sdvVmName cannot be null");
      return this;
    }

    /**
     * Sets the SDV package name.
     *
     * @param sdvPackageName The name of the SDV package.
     * @return The same Builder instance.
     */
    public Builder setSdvPackageName(String sdvPackageName) {
      this.sdvPackageName = Objects.requireNonNull(sdvPackageName);
      return this;
    }

    /**
     * Sets the service bundle name.
     *
     * @param serviceBundleName The name of the service bundle.
     * @return The same Builder instance.
     */
    public Builder setServiceBundleName(String serviceBundleName) {
      this.serviceBundleName = Objects.requireNonNull(serviceBundleName);
      return this;
    }

    /**
     * Sets the service instance name.
     *
     * @param serviceInstanceName The name of the service instance.
     * @return The same Builder instance.
     */
    public Builder setServiceInstanceName(String serviceInstanceName) {
      this.serviceInstanceName = Objects.requireNonNull(serviceInstanceName);
      return this;
    }

    /**
     * Builds a {@link ServiceFqin} instance with the configured values.
     *
     * @return A new {@link ServiceFqin} instance.
     */
    public ServiceFqin build() {
      if (sdvVmName == null) {
        throw new IllegalStateException("sdvVmName must be specified");
      }
      if (sdvPackageName == null) {
        throw new IllegalStateException("sdvPackageName must be specified");
      }
      if (serviceBundleName == null) {
        throw new IllegalStateException("serviceBundleName must be specified");
      }
      if (serviceInstanceName == null) {
        throw new IllegalStateException("serviceInstanceName must be specified");
      }
      return new ServiceFqin(this);
    }
  }
}
