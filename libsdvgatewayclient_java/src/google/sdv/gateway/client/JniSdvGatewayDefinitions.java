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

// This file contains Java classes used as parameters or return values of the JNI calls. The classes
// are used as plain structs that only hold data and have no functionality. Internal classes are
// used even if sometimes a public class equivalents exists in order to avoid creating a strong
// dependency between the Java public API and JNI.

final class JniServiceBundleIdentifier {
  String sdvVmName;
  String packageName;
  String serviceBundleName;
  String instanceName;
}

final class JniServiceUnitIdentifier {
  JniServiceBundleIdentifier serviceBundleIdentifier;
  String serviceUnitName;

  JniServiceUnitIdentifier() {}

  JniServiceUnitIdentifier(UnitNameDiscoveryArgs unitNameDiscoveryArgs) {
    serviceBundleIdentifier = new JniServiceBundleIdentifier();
    serviceBundleIdentifier.sdvVmName = unitNameDiscoveryArgs.sdvVmName;
    serviceBundleIdentifier.packageName = unitNameDiscoveryArgs.sdvPackageName;
    serviceBundleIdentifier.serviceBundleName = unitNameDiscoveryArgs.serviceBundleName;
    serviceUnitName = unitNameDiscoveryArgs.serviceUnitName;
  }
}

final class JniUnitType {
  String packageName;
  String serviceBundleName;
  String unitTypeName;

  JniUnitType() {}

  JniUnitType(UnitType unitType) {
    packageName = unitType.sdvPackageName;
    serviceBundleName = unitType.serviceBundleName;
    unitTypeName = unitType.typeName;
  }
}

final class JniRpcCredentials {
  String privateKeyPem;
  String rootCertsPem;
  String certChainPem;
  String subjectAlternativeName;
  String vmName;
}

final class JniRpcServerUnitMetadata {
  int metadataVersion;
  byte[] metadataValueHolder;
  String host;
  int listeningPort;
  int clientSocketFd;
  JniRpcCredentials rpcCredentials;
}

final class JniPublisherUnitMetadata {
  int metadataVersion;
  byte[] metadataValueHolder;
  int messageSizeBytes;
  int messageCount;
  String topicName;
  long publicationHandle;

  JniPublisherUnitMetadata() {}

  JniPublisherUnitMetadata(PublisherUnitMetadata metadata) {
    metadataVersion = metadata.version;
    metadataValueHolder = metadata.valueHolder;
    messageSizeBytes = metadata.messageSizeBytes;
    messageCount = metadata.messageCount;
    topicName = metadata.topicName;
  }
}

final class JniServiceUnitDefinition {
  JniServiceUnitIdentifier identifier;
  JniUnitType unitType;

  JniRpcServerUnitMetadata rpcServerUnitMetadata;
  JniPublisherUnitMetadata publisherUnitMetadata;

  JniServiceUnitDefinition() {}
}
