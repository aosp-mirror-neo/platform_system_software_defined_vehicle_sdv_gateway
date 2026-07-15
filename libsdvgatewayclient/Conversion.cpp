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

#define LOG_TAG "libsdvgatewayclient"

#include "Conversion.h"

#include "ConversionMacros.h"

#include <algorithm>
#include <charconv>
#include <optional>

namespace android::sdv::gateway::client {

namespace {
using AidlServiceUnitDefinition =
        aidl::google::sdv::service_discovery::discovery::ServiceUnitDefinition;
using AidlUnitNameParameters = aidl::google::sdv::service_discovery::discovery::UnitNameParameters;
using AidlUnitType = aidl::google::sdv::service_discovery::common::UnitType;

template <typename T>
ASDVGateway_StatusCode_t fillAidlUnitNameParametersInternal(
        const T* params, AidlUnitNameParameters* outAidlUnitNameParameters,
        ASDVGateway_Status_t* outStatus) {
    AidlUnitNameParameters dest;
    MY_CSTR_TO_STR(params->sdvVmName, dest.sdvVmName, outStatus);
    MY_CSTR_TO_STR(params->packageName, dest.sdvPackageName, outStatus);
    MY_CSTR_TO_STR(params->serviceBundleName, dest.serviceBundleName, outStatus);
    MY_CSTR_TO_STR(params->serviceUnitName, dest.unitName, outStatus);
    *outAidlUnitNameParameters = dest;
    return ASDVGateway_StatusCode_OK;
}

using ndk::ScopedAStatus;

}  // namespace

bool copyCStrToStr(const char* srcCStr, size_t srcMaxSize, std::string& outValue) {
    if (srcCStr == nullptr) {
        return false;
    }

    size_t len = strnlen(srcCStr, srcMaxSize);
    // If len == srcMaxSize, it means no null terminator was found within the first
    // srcMaxSize bytes (buffer size). This indicates the string is either too long or
    // not null-terminated within the buffer, so we return false to avoid buffer over-read.
    if (len == srcMaxSize) {
        return false;
    }
    outValue.assign(srcCStr, len);
    return true;
}

bool copyCStrToStr(const char* srcCStr, size_t srcMaxSize, std::optional<std::string>& outValue) {
    if (srcCStr == nullptr) {
        return false;
    }

    size_t len = strnlen(srcCStr, srcMaxSize);
    // If len == srcMaxSize, it means no null terminator was found within the first
    // srcMaxSize bytes (buffer size). This indicates the string is either too long or
    // not null-terminated within the buffer, so we return false to avoid buffer over-read.
    if (len == srcMaxSize) {
        return false;
    }
    if (len == 0) {
        outValue = std::nullopt;
    } else {
        outValue = std::make_optional(std::string(srcCStr, len));
    }
    return true;
}

ASDVGateway_StatusCode_t parseHostAndPort(const std::string& hostAndPort,
                                          ASDVGateway_SocketAddress_t* outSocketAddress,
                                          ASDVGateway_Status_t* outStatus) {
    const auto pos = hostAndPort.find_last_of(':');
    if (pos == std::string::npos || pos == 0 || pos == hostAndPort.size() - 1) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Failed to parse host/port: " + hostAndPort, outStatus);
    }

    std::string host = hostAndPort.substr(0, pos);
    if (host.size() >= ASDVGATEWAY_HOST_MAX_SIZE_INCLUDING_NUL) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "Host name too long",
                                      outStatus);
    }
    int32_t port = 0;
    const char* portStrBegin = hostAndPort.data() + pos + 1;
    const char* portStrEnd = hostAndPort.data() + hostAndPort.size();
    auto conversionResult = std::from_chars(portStrBegin, portStrEnd, port);
    if (conversionResult.ec != std::errc{}) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Failed to parse port number: " + hostAndPort, outStatus);
    }

    std::fill_n(outSocketAddress->host, arraysize(outSocketAddress->host), '\0');
    host.copy(outSocketAddress->host, arraysize(outSocketAddress->host) - 1);
    outSocketAddress->port = port;

    return ASDVGateway_StatusCode_OK;
}

