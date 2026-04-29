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

#include "AuthoritiesListenerImpl.h"
#include "libsdvgatewayclient.h"

#include <aidl/google/sdv/authz/IAuthzService.h>
#include <aidl/google/sdv/ca/ICertificateAuthority.h>
#include <aidl/google/sdv/data_tunnel/IAgentService.h>
#include <aidl/google/sdv/identity/IIdentityAgent.h>
#include <aidl/google/sdv/identity/ServiceFqin.h>
#include <aidl/google/sdv/rpc/IRpcAgent.h>
#include <aidl/google/sdv/service_discovery/discovery/IServiceDiscoveryAgent.h>
#include <aidl/google/sdv/service_discovery/discovery/IServiceRegistrationAgent.h>

#include <map>
#include <memory>
#include <mutex>
#include <string>

namespace android::sdv::gateway::client {

// Class that implements the main business logic of the SDV Gateway Client on IVI.
// The client:
// * communicates with SDV Service Discovery (SDV-SD), SDV RPC and SDV Data Tunnel (SDV-DT) through
// the SDV Gateway.
// * creates pipes and FMQ for bidirectional Data Tunnel communication from the local (client)
// process.
// * creates initialized gRPC channels for use in the local (client) process.
class SdvGatewayClientImpl {
public:
    SdvGatewayClientImpl();
    ~SdvGatewayClientImpl();

    void setClientNotificationCallback(ASDVGateway_ClientNotificationCallback clientCallback,
                                       void* userData);

    ASDVGateway_StatusCode_t initComms(const ASDVGateway_InitCommsParams_t* initCommsParams,
                                       ASDVGateway_Status_t* outStatus);
    ASDVGateway_StatusCode_t getOwnServiceFqin(ASDVGateway_ServiceFqin_t* outServiceFqin,
                                               ASDVGateway_Status_t* outStatus);
    ASDVGateway_StatusCode_t getOwnServiceFqinAsString(uint32_t maxFqinAsStringSizeBytes,
                                                       char* outFqinAsString,
                                                       ASDVGateway_Status_t* outStatus);
    ASDVGateway_StatusCode_t createServiceFqin(const char* serviceFqin, uint32_t serviceFqinSize,
                                               ASDVGateway_ServiceFqin_t* outServiceFqin,
                                               ASDVGateway_Status_t* outStatus);

    ASDVGateway_StatusCode_t findRpcServerByName(
            const ASDVGateway_FindRpcServerByNameParams_t* findRpcServerByNameParams,
            ASDVGateway_SocketAddress_t* outSocketAddress,
            ASDVGateway_RpcCredentials_t** outRpcCredentials, ASDVGateway_Status_t* outStatus);
    ASDVGateway_StatusCode_t findRpcServerByNameWithFd(
            const ASDVGateway_FindRpcServerByNameParams_t* findRpcServerByNameParams,
            int32_t* outSocketFileDescriptor, ASDVGateway_RpcCredentials_t** outRpcCredentials,
            ASDVGateway_Status_t* outStatus);
    ASDVGateway_StatusCode_t rpcCredentialsForRegisteringServer(
            ASDVGateway_RpcCredentials_t** outRpcCredentials, ASDVGateway_Status_t* outStatus);
    ASDVGateway_StatusCode_t registerRpcServer(
            const ASDVGateway_RegisterRpcServerParams_t* registerRpcServerParams,
            ASDVGateway_Status_t* outStatus);
    ASDVGateway_StatusCode_t registerRpcServerWithFd(
            const ASDVGateway_RegisterRpcServerParams_t* registerRpcServerParams,
            int32_t* outFileDescriptor, ASDVGateway_Status_t* outStatus);
    ASDVGateway_StatusCode_t unregisterRpcServer(
            const ASDVGateway_UnregisterRpcServerParams* params, ASDVGateway_Status_t* outStatus);
    ASDVGateway_StatusCode_t verifyRpcClientAuthorization(const char* clientSubjectAlternativeName,
                                                          uint32_t clientSubjectAlternativeNameSize,
                                                          const char* clientFqinHeader,
                                                          uint32_t clientFqinHeaderSize,
                                                          const char* serviceUnitName,
                                                          uint32_t serviceUnitNameSize,
                                                          ASDVGateway_Status_t* outStatus);

