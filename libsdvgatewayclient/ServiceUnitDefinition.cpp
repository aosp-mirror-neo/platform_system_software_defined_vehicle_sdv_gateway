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

#include "ServiceUnitDefinition.h"

#include "Conversion.h"
#include "libsdvgatewayclient.h"

#include <android-base/logging.h>

#include <cstring>
#include <variant>

// Accessors for ASDVGateway_ServiceUnitDefinition instances.

using android::sdv::gateway::client::copyStrToCStr;
using android::sdv::gateway::client::fillStatusIfFirstError;
using android::sdv::gateway::client::fillStatusWithOk;
using android::sdv::gateway::client::stringViewToCharBuffer;

extern "C" {

ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(
        const ASDVGateway_Client* /*client*/,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        ASDVGateway_ServiceUnitIdentifier_t* outServiceUnitIdentifier,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (serviceUnitDefinition == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceUnitDefinition is null", outStatus);
    }
    if (outServiceUnitIdentifier == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outServiceUnitIdentifier is null", outStatus);
    }

    const auto& unitId = serviceUnitDefinition->unit_identifier;
    const auto& fqin = unitId.service_identity().fqin();

    if (!stringViewToCharBuffer(fqin.sdv_vm_name(),
                                outServiceUnitIdentifier->serviceFqin.sdvVmName) ||
        !stringViewToCharBuffer(fqin.sdv_package_name(),
                                outServiceUnitIdentifier->serviceFqin.packageName) ||
        !stringViewToCharBuffer(fqin.service_bundle_name(),
                                outServiceUnitIdentifier->serviceFqin.serviceBundleName) ||
        !stringViewToCharBuffer(fqin.service_instance_name(),
                                outServiceUnitIdentifier->serviceFqin.serviceInstanceName) ||
        !stringViewToCharBuffer(unitId.unit_name(), outServiceUnitIdentifier->serviceUnitName)) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Buffer size too small for service unit identifier",
                                      outStatus);
    }

    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getUnitType(
        const ASDVGateway_Client* /*client*/,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        ASDVGateway_UnitType_t* outUnitType, ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (serviceUnitDefinition == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceUnitDefinition is null", outStatus);
    }
    if (outUnitType == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outUnitType is null", outStatus);
    }

    const auto& unitType = serviceUnitDefinition->unit_type;

    if (!stringViewToCharBuffer(unitType.sdv_package_name(), outUnitType->sdvPackageName) ||
        !stringViewToCharBuffer(unitType.service_bundle_name(), outUnitType->serviceBundleName) ||
        !stringViewToCharBuffer(unitType.unit_type_name(), outUnitType->unitTypeName)) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Buffer size too small for unit type", outStatus);
    }

    return ASDVGateway_StatusCode_OK;
}

bool ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata(
        const ASDVGateway_Client* /*client*/,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition) {
    if (serviceUnitDefinition == nullptr) {
        LOG(ERROR) << "serviceUnitDefinition is null";
        return false;
    }
    return std::holds_alternative<sdv_comms::sd::ServerUnitMetadata>(
            serviceUnitDefinition->unit_metadata);
}

bool ASDVGateway_ServiceUnitDefinition_hasPublisherUnitMetadata(
        const ASDVGateway_Client* /*client*/,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition) {
    if (serviceUnitDefinition == nullptr) {
        LOG(ERROR) << "serviceUnitDefinition is null";
        return false;
    }
    return std::holds_alternative<sdv_comms::sd::PublisherUnitMetadata>(
            serviceUnitDefinition->unit_metadata);
}

ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getValueHolderSizeBytes(
        const ASDVGateway_Client* /*client*/,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        uint32_t* outValueHolderSize, ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (serviceUnitDefinition == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceUnitDefinition is null", outStatus);
    }
    if (outValueHolderSize == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outValueHolderSize is null", outStatus);
    }

    *outValueHolderSize = static_cast<uint32_t>(serviceUnitDefinition->application_metadata.size());
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getValueHolderBuffer(
        const ASDVGateway_Client* /*client*/,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        uint32_t maxValueHolderBufferSize, uint8_t* outValueHolder,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (serviceUnitDefinition == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceUnitDefinition is null", outStatus);
    }
    if (outValueHolder == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outValueHolder is null", outStatus);
    }

    const auto& appMetadata = serviceUnitDefinition->application_metadata;
    if (maxValueHolderBufferSize < appMetadata.size()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "size of valueHolder buffer is less than size of metadata",
                                      outStatus);
    }

    if (appMetadata.size() > 0) {
        std::memcpy(outValueHolder, appMetadata.data(), appMetadata.size());
    }
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getServerUnitMetadata(
        const ASDVGateway_Client* /*client*/,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        ASDVGateway_ServerUnitMetadata_t* outServerUnitMetadata, ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (serviceUnitDefinition == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceUnitDefinition is null", outStatus);
    }
    if (outServerUnitMetadata == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outServerUnitMetadata is null", outStatus);
    }

    if (!std::holds_alternative<sdv_comms::sd::ServerUnitMetadata>(
                serviceUnitDefinition->unit_metadata)) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      "Not an RPC server unit", outStatus);
    }

    const auto& serverMeta =
            std::get<sdv_comms::sd::ServerUnitMetadata>(serviceUnitDefinition->unit_metadata);
    outServerUnitMetadata->version = serverMeta.GetVersion();
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadata(
        const ASDVGateway_Client* /*client*/,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        ASDVGateway_PublisherUnitMetadata_t* outPublisherUnitMetadata,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (serviceUnitDefinition == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceUnitDefinition is null", outStatus);
    }
    if (outPublisherUnitMetadata == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outPublisherUnitMetadata is null", outStatus);
    }

    if (!std::holds_alternative<sdv_comms::sd::PublisherUnitMetadata>(
                serviceUnitDefinition->unit_metadata)) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      "Not a Publisher unit", outStatus);
    }

    const auto& pubMeta =
            std::get<sdv_comms::sd::PublisherUnitMetadata>(serviceUnitDefinition->unit_metadata);
    outPublisherUnitMetadata->version = pubMeta.GetVersion();
    outPublisherUnitMetadata->messageSizeBytes = pubMeta.GetMessageSize();
    outPublisherUnitMetadata->messageCount = pubMeta.GetMessageCount();
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadataV2(
        const ASDVGateway_Client* /*client*/,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        ASDVGateway_PublisherUnitMetadataV2_t* outPublisherUnitMetadata,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (serviceUnitDefinition == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceUnitDefinition is null", outStatus);
    }
    if (outPublisherUnitMetadata == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outPublisherUnitMetadata is null", outStatus);
    }

    if (!std::holds_alternative<sdv_comms::sd::PublisherUnitMetadata>(
                serviceUnitDefinition->unit_metadata)) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      "Not a Publisher unit", outStatus);
    }

    const auto& pubMeta =
            std::get<sdv_comms::sd::PublisherUnitMetadata>(serviceUnitDefinition->unit_metadata);
    outPublisherUnitMetadata->version = pubMeta.GetVersion();
    outPublisherUnitMetadata->messageSizeBytes = pubMeta.GetMessageSize();
    outPublisherUnitMetadata->messageCount = pubMeta.GetMessageCount();
    return copyStrToCStr(pubMeta.GetTopic(), outPublisherUnitMetadata->topicName,
                         sizeof(outPublisherUnitMetadata->topicName), outStatus);
}

}  // extern "C"
