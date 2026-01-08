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

# VHAL Proxy

## Overview

This library handles parsing a VHAL proxy configuration file, subscribing to the services defined
via Data Tunnel Publishers, and reading protobuf messages from those services. For every message, this
library handles converting the protobuf value for each property ID and area ID pair, and creating a
corresponding `VehiclePropValue`. Similarly, this library can also create services that will publish
messages via Data Tunnel Publishers.

## Detailed Design

The `VhalProxy` class will parse the VHAL proxy configuration files, subscribe to services requested,
and create services that will publish messages, all over Data Tunnel publishers. If any service could
either not be subscribed to or not be created, `VhalProxy` will use exponential backoff to retry by
default 6 times before giving up.

The APIs provided include:

- `ReadMessages`: blocking call to check messages for the provided property id and area id, convert any messages
to `VehiclePropValue`s, and return them as a list.
- `WriteMessages`: blocking call to convert the provided `VehiclePropValue`s to messages that are
published to the corresponding services.
- `Subscribe`: register a callback with all Subscribers that is invoked when new messages arrive.
- `Unsubscribe`: remove callback from subscribers and stop receiving new messages.

## How to Test

### In terminal window 1

#### Lunch Target

```

For IVI:

```bash
lunch sdv_ivi_cf-trunk_staging-userdebug
```

### Start Guest

```bash
cvd create
adb root
```

Start logcat

```bash
adb logcat | grep -i 'vhal'
```

### In terminal window 2

Start the sample vhal publisher application

```bash
adb shell sdv_vhal_proxy_publisher
```

The terminal will now prompt you to input floating point numbers.

### In terminal window 3

Start the sample vhal subscriber application

```bash
adb shell sdv_vhal_proxy_subscriber
```
The logcat will now display messages published after the subscriber app started.