    ASDVGateway_StatusCode_t subscribeToPublicationByName(
            const ASDVGateway_SubscribeToPublicationByNameParams_t*
                    subscribeToPublicationByNameParams,
            const ASDVGateway_Subscriber_Options_t* options,
            ASDVGateway_SubscriptionNotificationCallback notificationCallback,
            void* notificationCallbackUserData,
            ASDVGateway_PublicationMetadata_t* outPublicationMetadata,
            ASDVGateway_Status_t* outStatus);
    ASDVGateway_StatusCode_t setNotificationCallbackForPublicationId(
            const int32_t publicationId,
            ASDVGateway_SubscriptionNotificationCallback notificationCallback,
            void* notificationCallbackUserData, ASDVGateway_Status_t* outStatus);
    ASDVGateway_StatusCode_t unsubscribeFromPublication(int32_t publicationId,
                                                        ASDVGateway_Status_t* outStatus);
    ASDVGateway_StatusCode_t createPublicationV2(
            const ASDVGateway_CreatePublicationParamsV2_t* createPublicationParams,
            ASDVGateway_PublicationMetadata_t* outPublicationMetadata,
            ASDVGateway_Status_t* outStatus);
    ASDVGateway_StatusCode_t destroyPublication(int32_t publicationId,
                                                ASDVGateway_Status_t* outStatus);
    ASDVGateway_StatusCode_t availableToRead(int32_t srcPublicationId, uint32_t* outAvailableToRead,
                                             ASDVGateway_Status_t* outStatus);
    ASDVGateway_StatusCode_t readAvailableMessages(int32_t srcPublicationId,
                                                   uint8_t* destMessagesBuffer,
                                                   uint32_t destMessagesBufferMaxSize,
                                                   uint32_t* outActualMessageCount,
                                                   ASDVGateway_Status_t* outStatus);
    ASDVGateway_StatusCode_t readLatestAvailableMessages(int32_t srcPublicationId,
                                                         uint8_t* destMessagesBuffer,
                                                         uint32_t destMessagesBufferMaxSize,
                                                         uint32_t* outActualMessageCount,
                                                         ASDVGateway_Status_t* outStatus);
    ASDVGateway_StatusCode_t publishMessages(const uint8_t* srcMessagesBuffer,
                                             uint32_t srcMessagesBufferSize,
                                             int32_t destPublicationId,
                                             ASDVGateway_Status_t* outStatus);

    void deleteRpcCredentialsConfig(ASDVGateway_RpcCredentials_t* rpcCredentials);

    std::shared_ptr<aidl::google::sdv::service_discovery::discovery::IServiceDiscoveryAgent>
    getServiceDiscoveryAgent();

    std::shared_ptr<aidl::google::sdv::data_tunnel::IAgentService> getDataTunnelAgent();

    bool isRpcNetworkHandleSetToProc();
    bool isProcessBoundToSdvRpcNetworkInterface();
    ASDVGateway_StatusCode_t bindProcessToSdvRpcNetworkInterface(ASDVGateway_Status_t* outStatus);
    ASDVGateway_StatusCode_t unbindProcessFromSdvRpcNetworkInterface(
            ASDVGateway_Status_t* outStatus);

private:
    class PubSubManager;
    class NotificationClient;

    struct NativeGatewayConn {
        std::unique_ptr<android::sdv::gateway::client::SdvGatewayClientImpl::PubSubManager>
                pubSubManager;
        std::unique_ptr<android::sdv::gateway::client::SdvGatewayClientImpl::NotificationClient>
                notificationClient;

        void close();
    };

    struct RpcCredentialsConfig {
        bool useInsecureRpc;
        std::string subjectAlternativeName;
        std::string vmName;
        std::string rootCertsPem;
        std::string certChainPem;
        std::string privateKeyPem;
    };

    struct RpcCredentialsWrapper {
        ASDVGateway_RpcCredentials_t pointers;
        RpcCredentialsConfig clientConfig;
    };

