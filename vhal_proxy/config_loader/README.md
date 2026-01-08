<!--
  Copyright (C) 2026 The Android Open Source Project

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
-->

# VHAL Proxy Configuration Loader

Handles parsing of a VHAL proxy configuration JSON file. For each property with SDV mappings,
they should add service unit info for each area ID. An example JSON file can be found in the config
directory.

## JSON schema

The JSON file generated follows the schema defined by the following proto file.

```proto
// Copyright 2024 Google LLC
// Defines a schema for VHAL Proxy JSON configuration.

syntax = "proto3";

package sdv.vsidl.vhal_proxy_json_generator;

import "google/protobuf/descriptor.proto";
import "android/hardware/automotive/vehicle/VehicleAreaConfig.proto";
import "android/hardware/automotive/vehicle/VehiclePropConfig.proto";
import "sdv/vhal/vhal_proxy.proto";

message Mappings {
  message PropertyMapping {
    // Vehicle property configuration.
    android.hardware.automotive.vehicle.proto.VehiclePropConfig property = 1;
    // Default value of the property.
    VhalMapping.DefaultValue default_value = 2;
    // SDV data source information.
    MessageMapping message_mapping = 3;
    // Area mappings.
    repeated AreaMapping areas = 4;
  }

  message MessageMapping {
    // Full name in the format of 'sdv.package.ServiceBundle#UnitType'.
    string unit_type = 1;
    // The full path of the field that maps to the property value.
    string field_path = 2;
    // Calculated maximum message size.
    uint64 message_size = 3;
    // Data tunnel fmq size.
    uint32 message_count = 4;
    // Always 0 in Middleware.
    int32 version = 5;
    // The boolean field that indicates unit type status.
    string status_field_path = 6;
    // The action to take on the unit type - publish or subscribe.
    VhalMapping.DataSource.SdvAction dt_action = 7;
  }

  message AreaMapping {
    // Vehicle area configuration.
    android.hardware.automotive.vehicle.proto.VehicleAreaConfig area = 1;
    // Default value for the area.
    VhalMapping.DefaultValue default_value = 2;
    // Unit name of the publication.
    string unit_name = 3;
    // Package name of the publisher.
    string package_name = 4;
    // Service bundle name of the publisher.
    string service_bundle_name = 5;
  }

  // Version of this schema.
  int32 api_version = 1;
  // File descriptor set that cover all the referenced unit types.
  google.protobuf.FileDescriptorSet file_descriptors = 2;
  // Property mappings.
  repeated PropertyMapping properties = 3;
}
```
