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

#include "libsdvgatewayclient.h"

#include "Conversion.h"
#include "SdvGatewayClientDiscoveryImpl.h"
#include "SdvGatewayClientImpl.h"

#include <aidl/google/sdv/gateway/ISdvGateway.h>
#include <aidl/google/sdv/service_discovery/discovery/IServiceDiscoveryAgent.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>

#include <algorithm>

// The C client struct is declared out of the SDV Gateway client's namespace
struct ASDVGateway_Client {
    std::unique_ptr<android::sdv::gateway::client::SdvGatewayClientImpl> impl;
    std::unique_ptr<android::sdv::gateway::client::SdvGatewayClientDiscoveryImpl> discoveryImpl;
};

namespace android::sdv::gateway::client {

namespace {
using aidl::google::sdv::gateway::IDataTunnelPublication;
using aidl::google::sdv::gateway::ISdvGateway;
using aidl::google::sdv::gateway::ISdvGatewaySession;
using aidl::google::sdv::gateway::SdvGatewayStatusCode;
using aidl::google::sdv::service_discovery::discovery::IServiceDiscoveryAgent;
using android::sdv::gateway::client::SdvGatewayClientImpl;
using ndk::SpAIBinder;

template <typename ServiceType>
ASDVGateway_StatusCode_t waitForService(std::shared_ptr<ServiceType>& outService,
                                        ASDVGateway_Status_t* outStatus) {
    std::string serviceName = ServiceType::descriptor;
    serviceName += "/default";
    if (!AServiceManager_isDeclared(serviceName.c_str())) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      serviceName + " not declared", outStatus);
    }
    SpAIBinder serviceBinder(AServiceManager_waitForService(serviceName.data()));
    auto service = ServiceType::fromBinder(serviceBinder);
    if (service == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_UNAVAILABLE,
                                      serviceName + "not available", outStatus);
    }
    outService = service;
    return ASDVGateway_StatusCode_OK;
}

void fillStatusWithOk(ASDVGateway_Status_t* outStatus) {
    if (outStatus == nullptr) {
        return;
    }

    outStatus->statusCode = ASDVGateway_StatusCode_OK;
    if (outStatus->errorMessage != nullptr && outStatus->maxErrorMessageSize > 0) {
        outStatus->errorMessage[0] = '\0';
    }
}

}  // namespace

namespace {
std::atomic<bool> gIsClientCreated = false;
}

extern "C" {

ASDVGateway_StatusCode_t ASDVGateway_Client_new(ASDVGateway_Client** outClient,
                                                ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (outClient == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "outClient is null",
                                      outStatus);
    }

    if (!ABinderProcess_isThreadPoolStarted()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      "Binder thread pool is not started. The Binder thread pool "
                                      "must be started before attempting to create a client.",
                                      outStatus);
    }

    std::string serviceName = ISdvGateway::descriptor;
    serviceName += "/default";
    if (!AServiceManager_isDeclared(serviceName.c_str())) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      serviceName + " not declared", outStatus);
    }
    SpAIBinder serviceBinder(AServiceManager_waitForService(serviceName.c_str()));
    auto gatewayService = ISdvGateway::fromBinder(serviceBinder);
    if (gatewayService == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_UNAVAILABLE,
                                      serviceName + "not available", outStatus);
    }

    std::shared_ptr<ISdvGatewaySession> session;
    auto binderStatus = gatewayService->createSession(&session);
    if (!binderStatus.isOk()) {
        return fillStatusIfFirstError(binderStatus, outStatus);
    }
    if (session == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "createSession returned null session and ok status",
                                      outStatus);
    }

    auto impl = std::make_unique<SdvGatewayClientImpl>();
    ASDVGateway_StatusCode_t statusCode = impl->initClient(session, outStatus);
    if (statusCode != ASDVGateway_StatusCode_OK) {
        return statusCode;
    }

    if (gIsClientCreated.exchange(true)) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_RESOURCE_EXHAUSTED,
                                      "A single client can be alive per process because its "
                                      "identity is tied to the process.",
                                      outStatus);
    }

    ASDVGateway_Client* result = new ASDVGateway_Client();
    result->impl = std::move(impl);
    result->discoveryImpl = std::make_unique<SdvGatewayClientDiscoveryImpl>(result->impl.get());
    *outClient = result;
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

