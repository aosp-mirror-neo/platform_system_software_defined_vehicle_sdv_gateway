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

#include <aidl/google/sdv/gateway/CreatePublicationParams.h>
#include <aidl/google/sdv/gateway/FindRpcServerByNameParams.h>
#include <aidl/google/sdv/gateway/InitCommsParams.h>
#include <aidl/google/sdv/gateway/RegisterRpcServerParams.h>
#include <aidl/google/sdv/gateway/SubscribeToPublicationByNameParams.h>
#include <aidl/google/sdv/service_discovery/common/UnitType.h>
#include <aidl/google/sdv/service_discovery/discovery/ServiceUnitDefinition.h>
#include <aidl/google/sdv/service_discovery/discovery/UnitNameParameters.h>
#include <android/binder_auto_utils.h>

#include <string>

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

// Fills the status struct with the an error code and error message, if the status is OK. We're not
// overwriting errors because the first error is the most relevant one for debugging.
// This method should only be used at the exit of a method.
ASDVGateway_StatusCode_t fillStatusIfFirstError(ASDVGateway_StatusCode_t statusCode,
                                                const std::string& errorMessage,
                                                ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t fillStatusIfFirstError(const ndk::ScopedAStatus& binderStatus,
                                                ASDVGateway_Status_t* outStatus);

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

ASDVGateway_StatusCode_t fillAidlInitCommsParams(
        const ASDVGateway_InitCommsParams_t* initCommsParams,
        aidl::google::sdv::gateway::InitCommsParams* outAidlParams,
        ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t fillAidlRegisterRpcServerParams(
        const ASDVGateway_RegisterRpcServerParams_t* registerRpcServerParams,
        aidl::google::sdv::gateway::RegisterRpcServerParams* outAidlParams,
        ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t fillAidlFindRpcServerByNameParams(
        const ASDVGateway_FindRpcServerByNameParams_t* findRpcServerByNameParams,
        aidl::google::sdv::gateway::FindRpcServerByNameParams* outAidlParams,
        ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t fillAidlCreatePublicationParams(
        const ASDVGateway_CreatePublicationParams_t* createPublicationParams,
        aidl::google::sdv::gateway::CreatePublicationParams* outAidlParams,
        ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t fillAidlSubscribeToPublicationByNameParams(
        const ASDVGateway_SubscribeToPublicationByNameParams_t* subscribeToPublicationByNameParams,
        aidl::google::sdv::gateway::SubscribeToPublicationByNameParams* outAidlParams,
        ASDVGateway_Status_t* outStatus);

}  // namespace android::sdv::gateway::client
