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

#pragma once

#include "libsdvgatewayclient.h"

#include <aidl/google/sdv/service_discovery/common/UnitType.h>
#include <aidl/google/sdv/service_discovery/discovery/ServiceUnitDefinition.h>
#include <aidl/google/sdv/service_discovery/discovery/UnitNameParameters.h>
#include <android/binder_auto_utils.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace android::sdv::gateway::client {

// Copies a std::string to a char array.
ASDVGateway_StatusCode_t copyStrToCStr(const std::string& srcValue, char* destCStr,
                                       size_t destCStrSize, ASDVGateway_Status_t* outStatus);
// Copies a null-terminated C string to a std::string.
// srcMaxSize is the size of the source buffer, including the null terminator.
// Returns false if the string is not null-terminated within srcMaxSize bytes.
bool copyCStrToStr(const char* srcCStr, size_t srcMaxSize, std::string& outValue);

// Copies a null-terminated C string to a std::optional<std::string>.
// srcMaxSize is the size of the source buffer, including the null terminator.
// Returns false if the string is not null-terminated within srcMaxSize bytes.
// If the string is empty, outValue will be set to std::nullopt.
bool copyCStrToStr(const char* srcCStr, size_t srcMaxSize, std::optional<std::string>& outValue);

template <size_t N>
bool charBufferToString(const char (&buffer)[N], std::string& outValue) {
    return copyCStrToStr(buffer, N, outValue);
}

// Copies a string view to a fixed-size char buffer and adds a null terminator.
// Returns false if the buffer is not large enough to hold the string view plus a null terminator.
template <size_t N>
bool stringViewToCharBuffer(std::string_view sv, char (&buffer)[N]) {
    if (sv.size() >= N) {
        return false;
    }
    sv.copy(buffer, sv.size());
    buffer[sv.size()] = '\0';
    return true;
}

ASDVGateway_StatusCode_t parseHostAndPort(const std::string& hostAndPort,
                                          ASDVGateway_SocketAddress_t* outSocketAddress,
                                          ASDVGateway_Status_t* outStatus);

std::vector<uint8_t> convertApplicationMetadataToVector(
        const ASDVGateway_ApplicationMetadata_t& appMetadata);

// Fills the status struct with the an error code and error message, if the status is OK. We're not
// overwriting errors because the first error is the most relevant one for debugging.
// This method should only be used at the exit of a method.
ASDVGateway_StatusCode_t fillStatusIfFirstError(ASDVGateway_StatusCode_t statusCode,
                                                const std::string& errorMessage,
                                                ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t fillStatusIfFirstError(const ndk::ScopedAStatus& binderStatus,
                                                ASDVGateway_Status_t* outStatus);

void fillStatusWithOk(ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t fillServiceFqinFromAidl(
        const aidl::google::sdv::identity::ServiceFqin& aidlServiceFqin,
        ASDVGateway_ServiceFqin_t* outServiceFqin, ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t parseServiceFqinFromCStr(
        const char* serviceFqinCStr, const size_t serviceFqinSize,
        aidl::google::sdv::identity::ServiceFqin* aidlServiceFqin, ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t fillAidlUnitNameParameters(
        const ASDVGateway_UnitNameDiscoveryArgs_t* unitNameDiscoveryArgs,
        aidl::google::sdv::service_discovery::discovery::UnitNameParameters*
                outAidlUnitNameParameters,
        ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t fillAidlUnitNameParameters(
        const ASDVGateway_SubscribeToPublicationByNameParams_t* params,
        aidl::google::sdv::service_discovery::discovery::UnitNameParameters*
                outAidlUnitNameParameters,
        ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t fillAidlUnitType(
        const ASDVGateway_UnitType_t* unitType,
        aidl::google::sdv::service_discovery::common::UnitType* outAidlUnitType,
        ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t fillUnitTypeFromAidl(
        const aidl::google::sdv::service_discovery::common::UnitType& aidlUnitType,
        ASDVGateway_UnitType_t* outUnitType, ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t fillServiceUnitIdentifierFromAidl(
        const aidl::google::sdv::service_discovery::discovery::ServiceUnitDefinition&
                aidlServiceUnitDefinition,
        ASDVGateway_ServiceUnitIdentifier_t* outServiceUnitIdentifier,
        ASDVGateway_Status_t* outStatus);

ASDVGateway_CreatePublicationParamsV2_t convertCreatePublicationParamsToV2(
        const ASDVGateway_CreatePublicationParams_t* v1);

}  // namespace android::sdv::gateway::client
