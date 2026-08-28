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

#include "SdvGatewayClientSdkImpl.h"

#include "Conversion.h"

#include <android-base/logging.h>
#include <android-base/no_destructor.h>

#include <algorithm>

namespace android::sdv::gateway::client {

ASDVGateway_StatusCode_t fillStatusIfFirstError(const ::sdv::SdvStatus& sdvStatus,
                                                ASDVGateway_Status_t* outStatus) {
    ASDVGateway_StatusCode_t statusCode = ASDVGateway_StatusCode_UNKNOWN;
    switch (sdvStatus.getStatusCode()) {
        case ::sdv::SdvStatusCode::kOk:
            statusCode = ASDVGateway_StatusCode_OK;
            break;
        case ::sdv::SdvStatusCode::kCancelled:
            statusCode = ASDVGateway_StatusCode_CANCELLED;
            break;
        case ::sdv::SdvStatusCode::kUnknown:
            statusCode = ASDVGateway_StatusCode_UNKNOWN;
            break;
        case ::sdv::SdvStatusCode::kInvalidArgument:
            statusCode = ASDVGateway_StatusCode_INVALID_ARGUMENT;
            break;
        case ::sdv::SdvStatusCode::kDeadlineExceeded:
            statusCode = ASDVGateway_StatusCode_DEADLINE_EXCEEDED;
            break;
        case ::sdv::SdvStatusCode::kNotFound:
            statusCode = ASDVGateway_StatusCode_NOT_FOUND;
            break;
        case ::sdv::SdvStatusCode::kAlreadyExists:
            statusCode = ASDVGateway_StatusCode_ALREADY_EXISTS;
            break;
        case ::sdv::SdvStatusCode::kPermissionDenied:
            statusCode = ASDVGateway_StatusCode_PERMISSION_DENIED;
            break;
        case ::sdv::SdvStatusCode::kResourceExhausted:
            statusCode = ASDVGateway_StatusCode_RESOURCE_EXHAUSTED;
            break;
        case ::sdv::SdvStatusCode::kFailedPrecondition:
            statusCode = ASDVGateway_StatusCode_FAILED_PRECONDITION;
            break;
        case ::sdv::SdvStatusCode::kAborted:
            statusCode = ASDVGateway_StatusCode_ABORTED;
            break;
        case ::sdv::SdvStatusCode::kOutOfRange:
            statusCode = ASDVGateway_StatusCode_OUT_OF_RANGE;
            break;
        case ::sdv::SdvStatusCode::kUnimplemented:
            statusCode = ASDVGateway_StatusCode_UNIMPLEMENTED;
            break;
        case ::sdv::SdvStatusCode::kInternal:
            statusCode = ASDVGateway_StatusCode_INTERNAL;
            break;
        case ::sdv::SdvStatusCode::kUnavailable:
            statusCode = ASDVGateway_StatusCode_UNAVAILABLE;
            break;
        case ::sdv::SdvStatusCode::kDataLoss:
            statusCode = ASDVGateway_StatusCode_DATA_LOSS;
            break;
        case ::sdv::SdvStatusCode::kUnauthenticated:
            statusCode = ASDVGateway_StatusCode_UNAUTHENTICATED;
            break;
    }

    return fillStatusIfFirstError(statusCode, sdvStatus.getMessage(), outStatus);
}

::sdv::SdvStatus toSdvStatus(const ndk::ScopedAStatus& binderStatus) {
    if (binderStatus.isOk()) {
        return ::sdv::SdvStatus(::sdv::SdvStatusCode::kOk);
    }
    const char* message = binderStatus.getMessage();
    std::string msgStr =
            (message != nullptr && *message != '\0') ? message : binderStatus.getDescription();
    if (binderStatus.getExceptionCode() == EX_SERVICE_SPECIFIC) {
        return ::sdv::SdvStatus(static_cast<::sdv::SdvStatusCode>(
                                        binderStatus.getServiceSpecificError()),
                                msgStr);
    }
    return ::sdv::SdvStatus(::sdv::SdvStatusCode::kInternal, msgStr);
}

namespace {

// Unknown VM name; placeholder to allow us to construct a ServiceFqin to pass to GetSdvComms,
// which will ignore whatever VM name we specify.  The actual VM name will be retrievable via
// GetOwnServiceFqin after initialization.
constexpr char kUnknownVmName[] = "unknown";
constexpr char kDefaultInstanceName[] = "default";

::sdv::SdvResult<sdv_comms::id::ServiceFqin> ParseServiceFqinFromInitCommsParams(
        const ASDVGateway_InitCommsParams_t* initCommsParams) {
    std::string packageName;
    if (!charBufferToString(initCommsParams->packageName, packageName)) {
        return android::base::unexpected<::sdv::SdvStatus>(
                ::sdv::SdvStatus(::sdv::SdvStatusCode::kInvalidArgument,
                                 "initCommsParams->packageName too long"));
    }
    std::string serviceBundleName;
    if (!charBufferToString(initCommsParams->serviceBundleName, serviceBundleName)) {
        return android::base::unexpected<::sdv::SdvStatus>(
                ::sdv::SdvStatus(::sdv::SdvStatusCode::kInvalidArgument,
                                 "initCommsParams->serviceBundleName too long"));
    }
    std::string serviceInstanceName;
    if (!charBufferToString(initCommsParams->serviceInstanceName, serviceInstanceName)) {
        return android::base::unexpected<::sdv::SdvStatus>(
                ::sdv::SdvStatus(::sdv::SdvStatusCode::kInvalidArgument,
                                 "initCommsParams->serviceInstanceName too long"));
    }
    if (serviceInstanceName.empty()) {
        serviceInstanceName = kDefaultInstanceName;
    }

    return sdv_comms::id::ServiceFqin::Create(kUnknownVmName, packageName, serviceBundleName,
                                              serviceInstanceName);
}

GetSdvCommsFn& SdvCommsFactoryInstance() {
    static android::base::NoDestructor<GetSdvCommsFn> factory(sdv_comms::GetSdvComms);
    return *factory;
}

::sdv::SdvResult<std::reference_wrapper<sdv_comms::SdvComms>> GetSdvComms(
        const sdv_comms::id::ServiceFqin& fqin) {
    return SdvCommsFactoryInstance()(fqin);
}

ASDVGateway_StatusCode_t sdkFqinToGatewayFqin(const sdv_comms::id::ServiceFqin& fqin,
                                              ASDVGateway_ServiceFqin_t* outServiceFqin,
                                              ASDVGateway_Status_t* outStatus) {
    if (!stringViewToCharBuffer(fqin.sdv_vm_name(), outServiceFqin->sdvVmName) ||
        !stringViewToCharBuffer(fqin.sdv_package_name(), outServiceFqin->packageName) ||
        !stringViewToCharBuffer(fqin.service_bundle_name(), outServiceFqin->serviceBundleName) ||
        !stringViewToCharBuffer(fqin.service_instance_name(),
                                outServiceFqin->serviceInstanceName)) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL, "buffer size mismatch",
                                      outStatus);
    }
    return ASDVGateway_StatusCode_OK;
}

}  // namespace