ASDVGateway_StatusCode_t ASDVGateway_Client_setClientNotificationCallback(
        const ASDVGateway_Client* client, ASDVGateway_ClientNotificationCallback callback,
        void* userData, ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    client->impl->setClientNotificationCallback(callback, userData);
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t ASDVGateway_Client_createServiceFqin(
        const ASDVGateway_Client* client, const char* serviceFqin, uint32_t serviceFqinSize,
        ASDVGateway_ServiceFqin_t* outServiceFqin, ASDVGateway_Status_t* outStatus) {
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->impl->createServiceFqin(serviceFqin, serviceFqinSize, outServiceFqin, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_initComms(
        const ASDVGateway_Client* client, const ASDVGateway_InitCommsParams_t* initCommsParams,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->impl->initComms(initCommsParams, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_getOwnServiceFqin(
        const ASDVGateway_Client* client, ASDVGateway_ServiceFqin_t* outServiceFqin,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->impl->getOwnServiceFqin(outServiceFqin, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_getOwnServiceFqinAsString(
        const ASDVGateway_Client* client, uint32_t maxFqinAsStringSizeBytes, char* outFqinAsString,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->impl->getOwnServiceFqinAsString(maxFqinAsStringSizeBytes, outFqinAsString,
                                                   outStatus);
}

bool ASDVGateway_Client_isRpcAvailable(const ASDVGateway_Client* client) {
    if (client == nullptr) {
        return false;
    }

    return client->impl->isRpcNetworkHandleSetToProc();
}

bool ASDVGateway_Client_isProcessBoundToSdvRpcNetworkInterface(const ASDVGateway_Client* client) {
    if (client == nullptr) {
        return false;
    }

    return client->impl->isProcessBoundToSdvRpcNetworkInterface();
}

ASDVGateway_StatusCode_t ASDVGateway_Client_bindProcessToSdvRpcNetworkInterface(
        const ASDVGateway_Client* client, ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }
    return client->impl->bindProcessToSdvRpcNetworkInterface(outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_unbindProcessFromSdvRpcNetworkInterface(
        const ASDVGateway_Client* client, ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }
    return client->impl->unbindProcessFromSdvRpcNetworkInterface(outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_verifyRpcClientAuthorization(
        const ASDVGateway_Client* client, const char* clientSubjectAlternativeName,
        uint32_t clientSubjectAlternativeNameSize, const char* clientFqinHeader,
        uint32_t clientFqinHeaderSize, const char* serviceUnitName, uint32_t serviceUnitNameSize,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->impl->verifyRpcClientAuthorization(clientSubjectAlternativeName,
                                                      clientSubjectAlternativeNameSize,
                                                      clientFqinHeader, clientFqinHeaderSize,
                                                      serviceUnitName, serviceUnitNameSize,
                                                      outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(
        const ASDVGateway_Client* client,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        ASDVGateway_ServiceUnitIdentifier_t* outServiceUnitIdentifier,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->discoveryImpl->getServiceUnitIdentifier(serviceUnitDefinition,
                                                           outServiceUnitIdentifier, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getUnitType(
        const ASDVGateway_Client* client,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        ASDVGateway_UnitType_t* outUnitType, ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->discoveryImpl->getUnitType(serviceUnitDefinition, outUnitType, outStatus);
}

bool ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata(
        const ASDVGateway_Client* client,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition) {
    if (client == nullptr) {
        return false;
    }
    return client->discoveryImpl->hasServerUnitMetadata(serviceUnitDefinition);
}

bool ASDVGateway_ServiceUnitDefinition_hasPublisherUnitMetadata(
        const ASDVGateway_Client* client,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition) {
    if (client == nullptr) {
        return false;
    }
    return client->discoveryImpl->hasPublisherUnitMetadata(serviceUnitDefinition);
}

ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getValueHolderSizeBytes(
        const ASDVGateway_Client* client,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        uint32_t* outValueHolderSize, ASDVGateway_Status_t* outStatus) {
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }
    return client->discoveryImpl->getValueHolderSizeBytes(serviceUnitDefinition, outValueHolderSize,
                                                          outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getValueHolderBuffer(
        const ASDVGateway_Client* client,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        uint32_t maxValueHolderBufferSize, uint8_t* outValueHolder,
        ASDVGateway_Status_t* outStatus) {
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }
    return client->discoveryImpl->getValueHolderBuffer(serviceUnitDefinition,
                                                       maxValueHolderBufferSize, outValueHolder,
                                                       outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getServerUnitMetadata(
        const ASDVGateway_Client* client,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        ASDVGateway_ServerUnitMetadata_t* outServerUnitMetadata, ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->discoveryImpl->getServerUnitMetadata(serviceUnitDefinition,
                                                        outServerUnitMetadata, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadata(
        const ASDVGateway_Client* client,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        ASDVGateway_PublisherUnitMetadata_t* outPublisherUnitMetadata,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->discoveryImpl->getPublisherUnitMetadata(serviceUnitDefinition,
                                                           outPublisherUnitMetadata, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadataV2(
        const ASDVGateway_Client* client,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        ASDVGateway_PublisherUnitMetadataV2_t* outPublisherUnitMetadata,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->discoveryImpl->getPublisherUnitMetadataV2(serviceUnitDefinition,
                                                             outPublisherUnitMetadata, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_fetchServiceUnitsByType(
        const ASDVGateway_Client* client, const ASDVGateway_UnitType_t* unitType,
        ASDVGateway_FetchServiceUnitsCallback callback, void* userData,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->discoveryImpl->fetchServiceUnitsByType(unitType, callback, userData, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_fetchServiceUnitsByName(
        const ASDVGateway_Client* client, const ASDVGateway_UnitNameDiscoveryArgs_t* unitName,
        ASDVGateway_FetchServiceUnitsCallback callback, void* userData,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->discoveryImpl->fetchServiceUnitsByName(unitName, callback, userData, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_registerListenerForServiceUnitChangeByName(
        const ASDVGateway_Client* client, const ASDVGateway_UnitNameDiscoveryArgs_t* unitName,
        ASDVGateway_ServiceUnitChangeListenerCallback listenerCallback, void* userData,
        ASDVGateway_ServiceUnitChangeByNameListenerHandle** outListenerHandle,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->discoveryImpl->registerListenerForServiceUnitChangeByName(unitName,
                                                                             listenerCallback,
                                                                             userData,
                                                                             outListenerHandle,
                                                                             outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_unregisterListenerForServiceUnitChangeByName(
        const ASDVGateway_Client* client,
        ASDVGateway_ServiceUnitChangeByNameListenerHandle* listenerHandle,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->discoveryImpl->unregisterListenerForServiceUnitChangeByName(listenerHandle,
                                                                               outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_registerListenerForServiceUnitChangeByType(
        const ASDVGateway_Client* client, const ASDVGateway_UnitType_t* unitType,
        ASDVGateway_ServiceUnitChangeListenerCallback listenerCallback, void* userData,
        ASDVGateway_ServiceUnitChangeByTypeListenerHandle** outListenerHandle,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->discoveryImpl->registerListenerForServiceUnitChangeByType(unitType,
                                                                             listenerCallback,
                                                                             userData,
                                                                             outListenerHandle,
                                                                             outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_unregisterListenerForServiceUnitChangeByType(
        const ASDVGateway_Client* client,
        ASDVGateway_ServiceUnitChangeByTypeListenerHandle* listenerHandle,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->discoveryImpl->unregisterListenerForServiceUnitChangeByType(listenerHandle,
                                                                               outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_rpcCredentials(
        const ASDVGateway_Client* client, ASDVGateway_RpcCredentials_t** outRpcCredentials,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->impl->rpcCredentialsForRegisteringServer(outRpcCredentials, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_registerRpcServer(
        const ASDVGateway_Client* client,
        const ASDVGateway_RegisterRpcServerParams_t* registerRpcServerParams,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->impl->registerRpcServer(registerRpcServerParams, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_registerRpcServerWithFd(
        const ASDVGateway_Client* client,
        const ASDVGateway_RegisterRpcServerParams_t* registerRpcServerParams,
        int32_t* outServerSocketFileDescriptor, ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->impl->registerRpcServerWithFd(registerRpcServerParams,
                                                 outServerSocketFileDescriptor, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_unregisterRpcServer(
        const ASDVGateway_Client* client, const ASDVGateway_UnregisterRpcServerParams* params,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->impl->unregisterRpcServer(params, outStatus);
}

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

    return client->impl->findRpcServerByName(findRpcServerByNameParams, outSocketAddress,
                                             outRpcCredentials, outStatus);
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

    return client->impl->findRpcServerByNameWithFd(findRpcServerByNameParams,
                                                   outClientSocketFileDescriptor, outRpcCredentials,
                                                   outStatus);
}

ASDVGateway_CreatePublicationParamsV2_t convertCreatePublicationParamsToV2(
        const ASDVGateway_CreatePublicationParams_t* v1) {
    ASDVGateway_CreatePublicationParamsV2_t v2;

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

ASDVGateway_StatusCode_t ASDVGateway_Client_createPublication(
        const ASDVGateway_Client* client,
        const ASDVGateway_CreatePublicationParams_t* createPublicationParams,
        ASDVGateway_PublicationMetadata_t* outPublicationMetadata,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }
    if (createPublicationParams == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "createPublicationParams is null", outStatus);
    }

    ASDVGateway_CreatePublicationParamsV2_t createPublicationParamsV2 =
            convertCreatePublicationParamsToV2(createPublicationParams);

    return client->impl->createPublicationV2(&createPublicationParamsV2, outPublicationMetadata,
                                             outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_createPublicationV2(
        const ASDVGateway_Client* client,
        const ASDVGateway_CreatePublicationParamsV2_t* createPublicationParams,
        ASDVGateway_PublicationMetadata_t* outPublicationMetadata,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->impl->createPublicationV2(createPublicationParams, outPublicationMetadata,
                                             outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_destroyPublication(ASDVGateway_Client* client,
                                                               int32_t publicationId,
                                                               ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->impl->destroyPublication(publicationId, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_subscribeToPublicationByName(
        const ASDVGateway_Client* client,
        const ASDVGateway_SubscribeToPublicationByNameParams_t* subscribeToPublicationByNameParams,
        const ASDVGateway_Subscriber_Options_t* options,
        ASDVGateway_SubscriptionNotificationCallback notificationCallback,
        void* notificationCallbackUserData,
        ASDVGateway_PublicationMetadata_t* outPublicationMetadata,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->impl->subscribeToPublicationByName(subscribeToPublicationByNameParams, options,
                                                      notificationCallback,
                                                      notificationCallbackUserData,
                                                      outPublicationMetadata, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_setNotificationCallbackForPublicationId(
        const ASDVGateway_Client* client, const int32_t publicationId,
        ASDVGateway_SubscriptionNotificationCallback notificationCallback,
        void* notificationCallbackUserData, ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->impl->setNotificationCallbackForPublicationId(publicationId,
                                                                 notificationCallback,
                                                                 notificationCallbackUserData,
                                                                 outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_unsubscribeFromPublication(
        const ASDVGateway_Client* client, int32_t publicationId, ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->impl->unsubscribeFromPublication(publicationId, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_availableToRead(ASDVGateway_Client* client,
                                                            int32_t srcPublicationId,
                                                            uint32_t* outAvailableToRead,
                                                            ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->impl->availableToRead(srcPublicationId, outAvailableToRead, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_readAvailableMessages(
        ASDVGateway_Client* client, int32_t srcPublicationId, uint8_t* destMessagesBuffer,
        uint32_t destMessagesBufferMaxSize, uint32_t* outActualMessageCount,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->impl->readAvailableMessages(srcPublicationId, destMessagesBuffer,
                                               destMessagesBufferMaxSize, outActualMessageCount,
                                               outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_readLatestAvailableMessages(
        ASDVGateway_Client* client, int32_t srcPublicationId, uint8_t* destMessagesBuffer,
        uint32_t destMessagesBufferMaxSize, uint32_t* outActualMessageCount,
        ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->impl->readLatestAvailableMessages(srcPublicationId, destMessagesBuffer,
                                                     destMessagesBufferMaxSize,
                                                     outActualMessageCount, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_publishMessages(ASDVGateway_Client* client,
                                                            const uint8_t* srcMessagesBuffer,
                                                            uint32_t srcMessagesBufferSize,
                                                            int32_t destPublicationId,
                                                            ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }

    return client->impl->publishMessages(srcMessagesBuffer, srcMessagesBufferSize,
                                         destPublicationId, outStatus);
}

void ASDVGateway_Client_deleteRpcCredentials(ASDVGateway_Client* client,
                                             ASDVGateway_RpcCredentials_t* rpcCredentials) {
    if (client == nullptr) {
        return;
    }

    return client->impl->deleteRpcCredentialsConfig(rpcCredentials);
}
}
}  // namespace android::sdv::gateway::client
