// Copyright 2024 Google LLC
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
  JniRpcCredentials rpcCredentials;
}

final class JniPublisherUnitMetadata {
  int metadataVersion;
  byte[] metadataValueHolder;
  int messageSizeBytes;
  int messageCount;
  long publicationHandle;

  JniPublisherUnitMetadata() {}

  JniPublisherUnitMetadata(PublisherUnitMetadata metadata) {
    metadataVersion = metadata.version;
    metadataValueHolder = metadata.valueHolder;
    messageSizeBytes = metadata.messageSizeBytes;
    messageCount = metadata.messageCount;
  }
}

final class JniServiceUnitDefinition {
  JniServiceUnitIdentifier identifier;
  JniUnitType unitType;

  JniRpcServerUnitMetadata rpcServerUnitMetadata;
  JniPublisherUnitMetadata publisherUnitMetadata;

  JniServiceUnitDefinition() {}
}
