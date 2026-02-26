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

#include <gmock/gmock.h>

#include <memory>

namespace android::sdv::gateway::client {
namespace test {

class MockableLibSdvgatewayClient {
public:
    virtual ~MockableLibSdvgatewayClient() = default;

    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_new(ASDVGateway_Client** outClient,
                                                            ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_delete(ASDVGateway_Client* client,
                                                               ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_setClientNotificationCallback(
            const ASDVGateway_Client* client, ASDVGateway_ClientNotificationCallback callback,
            void* userData, ASDVGateway_Status_t* outStatus) = 0;
    virtual void ASDVGateway_Client_deleteRpcCredentials(
            ASDVGateway_Client* client, ASDVGateway_RpcCredentials_t* rpcCredentials) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_initComms(
            const ASDVGateway_Client* client, const ASDVGateway_InitCommsParams_t* initCommsParams,
            ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_getOwnServiceFqin(
            const ASDVGateway_Client* client, ASDVGateway_ServiceFqin_t* outServiceFqin,
            ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_getOwnServiceFqinAsString(
            const ASDVGateway_Client* client, uint32_t maxFqinAsStringSizeBytes,
            char* outFqinAsString, ASDVGateway_Status_t* outStatus) = 0;
    virtual bool ASDVGateway_Client_isRpcAvailable(const ASDVGateway_Client* client) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_verifyRpcClientAuthorization(
            const ASDVGateway_Client* client, const char* clientSubjectAlternativeName,
            uint32_t clientSubjectAlternativeNameSize, const char* clientFqinHeader,
            uint32_t clientFqinHeaderSize, const char* serviceUnitName,
            uint32_t serviceUnitNameSize, ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_createServiceFqin(
            const ASDVGateway_Client* client, const char* serviceFqin, uint32_t serviceFqinSize,
            ASDVGateway_ServiceFqin_t* outServiceFqin, ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(
            const ASDVGateway_Client* client,
            const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
            ASDVGateway_ServiceUnitIdentifier_t* outServiceUnitIdentifier,
            ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getUnitType(
            const ASDVGateway_Client* client,
            const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
            ASDVGateway_UnitType_t* outUnitType, ASDVGateway_Status_t* outStatus) = 0;
    virtual bool ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata(
            const ASDVGateway_Client* client,
            const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition) = 0;
    virtual bool ASDVGateway_ServiceUnitDefinition_hasPublisherUnitMetadata(
            const ASDVGateway_Client* client,
            const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getValueHolderSizeBytes(
            const ASDVGateway_Client* client,
            const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
            uint32_t* outValueHolderSize, ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getValueHolderBuffer(
            const ASDVGateway_Client* client,
            const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
            uint32_t maxValueHolderBufferSize, uint8_t* outValueHolder,
            ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getServerUnitMetadata(
            const ASDVGateway_Client* client,
            const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
            ASDVGateway_ServerUnitMetadata_t* outServerUnitMetadata,
            ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadata(
            const ASDVGateway_Client* client,
            const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
            ASDVGateway_PublisherUnitMetadata_t* outPublisherUnitMetadata,
            ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadataV2(
            const ASDVGateway_Client* client,
            const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
            ASDVGateway_PublisherUnitMetadataV2_t* outPublisherUnitMetadata,
            ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_registerListenerForServiceUnitChangeByType(
            const ASDVGateway_Client* client, const ASDVGateway_UnitType_t* unitType,
            ASDVGateway_ServiceUnitChangeListenerCallback listenerCallback, void* userData,
            ASDVGateway_ServiceUnitChangeByTypeListenerHandle** outListenerHandle,
            ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t
    ASDVGateway_Client_unregisterListenerForServiceUnitChangeByType(
            const ASDVGateway_Client* client,
            ASDVGateway_ServiceUnitChangeByTypeListenerHandle* listenerHandle,
            ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_registerListenerForServiceUnitChangeByName(
            const ASDVGateway_Client* client, const ASDVGateway_UnitNameDiscoveryArgs_t* unitName,
            ASDVGateway_ServiceUnitChangeListenerCallback listenerCallback, void* userData,
            ASDVGateway_ServiceUnitChangeByNameListenerHandle** outListenerHandle,
            ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t
    ASDVGateway_Client_unregisterListenerForServiceUnitChangeByName(
            const ASDVGateway_Client* client,
            ASDVGateway_ServiceUnitChangeByNameListenerHandle* listenerHandle,
            ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_fetchServiceUnitsByType(
            const ASDVGateway_Client* client, const ASDVGateway_UnitType_t* unitType,
            ASDVGateway_FetchServiceUnitsCallback callback, void* userData,
            ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_fetchServiceUnitsByName(
            const ASDVGateway_Client* client, const ASDVGateway_UnitNameDiscoveryArgs_t* unitName,
            ASDVGateway_FetchServiceUnitsCallback callback, void* userData,
            ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_rpcCredentials(
            const ASDVGateway_Client* client, ASDVGateway_RpcCredentials_t** outRpcCredentials,
            ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_registerRpcServer(
            const ASDVGateway_Client* client,
            const ASDVGateway_RegisterRpcServerParams_t* registerRpcServerParams,
            ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_registerRpcServerWithFd(
            const ASDVGateway_Client* client,
            const ASDVGateway_RegisterRpcServerParams_t* registerRpcServerParams,
            int32_t* outServerSocketFileDescriptor, ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_findRpcServerByName(
            const ASDVGateway_Client* client,
            const ASDVGateway_FindRpcServerByNameParams_t* findRpcServerByNameParams,
            ASDVGateway_SocketAddress_t* outSocketAddress,
            ASDVGateway_RpcCredentials_t** outRpcCredentials, ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_findRpcServerByNameWithFd(
            const ASDVGateway_Client* client,
            const ASDVGateway_FindRpcServerByNameParams_t* findRpcServerByNameParams,
            int32_t* outClientSocketFileDescriptor,
            ASDVGateway_RpcCredentials_t** outRpcCredentials, ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_createPublication(
            const ASDVGateway_Client* client,
            const ASDVGateway_CreatePublicationParams_t* createPublicationParams,
            ASDVGateway_PublicationMetadata_t* outPublicationMetadata,
            ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_createPublicationV2(
            const ASDVGateway_Client* client,
            const ASDVGateway_CreatePublicationParamsV2_t* createPublicationParams,
            ASDVGateway_PublicationMetadata_t* outPublicationMetadata,
            ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_destroyPublication(
            ASDVGateway_Client* client, int32_t publicationId, ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_subscribeToPublicationByName(
            const ASDVGateway_Client* client,
            const ASDVGateway_SubscribeToPublicationByNameParams_t*
                    subscribeToPublicationByNameParams,
            const ASDVGateway_Subscriber_Options_t* options,
            ASDVGateway_SubscriptionNotificationCallback notificationCallback,
            void* notificationCallbackUserData,
            ASDVGateway_PublicationMetadata_t* outPublicationMetadata,
            ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_setNotificationCallbackForPublicationId(
            const ASDVGateway_Client* client, const int32_t publicationId,
            ASDVGateway_SubscriptionNotificationCallback notificationCallback,
            void* notificationCallbackUserData, ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_unsubscribeFromPublication(
            const ASDVGateway_Client* client, int32_t publicationId,
            ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_availableToRead(
            ASDVGateway_Client* client, int32_t srcPublicationId, uint32_t* outAvailableToRead,
            ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_readAvailableMessages(
            ASDVGateway_Client* client, int32_t srcPublicationId, uint8_t* destMessagesBuffer,
            uint32_t destMessagesBufferMaxSize, uint32_t* outActualMessageCount,
            ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_readLatestAvailableMessages(
            ASDVGateway_Client* client, int32_t srcPublicationId, uint8_t* destMessagesBuffer,
            uint32_t destMessagesBufferMaxSize, uint32_t* outActualMessageCount,
            ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_publishMessages(
            ASDVGateway_Client* client, const uint8_t* srcMessagesBuffer,
            uint32_t srcMessagesBufferSize, int32_t destPublicationId,
            ASDVGateway_Status_t* outStatus) = 0;
    virtual bool ASDVGateway_Client_isProcessBoundToSdvRpcNetworkInterface(
            const ASDVGateway_Client* client) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_unbindProcessFromSdvRpcNetworkInterface(
            const ASDVGateway_Client* client, ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_bindProcessToSdvRpcNetworkInterface(
            const ASDVGateway_Client* client, ASDVGateway_Status_t* outStatus) = 0;
    virtual ASDVGateway_StatusCode_t ASDVGateway_Client_unregisterRpcServer(
            const ASDVGateway_Client* client, const ASDVGateway_UnregisterRpcServerParams_t* params,
            ASDVGateway_Status_t* outStatus) = 0;
};

class MockLibSdvgatewayClient : public MockableLibSdvgatewayClient {
public:
    static void reset();

    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_new,
                (ASDVGateway_Client * *outClient, ASDVGateway_Status_t* outStatus), (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_delete,
                (ASDVGateway_Client * client, ASDVGateway_Status_t* outStatus), (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_setClientNotificationCallback,
                (const ASDVGateway_Client* client, ASDVGateway_ClientNotificationCallback callback,
                 void* userData, ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(void, ASDVGateway_Client_deleteRpcCredentials,
                (ASDVGateway_Client * client, ASDVGateway_RpcCredentials_t* rpcCredentials),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_initComms,
                (const ASDVGateway_Client* client,
                 const ASDVGateway_InitCommsParams_t* initCommsParams,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_getOwnServiceFqin,
                (const ASDVGateway_Client* client, ASDVGateway_ServiceFqin_t* outServiceFqin,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_getOwnServiceFqinAsString,
                (const ASDVGateway_Client* client, uint32_t maxFqinAsStringSizeBytes,
                 char* outFqinAsString, ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(bool, ASDVGateway_Client_isRpcAvailable, (const ASDVGateway_Client* client),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_verifyRpcClientAuthorization,
                (const ASDVGateway_Client* client, const char* clientSubjectAlternativeName,
                 uint32_t clientSubjectAlternativeNameSize, const char* clientFqinHeader,
                 uint32_t clientFqinHeaderSize, const char* serviceUnitName,
                 uint32_t serviceUnitNameSize, ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_createServiceFqin,
                (const ASDVGateway_Client* client, const char* serviceFqin,
                 uint32_t serviceFqinSize, ASDVGateway_ServiceFqin_t* outServiceFqin,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t,
                ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier,
                (const ASDVGateway_Client* client,
                 const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
                 ASDVGateway_ServiceUnitIdentifier_t* outServiceUnitIdentifier,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_ServiceUnitDefinition_getUnitType,
                (const ASDVGateway_Client* client,
                 const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
                 ASDVGateway_UnitType_t* outUnitType, ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(bool, ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata,
                (const ASDVGateway_Client* client,
                 const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition),
                (override));
    MOCK_METHOD(bool, ASDVGateway_ServiceUnitDefinition_hasPublisherUnitMetadata,
                (const ASDVGateway_Client* client,
                 const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_ServiceUnitDefinition_getValueHolderSizeBytes,
                (const ASDVGateway_Client* client,
                 const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
                 uint32_t* outValueHolderSize, ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_ServiceUnitDefinition_getValueHolderBuffer,
                (const ASDVGateway_Client* client,
                 const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
                 uint32_t maxValueHolderBufferSize, uint8_t* outValueHolder,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_ServiceUnitDefinition_getServerUnitMetadata,
                (const ASDVGateway_Client* client,
                 const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
                 ASDVGateway_ServerUnitMetadata_t* outServerUnitMetadata,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t,
                ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadata,
                (const ASDVGateway_Client* client,
                 const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
                 ASDVGateway_PublisherUnitMetadata_t* outPublisherUnitMetadata,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t,
                ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadataV2,
                (const ASDVGateway_Client* client,
                 const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
                 ASDVGateway_PublisherUnitMetadataV2_t* outPublisherUnitMetadata,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t,
                ASDVGateway_Client_registerListenerForServiceUnitChangeByType,
                (const ASDVGateway_Client* client, const ASDVGateway_UnitType_t* unitType,
                 ASDVGateway_ServiceUnitChangeListenerCallback listenerCallback, void* userData,
                 ASDVGateway_ServiceUnitChangeByTypeListenerHandle** outListenerHandle,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t,
                ASDVGateway_Client_unregisterListenerForServiceUnitChangeByType,
                (const ASDVGateway_Client* client,
                 ASDVGateway_ServiceUnitChangeByTypeListenerHandle* listenerHandle,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t,
                ASDVGateway_Client_registerListenerForServiceUnitChangeByName,
                (const ASDVGateway_Client* client,
                 const ASDVGateway_UnitNameDiscoveryArgs_t* unitName,
                 ASDVGateway_ServiceUnitChangeListenerCallback listenerCallback, void* userData,
                 ASDVGateway_ServiceUnitChangeByNameListenerHandle** outListenerHandle,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t,
                ASDVGateway_Client_unregisterListenerForServiceUnitChangeByName,
                (const ASDVGateway_Client* client,
                 ASDVGateway_ServiceUnitChangeByNameListenerHandle* listenerHandle,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_fetchServiceUnitsByType,
                (const ASDVGateway_Client* client, const ASDVGateway_UnitType_t* unitType,
                 ASDVGateway_FetchServiceUnitsCallback callback, void* userData,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_fetchServiceUnitsByName,
                (const ASDVGateway_Client* client,
                 const ASDVGateway_UnitNameDiscoveryArgs_t* unitName,
                 ASDVGateway_FetchServiceUnitsCallback callback, void* userData,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_rpcCredentials,
                (const ASDVGateway_Client* client, ASDVGateway_RpcCredentials_t** outRpcCredentials,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_registerRpcServer,
                (const ASDVGateway_Client* client,
                 const ASDVGateway_RegisterRpcServerParams_t* registerRpcServerParams,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_registerRpcServerWithFd,
                (const ASDVGateway_Client* client,
                 const ASDVGateway_RegisterRpcServerParams_t* registerRpcServerParams,
                 int32_t* outServerSocketFileDescriptor, ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_findRpcServerByName,
                (const ASDVGateway_Client* client,
                 const ASDVGateway_FindRpcServerByNameParams_t* findRpcServerByNameParams,
                 ASDVGateway_SocketAddress_t* outSocketAddress,
                 ASDVGateway_RpcCredentials_t** outRpcCredentials, ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_findRpcServerByNameWithFd,
                (const ASDVGateway_Client* client,
                 const ASDVGateway_FindRpcServerByNameParams_t* findRpcServerByNameParams,
                 int32_t* outClientSocketFileDescriptor,
                 ASDVGateway_RpcCredentials_t** outRpcCredentials, ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_createPublication,
                (const ASDVGateway_Client* client,
                 const ASDVGateway_CreatePublicationParams_t* createPublicationParams,
                 ASDVGateway_PublicationMetadata_t* outPublicationMetadata,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_createPublicationV2,
                (const ASDVGateway_Client* client,
                 const ASDVGateway_CreatePublicationParamsV2_t* createPublicationParams,
                 ASDVGateway_PublicationMetadata_t* outPublicationMetadata,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_destroyPublication,
                (ASDVGateway_Client * client, int32_t publicationId,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_subscribeToPublicationByName,
                (const ASDVGateway_Client* client,
                 const ASDVGateway_SubscribeToPublicationByNameParams_t*
                         subscribeToPublicationByNameParams,
                 const ASDVGateway_Subscriber_Options_t* options,
                 ASDVGateway_SubscriptionNotificationCallback notificationCallback,
                 void* notificationCallbackUserData,
                 ASDVGateway_PublicationMetadata_t* outPublicationMetadata,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t,
                ASDVGateway_Client_setNotificationCallbackForPublicationId,
                (const ASDVGateway_Client* client, const int32_t publicationId,
                 ASDVGateway_SubscriptionNotificationCallback notificationCallback,
                 void* notificationCallbackUserData, ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_unsubscribeFromPublication,
                (const ASDVGateway_Client* client, int32_t publicationId,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_availableToRead,
                (ASDVGateway_Client * client, int32_t srcPublicationId,
                 uint32_t* outAvailableToRead, ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_readAvailableMessages,
                (ASDVGateway_Client * client, int32_t srcPublicationId, uint8_t* destMessagesBuffer,
                 uint32_t destMessagesBufferMaxSize, uint32_t* outActualMessageCount,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_readLatestAvailableMessages,
                (ASDVGateway_Client * client, int32_t srcPublicationId, uint8_t* destMessagesBuffer,
                 uint32_t destMessagesBufferMaxSize, uint32_t* outActualMessageCount,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_publishMessages,
                (ASDVGateway_Client * client, const uint8_t* srcMessagesBuffer,
                 uint32_t srcMessagesBufferSize, int32_t destPublicationId,
                 ASDVGateway_Status_t* outStatus),
                (override));
    MOCK_METHOD(bool, ASDVGateway_Client_isProcessBoundToSdvRpcNetworkInterface,
                (const ASDVGateway_Client* client), (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t,
                ASDVGateway_Client_unbindProcessFromSdvRpcNetworkInterface,
                (const ASDVGateway_Client* client, ASDVGateway_Status_t* outStatus), (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_bindProcessToSdvRpcNetworkInterface,
                (const ASDVGateway_Client* client, ASDVGateway_Status_t* outStatus), (override));
    MOCK_METHOD(ASDVGateway_StatusCode_t, ASDVGateway_Client_unregisterRpcServer,
                (const ASDVGateway_Client* client,
                 const ASDVGateway_UnregisterRpcServerParams_t* params,
                 ASDVGateway_Status_t* outStatus),
                (override));

    static std::unique_ptr<MockLibSdvgatewayClient> instance;
};

}  // namespace test
}  // namespace android::sdv::gateway::client
