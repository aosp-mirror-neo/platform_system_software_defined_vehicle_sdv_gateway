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

# Packaging SDV communication stack as prebuilts for legacy IVI systems

This module contains a series of configurations to generate a set of APEX modules with the SDV communication stack that can be deployed as prebuilt on IVI.

The goal is that while SDV development moves on, older systems (starting from Android 15) can still use the SDV-IVI integration.

Building the artifact can be done by running:

```
make dist sdv-comms-for-ivi
```

Inspect the `$OUT_DIR/dist/sdv-comms-for-ivi/sdv-comms-for-ivi.zip` archive.

That archive can be extracted onto the IVI system and included from the device configuration.

## Deployment requirements for the SDV communication stack prebuilt

To enable a legacy IVI system to work with the prebuilt SDV communication stack, the following should happen:

### For `sdv_comms_prebuilt.mk`
Include the `sdv_comms_prebuilt.mk` from the `.mk` file where `PRODUCT_PACKAGES` is defined.
Eg:

```
include path/to/sdv_comms_prebuilt.mk
```

### For SELinux policies
The SELinux policies are contained in the `sepolicy` folder of the `sdv-comms-for-ivi.zip` file.

Extract it to a convenient place in the device configuration directory and add such directory to the `BoardConfig.mk` file. Eg:

```
BOARD_SEPOLICY_DIRS += \
  path/to/sepolicy
```

### For Cuttlefish
The following patches in AOSP (for `device/google/cuttlefish`) should exist in the device configuration:

* Add support for vvmtruststore partition to Cuttlefish `347a0bfe2c197319a7c1c313dcf4200d524f0594`
* Add default_vvmtruststore_file_name parameter `68771bdb688d638874d5ed9df70caf73b22e6d7a`

### For VM authentication

A `vvmtruststore` image is required for testing the VMs under the locked boot mode.
Please consult the [VM Identity and Attestation documentation](https://docs.partner.android.com/automotive/sdv/workstreams/core/vm-attestation/overview) for more details on the overall VM authentication process.

### For target configuration

The SDV communication stack agents have a series of device configurations that should be observed and are not part of the `sdv-comms-for-ivi.zip` archive.

In particular, the consumer of the aforementioned archive should ensure that:

  * The SELinux policies and types are available on the device.
  * The correct SDV Data Tunnel, Service Discovery network namespace are available.
  * The correct SDV-RPC VLAN is configured and available.
  * The networking is up and running.
  * Configuration and permission files are available on the device.

Google may or may not provide a sample target configuration with the minimum required setup.
The `sdv_ivi_cf` device configuration and the core_services/sdv_gateway/README.md can act a starting point.

## Testing

Verifying a successful deployment of the communication stack prebuilt can be done as follow.

### Agents are started

```
$ adb shell ps -A | egrep "(agent|sdv|dice|package)"
root           203     1   10808084   3832 0                   0 S init_open_dice
system         669     1   10854644   3940 0                   0 S packagemanagerproxyd
system         707     1   10994524   9192 0                   0 S sdv_sd_agent
system        3394     1   10918108  12728 0                   0 S sdv_gateway
system        3395     1   10891940   4844 0                   0 S rpcagent
u0_a174       4350   560   15985952  83736 0                   0 S com.google.sdv.gateway.networking
```

### Samples are functional

The `sdv-comms-for-ivi.zip` file includes a samples APEX that embeds the `SdvCarMonitorTestApp` and `NativeSdvGatewayTestApp` apps.
These apps use the features offered by the `sdv_gateway` library, so they can verify the operation of the library itself, the communication stack, and the underlying components (`init_open_dice`, network interfaces, etc).

Please refer to the specific instructions of each sample for using it.
For the case of the native app, it's execution can be done via:

```
$ adb shell apex/com.google.sdv.comms_samples/bin/native_sdv_gateway_test_app
```

### Provisioning mode is functional

The VMs should be able to start in locked boot mode.
The samples APEX also includes the `sdv_provisioning_tool` to perform the provisioning in the legacy target.
Please refer to the documentation for the `sdv_provisioning_tool` (`system/software_defined_vehicle/core_services/tools/sdv_provisioning_tool/README.md`) for more details to set up a secure mesh of VMs.

Running the `sdv_provisioning_tool` embedded in the samples APEX can be done by executing:

```
adb -s 0.0.0.0:6521 shell /apex/com.google.sdv.comms_samples/bin/sdv_provisioning_tool
```

### atest runs are successful

Tests from the checkout can be executed against the legacy Android target by running `atest` from the build environment after setting the default Android device of `adb` to the legacy one.

```
# Set the default device for adb to the legacy (eg Android 15) device. For example, if the legacy
# device's serial is 0.0.0.0:6521, then execute
export ANDROID_SERIAL=0.0.0.0:6521
# Verify that, by default if no -s argument is passed, adb uses the legacy device by querying the
# Android version, which must be 15 for Android 15:
adb shell getprop ro.build.version.release
#
# Note: on A15 IVI generate_certificate_request_v2_returns_android15_dice_chain
# is allowed to fail, but all other tests including
# generate_certificate_request_v2_returns_android14_dice_chain must pass
atest sdv_keymint_test
atest android_sdv_dice_chain_test_vendor
atest sdv_core_core_services_unit_mesh_auth_keymint_requirements_test
```