std::vector<uint8_t> convertApplicationMetadataToVector(
        const ASDVGateway_ApplicationMetadata_t& appMetadata) {
    if (appMetadata.valueHolder == nullptr) {
        return {};
    }
    return std::vector<uint8_t>(appMetadata.valueHolder,
                                appMetadata.valueHolder + appMetadata.valueHolderSizeBytes);
}

ASDVGateway_StatusCode_t copyStrToCStr(const std::string& srcValue, char* destCStr,
                                       size_t destCStrSize, ASDVGateway_Status_t* outStatus) {
    if (destCStr == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Null destination not allowed", outStatus);
    }
    if (destCStrSize == 0) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Zero-sized destination not allowed", outStatus);
    }
    if (destCStrSize < srcValue.size() + 1) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Destination buffer too small", outStatus);
    }
    size_t n = std::min(destCStrSize - 1, srcValue.size());
    srcValue.copy(destCStr, n);
    destCStr[n] = '\0';
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t fillStatusIfFirstError(ASDVGateway_StatusCode_t statusCode,
                                                const std::string& errorMessage,
                                                ASDVGateway_Status_t* outStatus) {
    if (outStatus == nullptr) {
        return statusCode;
    }
    if (outStatus->statusCode != ASDVGateway_StatusCode_OK) {
        return outStatus->statusCode;
    }

    outStatus->statusCode = statusCode;
    if (!errorMessage.empty() && outStatus->errorMessage != nullptr &&
        outStatus->maxErrorMessageSize > 0) {
        size_t n = std::min(errorMessage.size(),
                            static_cast<size_t>(outStatus->maxErrorMessageSize - 1));
        errorMessage.copy(outStatus->errorMessage, n);
        outStatus->errorMessage[n] = '\0';
    }
    return statusCode;
}

ASDVGateway_StatusCode_t fillStatusIfFirstError(const ScopedAStatus& binderStatus,
                                                ASDVGateway_Status_t* outStatus) {
    if (binderStatus.isOk()) {
        return ASDVGateway_StatusCode_OK;
    }

    if (binderStatus.getExceptionCode() == EX_SERVICE_SPECIFIC) {
        return fillStatusIfFirstError(static_cast<ASDVGateway_StatusCode_t>(
                                              binderStatus.getServiceSpecificError()),
                                      binderStatus.getDescription(), outStatus);
    } else {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      binderStatus.getDescription(), outStatus);
    }
}

void fillStatusWithOk(ASDVGateway_Status_t* outStatus) {
    if (!outStatus) {
        return;
    }
    outStatus->statusCode = ASDVGateway_StatusCode_OK;
    if (outStatus->errorMessage != nullptr && outStatus->maxErrorMessageSize > 0) {
        outStatus->errorMessage[0] = '\0';
    }
}

