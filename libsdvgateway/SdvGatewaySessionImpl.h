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

#include "CommStackForGateway.h"
#include "DataTunnelSubscriptionImpl.h"
#include "IdentityVerifierImpl.h"
#include "SdvGatewayContextImpl.h"
#include "SdvGatewayResult.h"

#include <aidl/google/sdv/authz/IAuthzService.h>
#include <aidl/google/sdv/ca/IAuthoritiesListener.h>
#include <aidl/google/sdv/data_tunnel/IAgentService.h>
#include <aidl/google/sdv/gateway/FindRpcServerByNameParams.h>
#include <aidl/google/sdv/gateway/FindRpcServerResult.h>
#include <aidl/google/sdv/gateway/ISdvGatewaySessionListener.h>
#include <aidl/google/sdv/gateway/InitCommsParams.h>
#include <aidl/google/sdv/gateway/RegisterRpcServerParams.h>
#include <aidl/google/sdv/gateway/RequestCertificateChainParams.h>
#include <aidl/google/sdv/gateway/RequestCertificateChainResult.h>
#include <aidl/google/sdv/gateway/RpcCredentialsConfigResult.h>
#include <aidl/google/sdv/gateway/ca/IAuthoritiesListener.h>
#include <aidl/google/sdv/gateway/data_tunnel/ClientDescriptor.h>
#include <aidl/google/sdv/gateway/data_tunnel/PublicationDescriptor.h>
#include <aidl/google/sdv/gateway/service_discovery/PublisherUnitMetadata.h>
#include <aidl/google/sdv/gateway/service_discovery/UnitType.h>
#include <aidl/google/sdv/identity/ServiceIdentity.h>
#include <aidl/google/sdv/packagemanagerproxy/IPackageManagerProxy.h>
#include <aidl/google/sdv/service_discovery/discovery/BnServiceUnitFetchListener.h>
#include <aidl/google/sdv/service_discovery/discovery/IServiceDiscoveryAgent.h>
#include <aidl/google/sdv/service_discovery/discovery/IServiceRegistrationAgent.h>

#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace android::sdv::gateway {

// Aidl listener implementation for querying service units.
class ServiceUnitFetchListenerImpl :
      public aidl::google::sdv::service_discovery::discovery::BnServiceUnitFetchListener {
public:
    ServiceUnitFetchListenerImpl();

    ndk::ScopedAStatus onServiceUnitFound(
            const std::vector<
                    aidl::google::sdv::service_discovery::discovery::ServiceUnitDefinition>&
                    definitions) override;

    std::vector<aidl::google::sdv::service_discovery::discovery::ServiceUnitDefinition>&
    getServiceUnitDefinitions();

private:
    std::vector<aidl::google::sdv::service_discovery::discovery::ServiceUnitDefinition>
            mDefinitions;
    std::mutex mDefinitionsMutex;
};

// Class that implements the main business logic of the SDV Gateway on IVI.
// The SDV Gateway communicates with SDV Service Discovery (SDV-SD), SDV RPC
// and SDV Data Tunnel (SDV-DT) via AIDL and establishes the communication
// channels as requested by the calling application.
class SdvGatewaySessionImpl {
public:
    // Gets the version of SdvGateway.
    static std::string getVersion();

    SdvGatewaySessionImpl(std::shared_ptr<SdvGatewayContextImpl> gatewayContext = nullptr);
    ~SdvGatewaySessionImpl();

    SdvGatewayResult close();

    // Initializes SDV Communication for applications to do bi-directional comms with SDV services.
    // Creates a service identity for the application with the provided |initCommsParams| and
    // registers it with SDV-SD.
    SdvGatewayResult initComms(aidl::google::sdv::gateway::InitCommsParams initCommsParams);
    // Returns the identity registered for the application as part of |initComms|.
    SdvGatewayResult ownServiceIdentity(aidl::google::sdv::identity::ServiceIdentity* outResult);
    // Returns the IAuthzService to use client side for checking authorization status.
    SdvGatewayResult authzService(
            std::shared_ptr<aidl::google::sdv::authz::IAuthzService>* outResult);
    // Returns the IServiceDiscoveryAgent to use client side for service discovery functionality.
    SdvGatewayResult serviceDiscoveryAgent(
            std::shared_ptr<
                    aidl::google::sdv::service_discovery::discovery::IServiceDiscoveryAgent>*
                    outResult);
    SdvGatewayResult dataTunnelAgent(
            std::shared_ptr<aidl::google::sdv::data_tunnel::IAgentService>* outResult);
    SdvGatewayResult serviceRegistrationAgent(
            std::shared_ptr<
                    aidl::google::sdv::service_discovery::discovery::IServiceRegistrationAgent>*
                    outResult);