void OverrideGetSdvCommsFnForTesting(GetSdvCommsFn fn) {
    if (!fn) {
        fn = sdv_comms::GetSdvComms;
    }
    SdvCommsFactoryInstance() = fn;
}

ASDVGateway_StatusCode_t InitComms(const ASDVGateway_InitCommsParams_t* initCommsParams,
                                   sdv_comms::SdvComms** outSdvComms,
                                   ASDVGateway_Status_t* outStatus) {
    if (initCommsParams == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "initCommsParams is null", outStatus);
    }
    if (outSdvComms == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outSdvComms is null", outStatus);
    }

    auto fqin_result = ParseServiceFqinFromInitCommsParams(initCommsParams);
    if (!fqin_result.has_value()) {
        return fillStatusIfFirstError(fqin_result.error(), outStatus);
    }

    auto sdv_comms_result = GetSdvComms(fqin_result.value());
    if (!sdv_comms_result.has_value()) {
        return fillStatusIfFirstError(sdv_comms_result.error(), outStatus);
    }

    *outSdvComms = &sdv_comms_result.value().get();
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t CreateServiceFqin(const char* serviceFqin, uint32_t serviceFqinSize,
                                           ASDVGateway_ServiceFqin_t* outServiceFqin,
                                           ASDVGateway_Status_t* outStatus) {
    if (serviceFqin == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceFqin is null", outStatus);
    }

    if (outServiceFqin == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outServiceFqin is null", outStatus);
    }

    auto fqin_result =
            sdv_comms::id::ServiceFqin::FromString(std::string(serviceFqin, serviceFqinSize));
    if (!fqin_result.has_value()) {
        return fillStatusIfFirstError(fqin_result.error(), outStatus);
    }

    return sdkFqinToGatewayFqin(fqin_result.value(), outServiceFqin, outStatus);
}