ASDVGateway_StatusCode_t fillServiceFqinFromAidl(
        const aidl::google::sdv::identity::ServiceFqin& aidlServiceFqin,
        ASDVGateway_ServiceFqin_t* outServiceFqin, ASDVGateway_Status_t* outStatus) {
    MY_STR_TO_CSTR(aidlServiceFqin.sdvVmName, outServiceFqin->sdvVmName, outStatus);
    MY_STR_TO_CSTR(aidlServiceFqin.sdvPackageName, outServiceFqin->packageName, outStatus);
    MY_STR_TO_CSTR(aidlServiceFqin.serviceBundleName, outServiceFqin->serviceBundleName, outStatus);
    MY_STR_TO_CSTR(aidlServiceFqin.serviceInstanceName, outServiceFqin->serviceInstanceName,
                   outStatus);
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t parseServiceFqinFromCStr(
        const char* serviceFqinCStr, const size_t serviceFqinSize,
        aidl::google::sdv::identity::ServiceFqin* outAidlServiceFqin,
        ASDVGateway_Status_t* outStatus) {
    if (serviceFqinCStr == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceFqin is null ", outStatus);
    }

    if (outAidlServiceFqin == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outAidlServiceFqin is null ", outStatus);
    }

    if (serviceFqinSize > ASDVGATEWAY_SERVICE_FQIN_NAME_MAX_SIZE_BYTES_INCLUDING_NUL) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceFqinSize is more than max size allowed", outStatus);
    }

    std::vector<size_t> colonsIndices;
    std::vector<size_t> dotsIndices;
    std::vector<size_t> slashesIndices;

    for (size_t i = 0; i < serviceFqinSize; ++i) {
        switch (serviceFqinCStr[i]) {
            case ':':
                colonsIndices.push_back(i);
                break;
            case '.':
                dotsIndices.push_back(i);
                break;
            case '/':
                slashesIndices.push_back(i);
                break;
        }
    }

    if (colonsIndices.size() != 1) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceFqin is malformed. It contains incorrect number of "
                                      "colons",
                                      outStatus);
    }
    if (dotsIndices.size() < 2) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceFqin is malformed. It contains less than 2 dots",
                                      outStatus);
    }
    if (slashesIndices.size() != 1) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceFqin is malformed. It contains incorrect number of "
                                      "forward slashes",
                                      outStatus);
    }

    const size_t colonIndex = colonsIndices[0];
    const size_t dotIndex = dotsIndices[dotsIndices.size() - 1];
    const size_t slashIndex = slashesIndices[0];

    if (colonIndex > dotsIndices[0]) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceFqin is malformed. Colon can not come after dot",
                                      outStatus);
    }
    if (dotIndex > slashIndex) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceFqin is malformed. Last dot can not come after "
                                      "forward slash",
                                      outStatus);
    }

    if (slashIndex > serviceFqinSize - 2) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceFqin is malformed. Slash can not be the last char",
                                      outStatus);
    }

    const size_t sdvVmNameSize = colonIndex;
    const size_t sdvPackageNameSize = dotIndex - colonIndex - 1;
    const size_t serviceBundleNameSize = slashIndex - dotIndex - 1;
    const size_t serviceInstanceNameSize = serviceFqinSize - slashIndex - 1;
    if (sdvVmNameSize >= ASDVGATEWAY_VM_NAME_MAX_SIZE_BYTES_INCLUDING_NUL) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceFqin is malformed. sdvVmName exceeds max size",
                                      outStatus);
    }
    if (sdvPackageNameSize >= ASDVGATEWAY_PACKAGE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceFqin is malformed. sdvPackageName exceeds max size",
                                      outStatus);
    }
    if (serviceBundleNameSize >= ASDVGATEWAY_SERVICE_BUNDLE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceFqin is malformed. serviceBundleName exceeds max "
                                      "size",
                                      outStatus);
    }
    if (serviceInstanceNameSize >= ASDVGATEWAY_SERVICE_INSTANCE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceFqin is malformed. serviceInstanceNameSize exceeds "
                                      "max size",
                                      outStatus);
    }

    outAidlServiceFqin->sdvVmName.assign(serviceFqinCStr, sdvVmNameSize);
    outAidlServiceFqin->sdvPackageName.assign(serviceFqinCStr + colonIndex + 1, sdvPackageNameSize);
    outAidlServiceFqin->serviceBundleName.assign(serviceFqinCStr + dotIndex + 1,
                                                 serviceBundleNameSize);
    outAidlServiceFqin->serviceInstanceName.assign(serviceFqinCStr + slashIndex + 1,
                                                   serviceInstanceNameSize);
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t fillAidlUnitNameParameters(
        const ASDVGateway_UnitNameDiscoveryArgs_t* unitNameDiscoveryArgs,
        AidlUnitNameParameters* outAidlUnitNameParameters, ASDVGateway_Status_t* outStatus) {
    return fillAidlUnitNameParametersInternal(unitNameDiscoveryArgs, outAidlUnitNameParameters,
                                              outStatus);
}