    SdvGatewayResult rpcCredentialsConfig(
            aidl::google::sdv::gateway::RpcCredentialsConfigResult* outResult);
    SdvGatewayResult setAuthoritiesListener(
            const std::shared_ptr<aidl::google::sdv::gateway::ca::IAuthoritiesListener>& listener);
    SdvGatewayResult requestCertificateChain(
            const aidl::google::sdv::gateway::RequestCertificateChainParams& params,
            aidl::google::sdv::gateway::RequestCertificateChainResult* outResult);

    // Creates an RPC server using SDV-SD and RpcAgent with the provided |registerRpcServerParams|
    // structure. Allows the application to pass a listening port where SDV-SD and RpcAgent should
    // listen for connections on. The |serviceUnitName| is the name of the whole registration for
    // the service unit, while |typeName| is the identifier for the unit type that this service unit
    // is said to implement. The Communications Stack supports having multiple service units
    // implementing the same unit type.
    // TODO: b/325981325 - Change to v1 API where SDV-SD and RpcAgent handles socket creation and
    // binding and passes up a listening socket fd to the application to create application layer
    // constructs from (eg: gRPC server in Java).
    SdvGatewayResult registerRpcServer(
            const aidl::google::sdv::gateway::RegisterRpcServerParams& registerRpcServerParams);
    // Unregisters an RPC server of the given service unit name from service discovery.
    SdvGatewayResult unregisterRpcServer(const std::string& serviceUnitName);

    // Connects to an RPC server using SDV-SD and RpcAgent with the provided
    // |findRpcServerByNameParams| structure. Returns a structure containing the address + port that
    // the client should connect its socket to to talk to the server and the SAN value contained in
    // the server's leaf certificate (can be ignored in insecure mode).
    // TODO: b/325975950 - Applications will not know the package name of the RPC/topic server.
    // v1 Service Discovery semantics should support discovering without package name.
    SdvGatewayResult findRpcServerByName(
            const aidl::google::sdv::gateway::FindRpcServerByNameParams& findRpcServerByNameParams,
            aidl::google::sdv::gateway::FindRpcServerResult* outResult);

    SdvGatewayResult subscribeToPublicationByName(
            const std::string& sdvVmName, const std::string& sdvPackageName,
            const std::string& serviceBundleName, const std::string& serviceUnitName,
            std::shared_ptr<DataTunnelSubscriptionImpl>* outPublication);

    SdvGatewayResult takeOwnershipOfClientDescriptor(
            aidl::google::sdv::gateway::data_tunnel::ClientDescriptor* out_client_desc);

    SdvGatewayResult getRpcNetworkHandle(int64_t* outValue);

    SdvGatewayResult setListener(
            const std::shared_ptr<aidl::google::sdv::gateway::ISdvGatewaySessionListener>&
                    listener);

private:
    std::weak_ptr<SdvGatewayContextImpl> mGatewayContext{};
    CommStackForGateway mCommStack;

    std::mutex mServiceIdentityMutex;
    std::optional<aidl::google::sdv::identity::ServiceIdentity> mServiceIdentity;

    std::atomic<bool> mUseInsecureRpc{false};
    std::mutex mAuthoritiesListenerMutex;
    std::shared_ptr<aidl::google::sdv::ca::IAuthoritiesListener> mAuthoritiesListener;

    std::atomic<bool> mIsRegistered;
    std::mutex mRegistrationMutex;
    aidl::google::sdv::data_tunnel::ClientDescriptor mDataTunnelClientDescriptor;

    std::mutex mPublicationsMutex;
    std::vector<std::weak_ptr<DataTunnelSubscriptionImpl>> mPublications;

    std::mutex mListenerMutex;
    std::shared_ptr<aidl::google::sdv::gateway::ISdvGatewaySessionListener> mListener;

    std::shared_ptr<IdentityVerifierImpl> mIdentityVerifier;

    SdvGatewayConfig mConfig;
};

}  // namespace android::sdv::gateway
