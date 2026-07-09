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

#define LOG_TAG "libsdvgatewayclient_sdk"

#include "Conversion.h"
#include "NotificationExecutor.h"
#include "PublicationManager.h"
#include "SdvGatewayClientSdkImpl.h"
#include "SubscriptionManager.h"
#include "libsdvgatewayclient.h"

#include <aidl/google/sdv/rpc/IRpcAgent.h>
#include <android-base/logging.h>
#include <android/binder_process.h>

#include <atomic>
#include <memory>

ASDVGateway_StatusCode_t ASDVGateway_Client::init(sdv_comms::SdvComms& sdvComms,
                                                  ASDVGateway_Status_t* outStatus) const {
    mPubMgr =
            std::make_unique<android::sdv::gateway::client::PublicationManager>(sdvComms,
                                                                                mPublicationIdSeq);
    mSubMgr = std::make_unique<
            android::sdv::gateway::client::SubscriptionManager>(sdvComms, mPublicationIdSeq,
                                                                mNotificationExecutor);
    auto credentialsManagerResult =
            android::sdv::gateway::client::RpcCredentialsManager::Create(mNotificationExecutor,
                                                                         sdvComms);
    if (!credentialsManagerResult.has_value()) {
        return android::sdv::gateway::client::fillStatusIfFirstError(credentialsManagerResult
                                                                             .error(),
                                                                     outStatus);
    }
    mRpcCredentialsManager = std::move(credentialsManagerResult.value());

    auto rpcAgentResult =
            android::sdv::gateway::client::waitForService<aidl::google::sdv::rpc::IRpcAgent>();
    if (!rpcAgentResult.has_value()) {
        return android::sdv::gateway::client::fillStatusIfFirstError(rpcAgentResult.error(),
                                                                     outStatus);
    }

    auto discoveryResult =
            android::sdv::gateway::client::RpcDiscovery::Create(*mRpcCredentialsManager, sdvComms,
                                                                std::move(rpcAgentResult.value()));
    if (!discoveryResult.has_value()) {
        return android::sdv::gateway::client::fillStatusIfFirstError(discoveryResult.error(),
                                                                     outStatus);
    }
    mRpcDiscovery = std::move(discoveryResult.value());

    mSdvComms = &sdvComms;

    return ASDVGateway_StatusCode_OK;
}

namespace android::sdv::gateway::client {
namespace {

std::atomic<bool> gIsClientCreated = false;

}  // namespace

extern "C" {

ASDVGateway_StatusCode_t ASDVGateway_Client_new(ASDVGateway_Client** outClient,
                                                ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (outClient == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "outClient is null",
                                      outStatus);
    }

    if (gIsClientCreated.exchange(true)) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_RESOURCE_EXHAUSTED,
                                      "A single client can be alive per process because its "
                                      "identity is tied to the process.",
                                      outStatus);
    }

    *outClient = new ASDVGateway_Client();
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t ASDVGateway_Client_delete(ASDVGateway_Client* client,
                                                   ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    delete client;
    gIsClientCreated.store(false);
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t ASDVGateway_Client_initComms(
        const ASDVGateway_Client* client, const ASDVGateway_InitCommsParams_t* initCommsParams,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    if (client->isInitialized()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      "client already initialized", outStatus);
    }

    sdv_comms::SdvComms* sdvComms = nullptr;
    ASDVGateway_StatusCode_t initStatus = InitComms(initCommsParams, &sdvComms, outStatus);
    if (initStatus != ASDVGateway_StatusCode_OK) {
        return initStatus;
    }
    if (sdvComms == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      "Comms could not be initialized", outStatus);
    }

    return client->init(*sdvComms, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_getOwnServiceFqin(
        const ASDVGateway_Client* client, ASDVGateway_ServiceFqin_t* outServiceFqin,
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

    return GetOwnServiceFqin(*client->getSdvComms(), outServiceFqin, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_getOwnServiceFqinAsString(
        const ASDVGateway_Client* client, uint32_t maxFqinAsStringSizeBytes, char* outFqinAsString,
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

    return GetOwnServiceFqinAsString(*client->getSdvComms(), maxFqinAsStringSizeBytes,
                                     outFqinAsString, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_verifyRpcClientAuthorization(
        const ASDVGateway_Client* /*client*/, const char* /*clientSubjectAlternativeName*/,
        uint32_t /*clientSubjectAlternativeNameSize*/, const char* /*clientFqinHeader*/,
        uint32_t /*clientFqinHeaderSize*/, const char* /*serviceUnitName*/,
        uint32_t /*serviceUnitNameSize*/, ASDVGateway_Status_t* /*outStatus*/) {
    return ASDVGateway_StatusCode_UNIMPLEMENTED;
}

ASDVGateway_StatusCode_t ASDVGateway_Client_createServiceFqin(
        const ASDVGateway_Client* client, const char* serviceFqin, uint32_t serviceFqinSize,
        ASDVGateway_ServiceFqin_t* outServiceFqin, ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return CreateServiceFqin(serviceFqin, serviceFqinSize, outServiceFqin, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_rpcCredentials(
        const ASDVGateway_Client* /*client*/, ASDVGateway_RpcCredentials_t** /*outRpcCredentials*/,
        ASDVGateway_Status_t* /*outStatus*/) {
    return ASDVGateway_StatusCode_UNIMPLEMENTED;
}

ASDVGateway_StatusCode_t ASDVGateway_Client_registerRpcServer(
        const ASDVGateway_Client* /*client*/,
        const ASDVGateway_RegisterRpcServerParams_t* /*registerRpcServerParams*/,
        ASDVGateway_Status_t* /*outStatus*/) {
    return ASDVGateway_StatusCode_UNIMPLEMENTED;
}

ASDVGateway_StatusCode_t ASDVGateway_Client_registerRpcServerWithFd(
        const ASDVGateway_Client* /*client*/,
        const ASDVGateway_RegisterRpcServerParams_t* /*registerRpcServerParams*/,
        int32_t* /*outServerSocketFileDescriptor*/, ASDVGateway_Status_t* /*outStatus*/) {
    return ASDVGateway_StatusCode_UNIMPLEMENTED;
}

ASDVGateway_StatusCode_t ASDVGateway_Client_unregisterRpcServer(
        const ASDVGateway_Client* /*client*/,
        const ASDVGateway_UnregisterRpcServerParams* /*params*/,
        ASDVGateway_Status_t* /*outStatus*/) {
    return ASDVGateway_StatusCode_UNIMPLEMENTED;
}
}

}  // namespace android::sdv::gateway::client