ASDVGateway_StatusCode_t fillAidlUnitNameParameters(
        const ASDVGateway_SubscribeToPublicationByNameParams_t* params,
        AidlUnitNameParameters* outAidlUnitNameParameters, ASDVGateway_Status_t* outStatus) {
    return fillAidlUnitNameParametersInternal(params, outAidlUnitNameParameters, outStatus);
}

ASDVGateway_StatusCode_t fillAidlUnitType(const ASDVGateway_UnitType_t* unitType,
                                          AidlUnitType* outAidlUnitType,
                                          ASDVGateway_Status_t* outStatus) {
    AidlUnitType dest;
    MY_CSTR_TO_STR(unitType->sdvPackageName, dest.sdvPackageName, outStatus);
    MY_CSTR_TO_STR(unitType->serviceBundleName, dest.serviceBundleName, outStatus);
    MY_CSTR_TO_STR(unitType->unitTypeName, dest.typeName, outStatus);
    *outAidlUnitType = dest;
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t fillUnitTypeFromAidl(const AidlUnitType& aidlUnitType,
                                              ASDVGateway_UnitType_t* outUnitType,
                                              ASDVGateway_Status_t* outStatus) {
    MY_STR_TO_CSTR(aidlUnitType.sdvPackageName, outUnitType->sdvPackageName, outStatus);
    MY_STR_TO_CSTR(aidlUnitType.serviceBundleName, outUnitType->serviceBundleName, outStatus);
    MY_STR_TO_CSTR(aidlUnitType.typeName, outUnitType->unitTypeName, outStatus);
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t fillServiceUnitIdentifierFromAidl(
        const AidlServiceUnitDefinition& aidlServiceUnitDefinition,
        ASDVGateway_ServiceUnitIdentifier_t* outServiceUnitIdentifier,
        ASDVGateway_Status_t* outStatus) {
    const auto& aidlServiceFqin = aidlServiceUnitDefinition.identity.name;
    ASDVGateway_ServiceFqin_t* outServiceFqin = &(outServiceUnitIdentifier->serviceFqin);
    MY_STR_TO_CSTR(aidlServiceFqin.sdvVmName, outServiceFqin->sdvVmName, outStatus);
    MY_STR_TO_CSTR(aidlServiceFqin.sdvPackageName, outServiceFqin->packageName, outStatus);
    MY_STR_TO_CSTR(aidlServiceFqin.serviceBundleName, outServiceFqin->serviceBundleName, outStatus);
    MY_STR_TO_CSTR(aidlServiceFqin.serviceInstanceName, outServiceFqin->serviceInstanceName,
                   outStatus);
    MY_STR_TO_CSTR(aidlServiceUnitDefinition.serviceUnitName,
                   outServiceUnitIdentifier->serviceUnitName, outStatus);
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_CreatePublicationParamsV2_t convertCreatePublicationParamsToV2(
        const ASDVGateway_CreatePublicationParams_t* v1) {
    ASDVGateway_CreatePublicationParamsV2_t v2 = {};

    std::ranges::copy(v1->serviceUnitName, v2.serviceUnitName);

    std::ranges::copy(v1->unitType.sdvPackageName, v2.unitType.sdvPackageName);
    std::ranges::copy(v1->unitType.serviceBundleName, v2.unitType.serviceBundleName);
    std::ranges::copy(v1->unitType.unitTypeName, v2.unitType.unitTypeName);

    v2.publisherUnitMetadata.version = v1->publisherUnitMetadata.version;
    v2.publisherUnitMetadata.messageSizeBytes = v1->publisherUnitMetadata.messageSizeBytes;
    v2.publisherUnitMetadata.messageCount = v1->publisherUnitMetadata.messageCount;
    // That's the only difference between V1 and V2: V1 does not have topicName.
    std::ranges::fill(v2.publisherUnitMetadata.topicName, '\0');

    v2.applicationMetadata = v1->applicationMetadata;

    return v2;
}

}  // namespace android::sdv::gateway::client