ASDVGateway_StatusCode_t GetOwnServiceFqin(const sdv_comms::SdvComms& sdvComms,
                                           ASDVGateway_ServiceFqin_t* outServiceFqin,
                                           ASDVGateway_Status_t* outStatus) {
    if (!outServiceFqin) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outServiceFqin is null", outStatus);
    }

    auto self_identity_result = sdvComms.GetSelfIdentity();
    if (!self_identity_result.has_value()) {
        return fillStatusIfFirstError(self_identity_result.error(), outStatus);
    }
    return sdkFqinToGatewayFqin(self_identity_result.value().fqin(), outServiceFqin, outStatus);
}

ASDVGateway_StatusCode_t GetOwnServiceFqinAsString(const sdv_comms::SdvComms& sdvComms,
                                                   uint32_t maxFqinAsStringSizeBytes,
                                                   char* outFqinAsString,
                                                   ASDVGateway_Status_t* outStatus) {
    if (!outFqinAsString) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outFqinAsString is null", outStatus);
    }

    auto self_identity_result = sdvComms.GetSelfIdentity();
    if (!self_identity_result.has_value()) {
        return fillStatusIfFirstError(self_identity_result.error(), outStatus);
    }
    auto fqin_string = self_identity_result.value().fqin().ToString();
    return copyStrToCStr(fqin_string, outFqinAsString, maxFqinAsStringSizeBytes, outStatus);
}

}  // namespace android::sdv::gateway::client

extern "C" {

bool ASDVGateway_Client_isRpcAvailable(const ASDVGateway_Client* client) {
    // Duplicate pre-SDK implementation that returns true whenever client is non-null.
    return client != nullptr;
}

bool ASDVGateway_Client_isProcessBoundToSdvRpcNetworkInterface(const ASDVGateway_Client* client) {
    // Duplicate pre-SDK implementation that returns true whenever client is non-null.
    return client != nullptr;
}

ASDVGateway_StatusCode_t ASDVGateway_Client_bindProcessToSdvRpcNetworkInterface(
        const ASDVGateway_Client* client, ASDVGateway_Status_t* outStatus) {
    // Duplicate pre-SDK implementation that "succeeds" whenever client is non-null.
    android::sdv::gateway::client::fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return android::sdv::gateway::client::
                fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                       outStatus);
    }
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t ASDVGateway_Client_unbindProcessFromSdvRpcNetworkInterface(
        const ASDVGateway_Client* client, ASDVGateway_Status_t* outStatus) {
    // Duplicate pre-SDK implementation that "succeeds" whenever client is non-null.
    android::sdv::gateway::client::fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return android::sdv::gateway::client::
                fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                       outStatus);
    }
    return ASDVGateway_StatusCode_OK;
}

}  // extern "C"
