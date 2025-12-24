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

#define LOG_TAG "SdvGatewaySession"

#include "SdvGatewaySession.h"

#include "DataTunnelPublication.h"
#include "PrivilegedGatewayNetworking.h"
#include "SdvGatewayResult.h"

#include <aidl/google/sdv/gateway/SocketAddress.h>
#include <aidl/google/sdv/identity/IIdentityAgent.h>
#include <aidl/google/sdv/identity/ProcessIdentifier.h>
#include <aidl/google/sdv/identity/UnitIdentifier.h>
#include <aidl/google/sdv/privileged/identity/IPrivilegedIdentityAgent.h>
#include <aidl/google/sdv/privileged/service_discovery/IPrivilegedServiceRegistrationAgent.h>
#include <aidl/google/sdv/service_discovery/common/UnitType.h>
#include <aidl/google/sdv/service_discovery/discovery/IServiceDiscoveryAgent.h>
#include <aidl/google/sdv/service_discovery/discovery/IServiceRegistrationAgent.h>
#include <android-base/logging.h>
#include <android/binder_manager.h>
#include <log/log.h>

#include <charconv>

namespace google::sdv::gateway {

namespace {

using aidl::google::sdv::authz::IAuthzService;
using IDataTunnelAgent = aidl::google::sdv::data_tunnel::IAgentService;
using aidl::google::sdv::gateway::CreatePublicationParams;
using aidl::google::sdv::gateway::FindRpcServerByNameParams;
using aidl::google::sdv::gateway::FindRpcServerResult;
using aidl::google::sdv::gateway::IDataTunnelPublication;
using aidl::google::sdv::gateway::InitCommsParams;
using aidl::google::sdv::gateway::PublicKey;
using aidl::google::sdv::gateway::RegisterRpcServerParams;
using aidl::google::sdv::gateway::RequestCertificateChainParams;
using aidl::google::sdv::gateway::RequestCertificateChainResult;
using aidl::google::sdv::gateway::RpcCredentialsConfigResult;
using aidl::google::sdv::gateway::SdvGatewayStatusCode;
using aidl::google::sdv::gateway::SocketAddress;
using aidl::google::sdv::gateway::SubscribeToPublicationByNameParams;
using aidl::google::sdv::gateway::ca::IAuthoritiesListener;
using aidl::google::sdv::gateway::data_tunnel::ClientDescriptor;
using aidl::google::sdv::gateway::data_tunnel::PublicationDescriptor;
using aidl::google::sdv::gateway::service_discovery::PublisherUnitMetadata;
using aidl::google::sdv::gateway::service_discovery::UnitType;
using aidl::google::sdv::identity::ServiceIdentity;
using aidl::google::sdv::privileged::identity::IPrivilegedIdentityAgent;
using aidl::google::sdv::privileged::service_discovery::IPrivilegedServiceRegistrationAgent;
using aidl::google::sdv::service_discovery::common::RegistrationToken;
using aidl::google::sdv::service_discovery::discovery::IServiceDiscoveryAgent;
using aidl::google::sdv::service_discovery::discovery::IServiceRegistrationAgent;
using aidl::google::sdv::service_discovery::discovery::ServiceUnitDefinition;
using aidl::google::sdv::service_discovery::discovery::UnitNameParameters;
using ::android::sdv::gateway::CommStackForGateway;
using ::android::sdv::gateway::DataTunnelSubscriptionImpl;
using ::android::sdv::gateway::SdvGatewayResult;
using ::android::sdv::gateway::SdvGatewaySessionImpl;
using ndk::ScopedAStatus;

}  // namespace

SdvGatewaySession::SdvGatewaySession(std::unique_ptr<SdvGatewaySessionImpl> impl) :
      mSessionImpl(std::move(impl)) {}

SdvGatewaySession::~SdvGatewaySession() {
    mSessionImpl->close();
}

ScopedAStatus SdvGatewaySession::initComms(const InitCommsParams& initCommsParams) {
    return mSessionImpl->initComms(initCommsParams).toScopedAStatus();
}

ScopedAStatus SdvGatewaySession::rpcCredentialsConfig(
        RpcCredentialsConfigResult* outRpcCredentialsConfigResult) {
    return mSessionImpl->rpcCredentialsConfig(outRpcCredentialsConfigResult).toScopedAStatus();
}

ndk::ScopedAStatus SdvGatewaySession::setAuthoritiesListener(
        const std::shared_ptr<IAuthoritiesListener>& listener) {
    return mSessionImpl->setAuthoritiesListener(listener).toScopedAStatus();
}

ndk::ScopedAStatus SdvGatewaySession::requestCertificateChain(
        const RequestCertificateChainParams& params, RequestCertificateChainResult* outResult) {
    return mSessionImpl->requestCertificateChain(params, outResult).toScopedAStatus();
}

ScopedAStatus SdvGatewaySession::registerRpcServer(
        const RegisterRpcServerParams& registerRpcServerParams) {
    return mSessionImpl->registerRpcServer(registerRpcServerParams).toScopedAStatus();
}

ScopedAStatus SdvGatewaySession::unregisterRpcServer(const std::string& serviceUnitName) {
    return mSessionImpl->unregisterRpcServer(serviceUnitName).toScopedAStatus();
}

ScopedAStatus SdvGatewaySession::findRpcServerByName(
        const FindRpcServerByNameParams& findRpcServerByNameParams,
        FindRpcServerResult* outFindRpcServerResult) {
    return mSessionImpl->findRpcServerByName(findRpcServerByNameParams, outFindRpcServerResult)
            .toScopedAStatus();
}

ScopedAStatus SdvGatewaySession::createPublication(const CreatePublicationParams&,
                                                   std::shared_ptr<IDataTunnelPublication>*) {
    return SdvGatewayResult::
            failure(SdvGatewayStatusCode::UNIMPLEMENTED,
                    "Use dataTunnelAgent and call dataTunnelAgent API directly for publication")
                    .toScopedAStatus();
}

ScopedAStatus SdvGatewaySession::subscribeToPublicationByName(
        const SubscribeToPublicationByNameParams& params,
        std::shared_ptr<IDataTunnelPublication>* outPublication) {
    std::shared_ptr<DataTunnelSubscriptionImpl> publicationImpl;
    auto result =
            mSessionImpl->subscribeToPublicationByName(params.sdvVmName, params.sdvPackageName,
                                                       params.serviceBundleName,
                                                       params.serviceUnitName, &publicationImpl);
    if (result.isOk()) {
        *outPublication = SharedRefBase::make<DataTunnelPublication>(publicationImpl);
    }
    return result.toScopedAStatus();
}

ScopedAStatus SdvGatewaySession::takeOwnershipOfClientDescriptor(
        ClientDescriptor* outClientDescriptor) {
    return mSessionImpl->takeOwnershipOfClientDescriptor(outClientDescriptor).toScopedAStatus();
}

ScopedAStatus SdvGatewaySession::ownServiceIdentity(ServiceIdentity* outResult) {
    auto result = mSessionImpl->ownServiceIdentity(outResult);
    return result.toScopedAStatus();
}

ScopedAStatus SdvGatewaySession::authzService(std::shared_ptr<IAuthzService>* outResult) {
    auto result = mSessionImpl->authzService(outResult);
    return result.toScopedAStatus();
}

ndk::ScopedAStatus SdvGatewaySession::serviceDiscoveryAgent(
        std::shared_ptr<IServiceDiscoveryAgent>* outResult) {
    auto result = mSessionImpl->serviceDiscoveryAgent(outResult);
    return result.toScopedAStatus();
}

ScopedAStatus SdvGatewaySession::dataTunnelAgent(std::shared_ptr<IDataTunnelAgent>* outResult) {
    return mSessionImpl->dataTunnelAgent(outResult).toScopedAStatus();
}

ScopedAStatus SdvGatewaySession::serviceRegistrationAgent(
        std::shared_ptr<IServiceRegistrationAgent>* outResult) {
    return mSessionImpl->serviceRegistrationAgent(outResult).toScopedAStatus();
}

ScopedAStatus SdvGatewaySession::getRpcNetworkHandle(int64_t* outValue) {
    return mSessionImpl->getRpcNetworkHandle(outValue).toScopedAStatus();
}

ScopedAStatus SdvGatewaySession::setListener(
        const std::shared_ptr<aidl::google::sdv::gateway::ISdvGatewaySessionListener>& listener) {
    return mSessionImpl->setListener(listener).toScopedAStatus();
}

ScopedAStatus SdvGatewaySession::close() {
    return mSessionImpl->close().toScopedAStatus();
}

}  // namespace google::sdv::gateway
