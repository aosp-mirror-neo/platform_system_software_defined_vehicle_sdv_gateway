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

# SDV Gateway

## VLAN for SDV-RPC

The VLAN interface used for SDV-RPC communication between Native/Java
applications (like the native and Java samples apps) and other SDV services, is
configured using a system property. The system property contains network
interface name of the created SDV-RPC VLAN.

The VLAN interface for SDV-RPC can be set either by:

1.  Specifying the interface name in the bootconfig variable:

    ```
    BOARD_BOOTCONFIG += androidboot.sdv.rpc.interface=sdv_rpc
    ```

2.  Setting the SDV_RPC_INTERFACE build variable which does the same thing under
    the hood:

    ```
    SDV_RPC_INTERFACE := sdv_rpc
    ```

A VLAN interface called `sdv_rpc` is created and configured for the
`sdv_core_cf` and `sdv_ivi_cf` targets where the `SDV_RPC_INTERFACE` build
variable is set to default to `sdv_rpc` (unless overridden to a different
value).

Note that an overlay config entry for the SDV-RPC VLAN is needed on IVI where
networks are configured by the connectivity manager.

## Service config

The SDV Gateway service requires a configuration file
(`sdv_gateway_config.json`) containing the SDV package names (the second element
of the FQIN) that native service (e.g. VHAL) are allowed to use when calling
initComms. The SDV package name is used when registering the an Service
Discovery identity. The configuration is installed at
`/vendor/etc/sdv_gateway_config.json`.

See `device/google/sdv/sdv_ivi_base/sdv_gateway_config.json` for the current
configuration that allows the native and VHAL proxy reference samples to use the
SDV Gateway. An empty config would prevent all native applications from using
the SDV Gateway.

The `sdv_gateway_config.json` file is a json formatted config containing the
allowed SDV package names (or package name prefixes) for native services. The
configuration allows restricting the usage of the SDV package names to services
that are running using specific user AIDs (see the `user` option of the `init`
service definition at system/core/init/README.md). To add another layer of
security against the compromise or misuse of service discovery identities, it's
highly recommended to define and configure unique AIDs for the SDV gateway's
native service clients and to restrict permitted SDV package names to only those
required by these services. However, if necessary, a UID of -1 can be used to
grant allow certain SDV package names for all user AIDs.

The `sdv_gateway_config.json` file also allows the SDV gateway to propagate the
SDV-RPC network interface change to the Service Discovery and Data Tunnel agents
something that would be desired if the respective agent (Service Discovery or
Data Tunnel) should use the same network interface as the one for SDV-RPC
[communication](#VLAN-for-SDV-RPC). The two boolean flags
(`propagate_rpc_network_changes_to_data_tunnel` and
`propagate_rpc_network_changes_to_service_discovery`) default to `false` for the
reference implementation using separate VLANs for Service Discovery, Data
Tunnel, RPC.

```json
{
  "allowed_native_packagename": {
     "2942": [                          <- (Recommended) Explicit UID allowed to match the SDV Package Names of the array.
         "com.oemspecific.vhal"         <- Matches the exact SDV Package Name. The process must have UID=2942.
     ],
     "-1": [                            <- (Discouraged) -1 indicates the native service can have any UID.
         "android.sdv.samples.gateway", <- Matches the exact SDV Package Name. The process can have any UID.
         "com.google.sdv.*"             <- Matches all SDV Package Names starting with com.google.sdv. and the process can have any UID.
     ]
  },
  "propagate_rpc_network_changes_to_data_tunnel": false,
  "propagate_rpc_network_changes_to_service_discovery": false
}
```

## Service permissions

The Java (`sdv_gatewaynetworking_service`) service requires privileged
permissions. The config file
`system/software_defined_vehicle/core_services/sdv_gateway/networking/etc/com.google.sdv.gateway.networking.xml`
is installed on the target device at
`/etc/permissions/com.google.sdv.gateway.networking.xml`.
