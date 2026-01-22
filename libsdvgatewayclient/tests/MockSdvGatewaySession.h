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

#include <aidl/google/sdv/gateway/CreatePublicationParams.h>
#include <aidl/google/sdv/gateway/FindRpcServerByNameParams.h>
#include <aidl/google/sdv/gateway/ISdvGatewaySession.h>
#include <aidl/google/sdv/gateway/InitCommsParams.h>
#include <aidl/google/sdv/gateway/RegisterRpcServerParams.h>
#include <aidl/google/sdv/gateway/SubscribeToPublicationByNameParams.h>
#include <aidl/google/sdv/gateway/data_tunnel/ClientDescriptor.h>
#include <gmock/gmock.h>

namespace android::sdv::gateway::client {
namespace test {

class MockSdvGatewaySession : public aidl::google::sdv::gateway::ISdvGatewaySession {
public:
    MockSdvGatewaySession() = default;
    virtual ~MockSdvGatewaySession() = default;

    MOCK_METHOD(ndk::ScopedAStatus, initComms,
                (const aidl::google::sdv::gateway::InitCommsParams& params), (override));
    MOCK_METHOD(ndk::ScopedAStatus, close, (), (override));

    MOCK_METHOD(ndk::ScopedAStatus, rpcCredentialsConfig,
                (aidl::google::sdv::gateway::RpcCredentialsConfigResult * outResult), (override));
    MOCK_METHOD(ndk::ScopedAStatus, setAuthoritiesListener,
                (const std::shared_ptr<::aidl::google::sdv::gateway::ca::IAuthoritiesListener>&
                         listener),
                (override));
    MOCK_METHOD(ndk::ScopedAStatus, requestCertificateChain,
                (const ::aidl::google::sdv::gateway::RequestCertificateChainParams& params,
                 ::aidl::google::sdv::gateway::RequestCertificateChainResult* outResult),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, registerRpcServer,
                (const aidl::google::sdv::gateway::RegisterRpcServerParams& params), (override));
    MOCK_METHOD(ndk::ScopedAStatus, unregisterRpcServer, (const std::string& serviceUnitName),
                (override));
    MOCK_METHOD(ndk::ScopedAStatus, findRpcServerByName,
                (const aidl::google::sdv::gateway::FindRpcServerByNameParams& params,
                 aidl::google::sdv::gateway::FindRpcServerResult* outResult),
                (override));
    MOCK_METHOD(
            ndk::ScopedAStatus, createPublication,
            (const aidl::google::sdv::gateway::CreatePublicationParams& params,
             std::shared_ptr<aidl::google::sdv::gateway::IDataTunnelPublication>* outPublication),
            (override));
    MOCK_METHOD(
            ndk::ScopedAStatus, subscribeToPublicationByName,
            (const aidl::google::sdv::gateway::SubscribeToPublicationByNameParams& params,
             std::shared_ptr<aidl::google::sdv::gateway::IDataTunnelPublication>* outPublication),
            (override));
    MOCK_METHOD(ndk::ScopedAStatus, takeOwnershipOfClientDescriptor,
                (aidl::google::sdv::gateway::data_tunnel::ClientDescriptor * outClientDescriptor),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, ownServiceIdentity,
                (aidl::google::sdv::identity::ServiceIdentity * outResult), (override));
    MOCK_METHOD(ndk::ScopedAStatus, authzService,
                (std::shared_ptr<::aidl::google::sdv::authz::IAuthzService> * outResult),
                (override));
    MOCK_METHOD(ndk::ScopedAStatus, serviceDiscoveryAgent,
                (std::shared_ptr<
                         aidl::google::sdv::service_discovery::discovery::IServiceDiscoveryAgent> *
                 outResult),
                (override));
    MOCK_METHOD(ndk::ScopedAStatus, dataTunnelAgent,
                (std::shared_ptr<aidl::google::sdv::data_tunnel::IAgentService> * outResult),
                (override));
    MOCK_METHOD(
            ndk::ScopedAStatus, serviceRegistrationAgent,
            (std::shared_ptr<
                     aidl::google::sdv::service_discovery::discovery::IServiceRegistrationAgent> *
             outResult),
            (override));
    MOCK_METHOD(ndk::ScopedAStatus, getRpcNetworkHandle, (int64_t*), (override));
    MOCK_METHOD(ndk::ScopedAStatus, setListener,
                (const std::shared_ptr<::aidl::google::sdv::gateway::ISdvGatewaySessionListener>&),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, getInterfaceVersion, (int32_t* _aidl_return), (override));
    MOCK_METHOD(ndk::ScopedAStatus, getInterfaceHash, (std::string * _aidl_return), (override));

protected:
    MOCK_METHOD(ndk::SpAIBinder, asBinder, (), (override));
    MOCK_METHOD(bool, isRemote, (), (override));
};

}  // namespace test
}  // namespace android::sdv::gateway::client
