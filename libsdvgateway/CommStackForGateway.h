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

#include <aidl/google/sdv/authz/IAuthzService.h>
#include <aidl/google/sdv/ca/ICertificateAuthority.h>
#include <aidl/google/sdv/data_tunnel/IAgentService.h>
#include <aidl/google/sdv/identity/IIdentityAgent.h>
#include <aidl/google/sdv/privileged/identity/IPrivilegedIdentityAgent.h>
#include <aidl/google/sdv/privileged/service_discovery/IPrivilegedServiceDiscoveryAgent.h>
#include <aidl/google/sdv/privileged/service_discovery/IPrivilegedServiceRegistrationAgent.h>
#include <aidl/google/sdv/rpc/IRpcAgent.h>
#include <aidl/google/sdv/service_discovery/common/UnitType.h>
#include <aidl/google/sdv/service_discovery/discovery/IServiceDiscoveryAgent.h>
#include <aidl/google/sdv/service_discovery/discovery/IServiceRegistrationAgent.h>

namespace android::sdv::gateway {

struct CommStackForGateway {
    std::shared_ptr<aidl::google::sdv::service_discovery::discovery::IServiceRegistrationAgent>
            serviceRegistrationAgent;
    std::shared_ptr<aidl::google::sdv::service_discovery::discovery::IServiceDiscoveryAgent>
            serviceDiscoveryAgent;
    std::shared_ptr<
            aidl::google::sdv::privileged::service_discovery::IPrivilegedServiceDiscoveryAgent>
            privilegedServiceDiscoveryAgent;
    std::shared_ptr<aidl::google::sdv::identity::IIdentityAgent> identityAgent;
    std::shared_ptr<aidl::google::sdv::rpc::IRpcAgent> rpcAgent;
    std::shared_ptr<aidl::google::sdv::privileged::identity::IPrivilegedIdentityAgent>
            privilegedIdentityAgent;
    std::shared_ptr<
            aidl::google::sdv::privileged::service_discovery::IPrivilegedServiceRegistrationAgent>
            privilegedServiceRegistrationAgent;
    std::shared_ptr<aidl::google::sdv::data_tunnel::IAgentService> dataTunnelAgent;
    std::shared_ptr<aidl::google::sdv::ca::ICertificateAuthority> certificateAuthority;
    std::shared_ptr<aidl::google::sdv::authz::IAuthzService> authzService;

    void waitForServices();
};

}  // namespace android::sdv::gateway