    ASDVGateway_StatusCode_t createPubSubManagerAndNotificationClient(
            const aidl::google::sdv::identity::ServiceIdentity& ownServiceIdentity,
            std::shared_ptr<aidl::google::sdv::data_tunnel::IAgentService> dataTunnelAgent,
            android::sdv::gateway::client::SdvGatewayClientImpl::NativeGatewayConn*
                    outNativeGatewayConn,
            ASDVGateway_Status_t* outStatus);
    ASDVGateway_StatusCode_t readAvailableMessagesInternal(bool onlyLatest,
                                                           int32_t srcPublicationId,
                                                           uint8_t* destMessagesBuffer,
                                                           uint32_t destMessagesBufferMaxSize,
                                                           uint32_t* outActualMessageCount,
                                                           ASDVGateway_Status_t* outStatus);

    ASDVGateway_StatusCode_t hasRpcCredentialsAvailable(ASDVGateway_Status_t* outStatus);

    void onAuthoritiesChanged(const std::string& authoritiesListPem);

    ASDVGateway_StatusCode_t createIdentity(const aidl::google::sdv::identity::ServiceFqin& fqin,
                                            ASDVGateway_Status_t* outStatus);

    ASDVGateway_StatusCode_t buildRpcCredentialsConfig(bool isCaEnabled,
                                                       ASDVGateway_Status_t* outStatus);

    ASDVGateway_StatusCode_t createRpcCredentials(
            std::optional<std::string> subjectAlternativeName, std::optional<std::string> vmName,
            ASDVGateway_RpcCredentials_t** outRpcCredentialsConfig,
            ASDVGateway_Status_t* outStatus);

    android::sdv::gateway::client::SdvGatewayClientImpl::PubSubManager* getPubSubManager();
    android::sdv::gateway::client::SdvGatewayClientImpl::NotificationClient*
    getNotificationClient();

    std::shared_ptr<aidl::google::sdv::authz::IAuthzService> getAuthzService();

    ndk::SpAIBinder mLinkToDeathToken;
    std::shared_ptr<AuthoritiesListenerImpl> mAuthoritiesListener;

    std::shared_ptr<aidl::google::sdv::identity::IIdentityAgent> mIdentityAgent;
    std::shared_ptr<aidl::google::sdv::service_discovery::discovery::IServiceDiscoveryAgent>
            mServiceDiscoveryAgent;
    std::mutex mServiceDiscoveryAgentMutex;
    std::shared_ptr<aidl::google::sdv::authz::IAuthzService> mAuthzService;
    std::mutex mAuthzServiceMutex;
    std::shared_ptr<aidl::google::sdv::ca::ICertificateAuthority> mCertificateAuthority;
    std::mutex mCertificateAuthorityMutex;
    std::shared_ptr<aidl::google::sdv::rpc::IRpcAgent> mRpcAgent;
    std::mutex mRpcAgentMutex;

    std::optional<aidl::google::sdv::identity::ServiceIdentity> mOwnServiceIdentity;
    std::mutex mOwnServiceIdentityMutex;

    NativeGatewayConn mNativeGatewayConn;
    std::mutex mNativeGatewayConnMutex;

    std::optional<RpcCredentialsConfig> mRpcCredentialsConfig;
    std::mutex mRpcCredentialsConfigMutex;
    std::map<ASDVGateway_RpcCredentials_t*, std::unique_ptr<RpcCredentialsWrapper>> mRpcCredentials;
    std::mutex mRpcCredentialsMutex;

    ASDVGateway_ClientNotificationCallback mClientCallback = nullptr;
    void* mClientCallbackUserData = nullptr;
    std::mutex mClientCallbackMutex;

    std::shared_ptr<aidl::google::sdv::data_tunnel::IAgentService> mDataTunnelAgent;
    std::mutex mDataTunnelAgentMutex;
    std::shared_ptr<aidl::google::sdv::service_discovery::discovery::IServiceRegistrationAgent>
            mServiceRegistrationAgent;
    std::mutex mServiceRegistrationAgentMutex;
};

}  // namespace android::sdv::gateway::client
