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

#define LOG_TAG "libsdvgatewayclient_sdk_discovery"

#include "RpcDiscovery.h"

#include "Conversion.h"
#include "SdvGatewayClientSdkImpl.h"
#include "ServiceDiscoveryCommon.h"
#include "TlsCert.h"

#include <android-base/scopeguard.h>
#include <android/binder_auto_utils.h>
#include <android/binder_manager.h>
#include <log/log.h>

#include <vector>

namespace android::sdv::gateway::client {

using ndk::ScopedAStatus;
using ndk::SpAIBinder;

namespace {

// TODO: Move this into Conversion.cpp once we're ready for that module to depend on libsdvstatus
::sdv::SdvResult<ASDVGateway_SocketAddress_t> parseHostAndPort(const std::string& hostAndPort) {
    ASDVGateway_SocketAddress_t socketAddress{};
    char errorMsg[2048] = {0};
    ASDVGateway_Status_t status{
            .statusCode = ASDVGateway_StatusCode_OK,
            .errorMessage = errorMsg,
            .maxErrorMessageSize = sizeof(errorMsg),
    };
    auto statusCode =
            android::sdv::gateway::client::parseHostAndPort(hostAndPort, &socketAddress, &status);
    if (statusCode != ASDVGateway_StatusCode_OK) {
        return android::base::unexpected(
                ::sdv::SdvStatus(static_cast<::sdv::SdvStatusCode>(statusCode),
                                 std::string(errorMsg)));
    }
    return socketAddress;
}

}  // namespace

::sdv::SdvResult<std::unique_ptr<RpcDiscovery>> RpcDiscovery::Create(
        RpcCredentialsManager& rpcCredentialsManager, const sdv_comms::SdvComms& sdvComms,
        std::shared_ptr<aidl::google::sdv::rpc::IRpcAgent> rpcAgent) {
    if (rpcAgent == nullptr) {
        return android::base::unexpected(::sdv::SdvStatus(::sdv::SdvStatusCode::kInvalidArgument,
                                                          "rpcAgent cannot be null"));
    }
    auto discovery = std::unique_ptr<RpcDiscovery>(
            new RpcDiscovery(rpcCredentialsManager, sdvComms, std::move(rpcAgent)));
    return discovery;
}

RpcDiscovery::RpcDiscovery(RpcCredentialsManager& rpcCredentialsManager,
                           const sdv_comms::SdvComms& sdvComms,
                           std::shared_ptr<aidl::google::sdv::rpc::IRpcAgent> rpcAgent) :
      mRpcCredentialsManager(rpcCredentialsManager),
      mSdvComms(sdvComms),
      mRpcAgent(std::move(rpcAgent)) {}

::sdv::SdvStatus RpcDiscovery::findRpcServerByName(
        const ASDVGateway_FindRpcServerByNameParams_t* findRpcServerByNameParams,
        ASDVGateway_SocketAddress_t* outSocketAddress,
        ASDVGateway_RpcCredentials_t** outRpcCredentials) {
    if (outSocketAddress == nullptr) {
        return ::sdv::SdvStatus(::sdv::SdvStatusCode::kInvalidArgument, "outSocketAddress is null");
    }
    if (outRpcCredentials == nullptr) {
        return ::sdv::SdvStatus(::sdv::SdvStatusCode::kInvalidArgument,
                                "outRpcCredentialsConfig is null");
    }

    auto findResult = findRpcServer(findRpcServerByNameParams);
    if (!findResult.has_value()) {
        return findResult.error();
    }
    const auto& unitId = findResult.value();

    std::string ipAndPortString;
    ScopedAStatus status =
            mRpcAgent->getAddressConnection(unitId.service_identity().sid(),
                                            std::string(unitId.unit_name()), &ipAndPortString);
    if (!status.isOk()) {
        return toSdvStatus(status);
    }

    auto parseResult = parseHostAndPort(ipAndPortString);
    if (!parseResult.has_value()) {
        return parseResult.error();
    }

    auto credsResult =
            mRpcCredentialsManager.createRpcCredentials(unitId.service_identity().fqin());
    if (!credsResult.has_value()) {
        return credsResult.error();
    }

    *outSocketAddress = parseResult.value();
    *outRpcCredentials = credsResult.value();

    return ::sdv::SdvStatus(::sdv::SdvStatusCode::kOk);
}

::sdv::SdvStatus RpcDiscovery::findRpcServerByNameWithFd(
        const ASDVGateway_FindRpcServerByNameParams_t* findRpcServerByNameParams,
        int32_t* outSocketFileDescriptor, ASDVGateway_RpcCredentials_t** outRpcCredentials) {
    if (outSocketFileDescriptor == nullptr) {
        return ::sdv::SdvStatus(::sdv::SdvStatusCode::kInvalidArgument,
                                "outSocketFileDescriptor is null");
    }
    if (outRpcCredentials == nullptr) {
        return ::sdv::SdvStatus(::sdv::SdvStatusCode::kInvalidArgument,
                                "outRpcCredentialsConfig is null");
    }

    auto findResult = findRpcServer(findRpcServerByNameParams);
    if (!findResult.has_value()) {
        return findResult.error();
    }
    const auto& unitId = findResult.value();

    ndk::ScopedFileDescriptor scopedFd;
    ScopedAStatus status = mRpcAgent->getFdConnection(unitId.service_identity().sid(),
                                                      std::string(unitId.unit_name()), &scopedFd);
    if (!status.isOk()) {
        return toSdvStatus(status);
    }

    auto credsResult =
            mRpcCredentialsManager.createRpcCredentials(unitId.service_identity().fqin());
    if (!credsResult.has_value()) {
        return credsResult.error();
    }

    *outSocketFileDescriptor = scopedFd.release();
    *outRpcCredentials = credsResult.value();

    return ::sdv::SdvStatus(::sdv::SdvStatusCode::kOk);
}

::sdv::SdvResult<sdv_comms::id::UnitIdentifier> RpcDiscovery::findRpcServer(
        const ASDVGateway_FindRpcServerByNameParams_t* findRpcServerByNameParams) {
    if (findRpcServerByNameParams == nullptr) {
        return android::base::unexpected(::sdv::SdvStatus(::sdv::SdvStatusCode::kInvalidArgument,
                                                          "findRpcServerByNameParams is null"));
    }

    auto sdkUnitNameResult = toSdkUnitNameDiscoveryArgs(findRpcServerByNameParams);
    if (!sdkUnitNameResult.has_value()) {
        return android::base::unexpected(sdkUnitNameResult.error());
    }

    auto listResult = mSdvComms.ListUnitsByName(sdkUnitNameResult.value());
    if (!listResult.has_value()) {
        return android::base::unexpected(listResult.error());
    }

    const auto& serviceUnitDefinitions = listResult.value();
    if (serviceUnitDefinitions.empty()) {
        return android::base::unexpected(
                ::sdv::SdvStatus(::sdv::SdvStatusCode::kNotFound, "No services found"));
    }

    return serviceUnitDefinitions[0].unit_identifier;
}

extern "C" {

ASDVGateway_StatusCode_t ASDVGateway_Client_findRpcServerByName(
        const ASDVGateway_Client* client,
        const ASDVGateway_FindRpcServerByNameParams_t* findRpcServerByNameParams,
        ASDVGateway_SocketAddress_t* outSocketAddress,
        ASDVGateway_RpcCredentials_t** outRpcCredentials, ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }
    if (!client->isInitialized()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      "Comms is not initialized", outStatus);
    }
    ::sdv::SdvStatus status =
            client->getRpcDiscovery()->findRpcServerByName(findRpcServerByNameParams,
                                                           outSocketAddress, outRpcCredentials);
    return fillStatusIfFirstError(status, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_findRpcServerByNameWithFd(
        const ASDVGateway_Client* client,
        const ASDVGateway_FindRpcServerByNameParams_t* findRpcServerByNameParams,
        int32_t* outClientSocketFileDescriptor, ASDVGateway_RpcCredentials_t** outRpcCredentials,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }
    if (!client->isInitialized()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      "Comms is not initialized", outStatus);
    }
    ::sdv::SdvStatus status =
            client->getRpcDiscovery()->findRpcServerByNameWithFd(findRpcServerByNameParams,
                                                                 outClientSocketFileDescriptor,
                                                                 outRpcCredentials);
    return fillStatusIfFirstError(status, outStatus);
}

}  // extern "C"

}  // namespace android::sdv::gateway::client
