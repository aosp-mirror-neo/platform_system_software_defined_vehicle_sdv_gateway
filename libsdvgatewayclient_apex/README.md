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

# SDV Gateway client library

SDV Gateway client library is provided as a thin `java_library` that wraps a
`java_sdk_library`. Both the thin java client library jar and the SDK library
stub jar are required for unbundled Apps.

For the `java_sdk_library` a stub and an implementation .jar are created, the
implementation .jar is installed on the device while the stub is used only for
the compilation of the APKs.

## Build the thin wrapper and stub

Generate the thin wrapper and the stubs using the commands below:

```bash
export OUT_DIR=out_cf
source build/envsetup.sh
lunch sdv_ivi_cf-trunk_staging-userdebug

m libsdvgatewayclient-java
m libsdvgatewayclient-java-sdk.stubs
```

NOTE: `sdv_ivi_cf` is just one example target containing
`libsdvgatewayclient-java-sdk`, other targets (for example targets inheriting
from `sdv_ivi_cf`) can be used as well.

The output is located in the paths:

```bash
$OUT_DIR/soong/.intermediates/system/software_defined_vehicle/core_services/sdv_gateway/libsdvgatewayclient_java/libsdvgatewayclient-java/android_common/javac/libsdvgatewayclient-java.jar
$OUT_DIR/target/product/sdv_ivi_cf/obj/JAVA_LIBRARIES/libsdvgatewayclient-java-sdk.stubs_intermediates/javalib.jar
```

NOTE: the folder `sdv_ivi_cf` is the target used in the lunch command above.

The generated `javalib.jar` file contains the stubs for the Java SDK Client
library implementation. For clarity it should be renamed (from `javalib.jar` to
`libsdvgatewayclient-java-sdk.jar`) when used by unbundled Apps.

## Use the stubs with unbundled Apps

1.  Copy the generated stub jar in the Applications libs folder (note that the
    .jar is renamed):

    ```bash
    cp $OUT_DIR/target/product/sdv_ivi_cf/obj/JAVA_LIBRARIES/libsdvgatewayclient-java-sdk.stubs_intermediates/javalib.jar \
       $APP_DIR/libs/libsdvgatewayclient-java-sdk.jar
    ```

2.  Add the library to the application section of the AndroidManifest.xml file.

    ```xml
    <uses-library
         android:name="libsdvgatewayclient-java-sdk"
         android:required="true" />
    ```

3.  Add the stubs jar as a compile only dependency.

    For example, the Gradle configurations can be updated to depend on the stubs
    by adding a `compileOnly` entry to the `dependencies` section:

    ```
    // Stub of the SDV-Gateway client library without gRPC dependencies.
    // The actual implementation is installed in the com.android.sdv.gateway.client APEX.
    compileOnly(files("libs/libsdvgatewayclient-java-sdk.jar"))
    ```

4.  Copy the thin java library in the Applications libs folder (note that the
    .jar is renamed):

    ```bash
    cp $OUT_DIR/soong/.intermediates/system/software_defined_vehicle/sdv_gateway/libsdvgatewayclient_java/libsdvgatewayclient-java/android_common/javac/libsdvgatewayclient-java.jar \
       $APP_DIR/libs/libsdvgatewayclient-java.jar
    ```

5.  Add the thin java library jar as an implementation dependency.

    For example, the Gradle configurations can be updated to depend on the stubs
    by adding a `implementation` entry to the `dependencies` section:

    ```
    // SDV-Gateway client library. Includes gRPC functionality on top of the SDK stub.
    implementation(files("libs/libsdvgatewayclient-java.jar"))
    ```
