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

#include "MockAuthoritiesListener.h"
#include "MockAuthzService.h"
#include "MockCertificateAuthority.h"
#include "MockDataTunnelAgentService.h"
#include "MockIdentityAgent.h"
#include "MockPackageManagerProxy.h"
#include "MockPrivilegedIdentityAgent.h"
#include "MockPrivilegedServiceDiscoveryAgent.h"
#include "MockPrivilegedServiceRegistrationAgent.h"
#include "MockRpcAgent.h"
#include "MockServiceDiscoveryAgent.h"
#include "MockServiceRegistrationAgent.h"

#include <aidl/google/sdv/gateway/ISdvGateway.h>
#include <aidl/google/sdv/privileged/gatewaynetworking/IPrivilegedGatewayNetworking.h>

#include <memory>

namespace android::sdv::gateway {
namespace test {

class SdvGatewayServiceTestBase : public virtual ::testing::Test {
protected:
    void SetUp() override;
    void TearDown() override;

    std::shared_ptr<MockPrivilegedIdentityAgent> mPrivilegedIdentityAgent;
    std::shared_ptr<MockPrivilegedServiceDiscoveryAgent> mPrivilegedServiceDiscoveryAgent;
    std::shared_ptr<MockPrivilegedServiceRegistrationAgent> mPrivilegedServiceRegistrationAgent;
    std::shared_ptr<MockIdentityAgent> mIdentityAgent;
    std::shared_ptr<MockServiceRegistrationAgent> mServiceRegistrationAgent;
    std::shared_ptr<MockServiceDiscoveryAgent> mServiceDiscoveryAgent;
    std::shared_ptr<MockRpcAgent> mRpcAgent;
    std::shared_ptr<MockDataTunnelAgentService> mDataTunnelAgent;
    std::shared_ptr<MockPackageManagerProxy> mPackageManagerProxy;
    std::shared_ptr<MockCertificateAuthority> mCertificateAuthority;
    std::shared_ptr<MockAuthzService> mAuthzService;

    std::string createValidJsonConfigurationString();
    void startAgentsExceptDt();
    void dtAgentStartFunc();
    void startAgentsAndGateway();
    std::shared_ptr<aidl::google::sdv::gateway::ISdvGateway> waitForSdvGateway();
    std::shared_ptr<aidl::google::sdv::privileged::gatewaynetworking::IPrivilegedGatewayNetworking>
    waitForPrivilegedGatewayNetworking();

    static constexpr char NETWORK_READY_PROP_TEST_NAME[] = "ro.sdv.ethernet.ready";
};

}  // namespace test
}  // namespace android::sdv::gateway
