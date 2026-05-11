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
#include <optional>

namespace android::sdv::gateway::client {

namespace {
using AidlServiceUnitDefinition =
        aidl::google::sdv::service_discovery::discovery::ServiceUnitDefinition;
using AidlUnitNameParameters = aidl::google::sdv::service_discovery::discovery::UnitNameParameters;
using AidlUnitType = aidl::google::sdv::service_discovery::common::UnitType;
using AidlInitCommsParams = aidl::google::sdv::gateway::InitCommsParams;
using AidlFindRpcServerByNameParams = aidl::google::sdv::gateway::FindRpcServerByNameParams;
using AidlRegisterRpcServerParams = aidl::google::sdv::gateway::RegisterRpcServerParams;
using AidlSubscribeToPublicationByNameParams =
        aidl::google::sdv::gateway::SubscribeToPublicationByNameParams;
using AidlCreatePublicationParams = aidl::google::sdv::gateway::CreatePublicationParams;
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
    AidlUnitNameParameters dest;
    MY_CSTR_TO_STR(unitNameDiscoveryArgs->sdvVmName, dest.sdvVmName, outStatus);
    MY_CSTR_TO_STR(unitNameDiscoveryArgs->packageName, dest.sdvPackageName, outStatus);
    MY_CSTR_TO_STR(unitNameDiscoveryArgs->serviceBundleName, dest.serviceBundleName, outStatus);
    MY_CSTR_TO_STR(unitNameDiscoveryArgs->serviceUnitName, dest.unitName, outStatus);
    *outAidlUnitNameParameters = dest;
    return ASDVGateway_StatusCode_OK;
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

ASDVGateway_StatusCode_t fillAidlInitCommsParams(
        const ASDVGateway_InitCommsParams_t* initCommsParams, AidlInitCommsParams* outAidlParams,
        ASDVGateway_Status_t* outStatus) {
    AidlInitCommsParams params;
    MY_CSTR_TO_STR(initCommsParams->packageName, params.sdvPackageName, outStatus);
    MY_CSTR_TO_STR(initCommsParams->serviceBundleName, params.serviceBundleName, outStatus);
    MY_CSTR_TO_STR(initCommsParams->serviceInstanceName, params.serviceInstanceName, outStatus);
    *outAidlParams = params;
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t fillAidlRegisterRpcServerParams(
        const ASDVGateway_RegisterRpcServerParams_t* registerRpcServerParams,
        AidlRegisterRpcServerParams* outAidlParams, ASDVGateway_Status_t* outStatus) {
    AidlRegisterRpcServerParams params;
    MY_CSTR_TO_STR(registerRpcServerParams->serviceUnitName, params.serviceUnitName, outStatus);
    MY_CSTR_TO_STR(registerRpcServerParams->unitType.sdvPackageName, params.unitType.sdvPackageName,
                   outStatus);
    MY_CSTR_TO_STR(registerRpcServerParams->unitType.serviceBundleName,
                   params.unitType.serviceBundleName, outStatus);
    MY_CSTR_TO_STR(registerRpcServerParams->unitType.unitTypeName, params.unitType.typeName,
                   outStatus);
    MY_CARR_TO_ARR(registerRpcServerParams->applicationMetadata.valueHolder,
                   params.serverUnitMetadata.valueHolder,
                   registerRpcServerParams->applicationMetadata.valueHolderSizeBytes, outStatus);
    params.serverUnitMetadata.version = registerRpcServerParams->serverUnitMetadata.version;
    params.listeningPort = registerRpcServerParams->listeningPort;
    *outAidlParams = params;
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t fillAidlFindRpcServerByNameParams(
        const ASDVGateway_FindRpcServerByNameParams_t* findRpcServerByNameParams,
        AidlFindRpcServerByNameParams* outAidlParams, ASDVGateway_Status_t* outStatus) {
    AidlFindRpcServerByNameParams params;
    MY_CSTR_TO_STR(findRpcServerByNameParams->sdvVmName, params.sdvVmName, outStatus);
    MY_CSTR_TO_STR(findRpcServerByNameParams->packageName, params.packageName, outStatus);
    MY_CSTR_TO_STR(findRpcServerByNameParams->serviceBundleName, params.serviceBundleName,
                   outStatus);
    MY_CSTR_TO_STR(findRpcServerByNameParams->serviceUnitName, params.serviceUnitName, outStatus);
    *outAidlParams = params;
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t fillAidlSubscribeToPublicationByNameParams(
        const ASDVGateway_SubscribeToPublicationByNameParams_t* subscribeToPublicationByNameParams,
        AidlSubscribeToPublicationByNameParams* outAidlParams, ASDVGateway_Status_t* outStatus) {
    AidlSubscribeToPublicationByNameParams params;
    MY_CSTR_TO_STR(subscribeToPublicationByNameParams->sdvVmName, params.sdvVmName, outStatus);
    MY_CSTR_TO_STR(subscribeToPublicationByNameParams->packageName, params.sdvPackageName,
                   outStatus);
    MY_CSTR_TO_STR(subscribeToPublicationByNameParams->serviceBundleName, params.serviceBundleName,
                   outStatus);
    MY_CSTR_TO_STR(subscribeToPublicationByNameParams->serviceUnitName, params.serviceUnitName,
                   outStatus);
    *outAidlParams = params;
    return ASDVGateway_StatusCode_OK;
}

}  // namespace android::sdv::gateway::client
