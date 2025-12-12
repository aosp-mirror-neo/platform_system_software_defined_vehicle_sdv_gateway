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

#include "SdvGatewaySessionImpl.h"

#include <aidl/google/sdv/data_tunnel/IAgentService.h>
#include <aidl/google/sdv/gateway/BnSdvGatewaySession.h>
#include <aidl/google/sdv/gateway/CreatePublicationParams.h>
#include <aidl/google/sdv/gateway/FindRpcServerByNameParams.h>
#include <aidl/google/sdv/gateway/FindRpcServerResult.h>
#include <aidl/google/sdv/gateway/InitCommsParams.h>
#include <aidl/google/sdv/gateway/RegisterRpcServerParams.h>
#include <aidl/google/sdv/gateway/RequestCertificateChainParams.h>
#include <aidl/google/sdv/gateway/RequestCertificateChainResult.h>
#include <aidl/google/sdv/gateway/RpcCredentialsConfigResult.h>
#include <aidl/google/sdv/gateway/SocketAddress.h>
#include <aidl/google/sdv/gateway/SubscribeToPublicationByNameParams.h>
#include <aidl/google/sdv/gateway/data_tunnel/ClientDescriptor.h>
#include <aidl/google/sdv/gateway/data_tunnel/PublicationDescriptor.h>
#include <aidl/google/sdv/gateway/service_discovery/PublisherUnitMetadata.h>
#include <aidl/google/sdv/gateway/service_discovery/UnitType.h>
#include <aidl/google/sdv/service_discovery/discovery/IServiceRegistrationAgent.h>

#include <memory>
#include <string>
#include <tuple>
#include <vector>

namespace google::sdv::gateway {

// SdvGatewaySession is a class that represents a single session used by the client to interact with
// the SDV Gateway.
//
// This class overrides the ISdvGatewaySession.aidl specific methods.
class SdvGatewaySession : public aidl::google::sdv::gateway::BnSdvGatewaySession {
public:
    // Creates a new SdvGateway session.
    SdvGatewaySession(std::unique_ptr<android::sdv::gateway::SdvGatewaySessionImpl> impl);
    ~SdvGatewaySession();
    ndk::ScopedAStatus initComms(
            const aidl::google::sdv::gateway::InitCommsParams& params) override;
    ndk::ScopedAStatus rpcCredentialsConfig(
            aidl::google::sdv::gateway::RpcCredentialsConfigResult* outResult) override;
    ndk::ScopedAStatus setAuthoritiesListener(
            const std::shared_ptr<aidl::google::sdv::gateway::ca::IAuthoritiesListener>& listener)
            override;
    ndk::ScopedAStatus requestCertificateChain(
            const aidl::google::sdv::gateway::RequestCertificateChainParams& params,
            aidl::google::sdv::gateway::RequestCertificateChainResult* outResult) override;
    ndk::ScopedAStatus registerRpcServer(
            const aidl::google::sdv::gateway::RegisterRpcServerParams& params) override;
    ndk::ScopedAStatus unregisterRpcServer(const std::string& serviceUnitName) override;
    ndk::ScopedAStatus findRpcServerByName(
            const aidl::google::sdv::gateway::FindRpcServerByNameParams& params,
            aidl::google::sdv::gateway::FindRpcServerResult* outResult) override;
    ndk::ScopedAStatus createPublication(
            const aidl::google::sdv::gateway::CreatePublicationParams& params,
            std::shared_ptr<aidl::google::sdv::gateway::IDataTunnelPublication>* outPublication)
            override;
    ndk::ScopedAStatus subscribeToPublicationByName(
            const aidl::google::sdv::gateway::SubscribeToPublicationByNameParams& params,
            std::shared_ptr<aidl::google::sdv::gateway::IDataTunnelPublication>* outPublication)
            override;
    ndk::ScopedAStatus takeOwnershipOfClientDescriptor(
            aidl::google::sdv::gateway::data_tunnel::ClientDescriptor* outClientDescriptor)
            override;

    ndk::ScopedAStatus ownServiceIdentity(
            aidl::google::sdv::identity::ServiceIdentity* outResult) override;
    ndk::ScopedAStatus authzService(
            std::shared_ptr<::aidl::google::sdv::authz::IAuthzService>* outResult) override;
    ndk::ScopedAStatus serviceDiscoveryAgent(
            std::shared_ptr<
                    aidl::google::sdv::service_discovery::discovery::IServiceDiscoveryAgent>*
                    outResult) override;
    ndk::ScopedAStatus dataTunnelAgent(
            std::shared_ptr<aidl::google::sdv::data_tunnel::IAgentService>* outResult) override;
    ndk::ScopedAStatus serviceRegistrationAgent(
            std::shared_ptr<
                    aidl::google::sdv::service_discovery::discovery::IServiceRegistrationAgent>*
                    outResult) override;

    ndk::ScopedAStatus getRpcNetworkHandle(int64_t* outValue) override;
    ndk::ScopedAStatus setListener(
            const std::shared_ptr<aidl::google::sdv::gateway::ISdvGatewaySessionListener>& listener)
            override;

    ndk::ScopedAStatus close() override;

private:
    std::unique_ptr<android::sdv::gateway::SdvGatewaySessionImpl> mSessionImpl;
};

}  // namespace google::sdv::gateway
