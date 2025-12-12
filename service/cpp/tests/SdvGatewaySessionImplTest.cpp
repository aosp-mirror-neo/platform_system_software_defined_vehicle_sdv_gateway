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

#include "MockSdvGatewaySessionListener.h"
#include "SdvGateway.h"
#include "SdvGatewayConfig.h"
#include "SdvGatewayResult.h"
#include "SdvGatewayServiceTestBaseAgentsStarted.h"
#include "SdvGatewaySessionImpl.h"
#include "mock_data.pb.h"

#include <aidl/google/sdv/gateway/PublicKey.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <log/log.h>

#include <optional>
#include <string>

namespace android::sdv::gateway {
namespace test {

namespace {

// Constant used for creating FQIN instances. In runtime, Service Identity would replace the empty
// string for the correct name for the VM. We use an empty string here as well to follow the same
// convention.
static const std::string kSdvVmName = "";
static const std::string kInstanceName = "default";
static const std::string kServiceBundleName = "SdvGatewaySessionImplTest";
static const std::string kServiceUnitName = "TestServiceUnitName";
static const std::string kSdvPackageName = "com.android.sdv.remote.server";
static const std::string kDefaultTypeName = "defaultUnitTypeName";
static const std::string kTestValueHolderString = "Test-Value-Holder-0123456789-01";
static const int kListeningPort = 50505;

using ::aidl::google::sdv::authz::IAuthzService;
using ::aidl::google::sdv::gateway::FindRpcServerByNameParams;
using ::aidl::google::sdv::gateway::FindRpcServerResult;
using ::aidl::google::sdv::gateway::IDataTunnelPublication;
using ::aidl::google::sdv::gateway::InitCommsParams;
using ::aidl::google::sdv::gateway::PublicKey;
using ::aidl::google::sdv::gateway::RegisterRpcServerParams;
using ::aidl::google::sdv::gateway::RequestCertificateChainParams;
using ::aidl::google::sdv::gateway::RequestCertificateChainResult;
using ::aidl::google::sdv::gateway::RpcCredentialsConfigResult;
using ::aidl::google::sdv::gateway::SdvGatewayStatusCode;
using ::aidl::google::sdv::gateway::SubscribeToPublicationByNameParams;
using ::aidl::google::sdv::gateway::service_discovery::ServerUnitMetadata;
using ::aidl::google::sdv::identity::ProcessIdentifier;
using ::aidl::google::sdv::identity::ServiceFqin;
using ::aidl::google::sdv::identity::ServiceIdentity;
using ::aidl::google::sdv::service_discovery::common::RegistrationToken;
using ::aidl::google::sdv::service_discovery::common::metadata::ApplicationMetadata;
using ::aidl::google::sdv::service_discovery::common::metadata::PublisherUnitMetadata;
using ::aidl::google::sdv::service_discovery::discovery::IServiceDiscoveryAgent;
using ::aidl::google::sdv::service_discovery::discovery::IServiceRegistrationAgent;
using ::aidl::google::sdv::service_discovery::discovery::ServiceUnitDefinition;
using ::aidl::google::sdv::service_discovery::discovery::UnitNameParameters;
using ::android::sdv::gateway::SdvGatewayConfig;
using ::testing::_;
using ::testing::ByMove;
using ::testing::DoAll;
using ::testing::ElementsAre;
using ::testing::Eq;
using ::testing::HasSubstr;
using ::testing::Invoke;
using ::testing::IsEmpty;
using ::testing::MockFunction;
using ::testing::NotNull;
using ::testing::Optional;
using ::testing::Return;
using ::testing::SaveArg;
using ::testing::SetArgPointee;
using ::testing::TestWithParam;

using IDataTunnelAgent = ::aidl::google::sdv::data_tunnel::IAgentService;

}  // namespace

class SdvGatewaySessionImplAgentsStartedBase :
      public virtual SdvGatewayServiceTestBaseAgentsStarted {
protected:
    void SetUp() {
        SdvGatewayServiceTestBaseAgentsStarted::SetUp();
        mKey = PublicKey{"my-service-public-key"};
        mFqin = ServiceFqin{
                .sdvVmName = kSdvVmName,
                .sdvPackageName = "com.android.sdv.gateway.test",
                .serviceBundleName = kServiceBundleName,
                .serviceInstanceName = kInstanceName,
        };
        mServiceIdentity = ServiceIdentity{
                .sid = 12345,
                .name = mFqin,
        };

        std::vector<uint8_t> valueHolder(kTestValueHolderString.begin(),
                                         kTestValueHolderString.end());

        mRegisterRpcServerParams = {
                kServiceUnitName,  // serviceUnitName
                // unitType
                {
                        kSdvPackageName,     // packageName
                        kServiceBundleName,  // serviceBundleName
                        kDefaultTypeName,    // typeName
                },
                kListeningPort,                     // listeningPort
                ServerUnitMetadata{valueHolder, 1}  // serverUnitMetadata
        };

        mQueryParameters = {
                std::nullopt,        // sdvVmName
                kSdvPackageName,     // sdvPackageName
                kServiceBundleName,  // serviceBundleName
                kServiceUnitName,    // unitName
        };

        mFindRpcServerByNameParams = {
                kSdvVmName,          // sdvVmName
                kSdvPackageName,     // packageName
                kServiceBundleName,  // serviceBundleName
                kServiceUnitName     // serviceUnitName
        };

        ON_CALL(*mIdentityAgent, findIdentityByProcess(_, _))
                .WillByDefault([](const ProcessIdentifier& /* caller process id */,
                                  std::optional<ServiceIdentity>* serviceIdentity) {
                    *serviceIdentity = std::nullopt;
                    return ndk::ScopedAStatus::ok();
                });

        auto binderStatus = mSdvGateway->createSession(&mGatewaySession);
    }

    PublicKey mKey;
    ServiceFqin mFqin;
    ServiceIdentity mServiceIdentity;
    UnitNameParameters mQueryParameters;
    RegisterRpcServerParams mRegisterRpcServerParams;
    FindRpcServerByNameParams mFindRpcServerByNameParams;
    std::shared_ptr<::aidl::google::sdv::gateway::ISdvGatewaySession> mGatewaySession;
};

class SdvGatewaySessionCreated : public SdvGatewaySessionImplAgentsStartedBase {
protected:
    void SetUp() override { SdvGatewaySessionImplAgentsStartedBase::SetUp(); }
};

TEST_F(SdvGatewaySessionCreated, SdvGatewaySessionImpl1ArgConstructorSucceeds) {
    auto configText = createValidJsonConfigurationString();
    SdvGatewayResult result;
    std::optional<SdvGatewayConfig> gatewayConfig =
            SdvGatewayConfig::createFromJson(configText, &result);
    std::shared_ptr<android::sdv::gateway::SdvGatewayContextImpl> gatewayContext =
            std::make_shared<android::sdv::gateway::SdvGatewayContextImpl>(*gatewayConfig);

    auto sessionImpl = SdvGatewaySessionImpl(gatewayContext);
}

TEST_F(SdvGatewaySessionCreated, AuthzServiceReturnsErrorBeforeInitComms) {
    std::shared_ptr<IAuthzService> authzService;
    const auto status = mGatewaySession->authzService(&authzService);

    EXPECT_FALSE(status.isOk());
    EXPECT_EQ(std::string(status.getMessage()), "not allowed before init comms");
}

TEST_F(SdvGatewaySessionCreated, ServiceDiscoveryAgentReturnsErrorBeforeInitComms) {
    std::shared_ptr<IServiceDiscoveryAgent> serviceDiscoveryAgent;
    const auto status = mGatewaySession->serviceDiscoveryAgent(&serviceDiscoveryAgent);

    EXPECT_FALSE(status.isOk());
    EXPECT_EQ(std::string(status.getMessage()), "not allowed before init comms");
}

TEST_F(SdvGatewaySessionCreated, DataTunnelAgentReturnsErrorBeforeInitComms) {
    std::shared_ptr<IDataTunnelAgent> dataTunnelAgent;
    const auto status = mGatewaySession->dataTunnelAgent(&dataTunnelAgent);

    EXPECT_FALSE(status.isOk());
    EXPECT_EQ(std::string(status.getMessage()), "not allowed before init comms");
}

TEST_F(SdvGatewaySessionCreated, ServiceRegistrationAgentReturnsErrorBeforeInitComms) {
    std::shared_ptr<IServiceRegistrationAgent> serviceRegistrationAgent;
    const auto status = mGatewaySession->serviceRegistrationAgent(&serviceRegistrationAgent);

    EXPECT_FALSE(status.isOk());
    EXPECT_EQ(std::string(status.getMessage()), "not allowed before init comms");
}

TEST_F(SdvGatewaySessionCreated, OwnServiceIdentityReturnsErrorBeforeInitComms) {
    ServiceIdentity serviceIdentity;
    const auto status = mGatewaySession->ownServiceIdentity(&serviceIdentity);

    EXPECT_FALSE(status.isOk());
    EXPECT_EQ(std::string(status.getMessage()), "not allowed before init comms");
}

TEST_F(SdvGatewaySessionCreated, RpcCredentialsConfigReturnsErrorBeforeInitComms) {
    RpcCredentialsConfigResult outRpcCredentialsConfigResult;
    const auto status = mGatewaySession->rpcCredentialsConfig(&outRpcCredentialsConfigResult);

    EXPECT_FALSE(status.isOk());
    EXPECT_EQ(std::string(status.getMessage()), "not allowed before init comms");
}

TEST_F(SdvGatewaySessionCreated, SetAuthoritiesListenerReturnsErrorBeforeInitComms) {
    auto authoritiesListener = ndk::SharedRefBase::make<MockAuthoritiesListener>();
    const auto status = mGatewaySession->setAuthoritiesListener(authoritiesListener);

    EXPECT_FALSE(status.isOk());
    EXPECT_EQ(std::string(status.getMessage()), "not allowed before init comms");
}

TEST_F(SdvGatewaySessionCreated, RequestCertificateChainReturnsErrorBeforeInitComms) {
    const RequestCertificateChainParams params;
    RequestCertificateChainResult outResult;
    const auto status = mGatewaySession->requestCertificateChain(params, &outResult);

    EXPECT_FALSE(status.isOk());
    EXPECT_EQ(std::string(status.getMessage()), "not allowed before init comms");
}

TEST_F(SdvGatewaySessionCreated, CreatePublicationReturnsErrorBecauseTheApiIsNotSupportedAnymore) {
    const auto status = mGatewaySession->createPublication(/* CreatePublicationParams */ {},
                                                           /* publication */ {});

    EXPECT_FALSE(status.isOk());
    EXPECT_EQ(std::string(status.getMessage()),
              "Use dataTunnelAgent and call dataTunnelAgent API directly for publication");
}

TEST_F(SdvGatewaySessionCreated,
       InitCommsSucceedsWhenCreateIdentitySucceedsAndPackageManagerReturnsUid) {
    ndk::SpAIBinder linkToDeath;
    std::vector<std::string> stringPackageName{mFqin.sdvPackageName};
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(stringPackageName),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mPrivilegedIdentityAgent,
                createIdentityForProcess(Eq(ServiceIdentity::EcPublicKey{mKey.keyValue}),
                                         Eq(std::ref(mFqin)), _, _, _))
            .WillOnce(DoAll(SetArgPointee<4>(mServiceIdentity),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mDataTunnelAgent, Connect(_, _))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));
    EXPECT_CALL(*mCertificateAuthority, isEnabled(_))
            .WillOnce(DoAll(SetArgPointee<0>(false), Return(ByMove(ndk::ScopedAStatus::ok()))));
    InitCommsParams initCommsParams;
    initCommsParams.linkToDeath = linkToDeath;
    initCommsParams.identityKey = mKey;
    initCommsParams.sdvPackageName = mFqin.sdvPackageName;
    initCommsParams.serviceBundleName = mFqin.serviceBundleName;
    auto status = mGatewaySession->initComms(initCommsParams);
    EXPECT_TRUE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), IsEmpty());
    ServiceIdentity serviceIdentity;
    status = mGatewaySession->ownServiceIdentity(&serviceIdentity);
    EXPECT_EQ(serviceIdentity, mServiceIdentity);
}

TEST_F(SdvGatewaySessionCreated,
       InitCommsSucceedsWhenCreateIdentitySucceedsAndPackageManagerReturnsSharedUid) {
    ndk::SpAIBinder linkToDeath;
    std::vector<std::string> stringPackageName{"shared:" + mFqin.sdvPackageName};
    int32_t callerUid = AIBinder_getCallingUid();
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(stringPackageName),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mPackageManagerProxy, getPackageUid(_, _, _, _))
            .WillOnce(DoAll(SetArgPointee<3>(callerUid), Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mPrivilegedIdentityAgent,
                createIdentityForProcess(Eq(ServiceIdentity::EcPublicKey{mKey.keyValue}),
                                         Eq(std::ref(mFqin)), _, _, _))
            .WillOnce(DoAll(SetArgPointee<4>(mServiceIdentity),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mDataTunnelAgent, Connect(_, _))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));
    EXPECT_CALL(*mCertificateAuthority, isEnabled(_))
            .WillOnce(DoAll(SetArgPointee<0>(false), Return(ByMove(ndk::ScopedAStatus::ok()))));

    InitCommsParams initCommsParams;
    initCommsParams.linkToDeath = linkToDeath;
    initCommsParams.identityKey = mKey;
    initCommsParams.sdvPackageName = mFqin.sdvPackageName;
    initCommsParams.serviceBundleName = mFqin.serviceBundleName;
    auto status = mGatewaySession->initComms(initCommsParams);

    EXPECT_TRUE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), IsEmpty());

    ServiceIdentity serviceIdentity;
    status = mGatewaySession->ownServiceIdentity(&serviceIdentity);
    EXPECT_EQ(serviceIdentity, mServiceIdentity);
}

TEST_F(SdvGatewaySessionCreated, RequestCertificateChainFailsAfterInitCommsInInsecureMode) {
    ndk::SpAIBinder linkToDeath;
    std::vector<std::string> stringPackageName{"shared:" + mFqin.sdvPackageName};
    int32_t callerUid = AIBinder_getCallingUid();
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(stringPackageName),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mPackageManagerProxy, getPackageUid(_, _, _, _))
            .WillOnce(DoAll(SetArgPointee<3>(callerUid), Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mPrivilegedIdentityAgent,
                createIdentityForProcess(Eq(ServiceIdentity::EcPublicKey{mKey.keyValue}),
                                         Eq(std::ref(mFqin)), _, _, _))
            .WillOnce(DoAll(SetArgPointee<4>(mServiceIdentity),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mDataTunnelAgent, Connect(_, _))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));
    EXPECT_CALL(*mCertificateAuthority, isEnabled(_))
            .WillOnce(DoAll(SetArgPointee<0>(false), Return(ByMove(ndk::ScopedAStatus::ok()))));

    InitCommsParams initCommsParams;
    initCommsParams.linkToDeath = linkToDeath;
    initCommsParams.identityKey = mKey;
    initCommsParams.sdvPackageName = mFqin.sdvPackageName;
    initCommsParams.serviceBundleName = mFqin.serviceBundleName;
    auto status = mGatewaySession->initComms(initCommsParams);

    EXPECT_TRUE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), IsEmpty());

    ServiceIdentity serviceIdentity;
    mGatewaySession->ownServiceIdentity(&serviceIdentity);
    EXPECT_EQ(serviceIdentity, mServiceIdentity);

    const RequestCertificateChainParams params;
    RequestCertificateChainResult outResult;
    status = mGatewaySession->requestCertificateChain(params, &outResult);

    EXPECT_FALSE(status.isOk());
    EXPECT_EQ(std::string(status.getMessage()), "not allowed in insecure mode");
}

TEST_F(SdvGatewaySessionCreated, SetAuthoritiesListenerFailsAfterInitCommsInInsecureMode) {
    ndk::SpAIBinder linkToDeath;
    std::vector<std::string> stringPackageName{"shared:" + mFqin.sdvPackageName};
    int32_t callerUid = AIBinder_getCallingUid();
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(stringPackageName),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mPackageManagerProxy, getPackageUid(_, _, _, _))
            .WillOnce(DoAll(SetArgPointee<3>(callerUid), Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mPrivilegedIdentityAgent,
                createIdentityForProcess(Eq(ServiceIdentity::EcPublicKey{mKey.keyValue}),
                                         Eq(std::ref(mFqin)), _, _, _))
            .WillOnce(DoAll(SetArgPointee<4>(mServiceIdentity),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mDataTunnelAgent, Connect(_, _))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));
    EXPECT_CALL(*mCertificateAuthority, isEnabled(_))
            .WillOnce(DoAll(SetArgPointee<0>(false), Return(ByMove(ndk::ScopedAStatus::ok()))));

    InitCommsParams initCommsParams;
    initCommsParams.linkToDeath = linkToDeath;
    initCommsParams.identityKey = mKey;
    initCommsParams.sdvPackageName = mFqin.sdvPackageName;
    initCommsParams.serviceBundleName = mFqin.serviceBundleName;
    auto status = mGatewaySession->initComms(initCommsParams);

    EXPECT_TRUE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), IsEmpty());

    ServiceIdentity serviceIdentity;
    mGatewaySession->ownServiceIdentity(&serviceIdentity);
    EXPECT_EQ(serviceIdentity, mServiceIdentity);

    auto authoritiesListener = ndk::SharedRefBase::make<MockAuthoritiesListener>();
    status = mGatewaySession->setAuthoritiesListener(authoritiesListener);

    EXPECT_FALSE(status.isOk());
    EXPECT_EQ(std::string(status.getMessage()), "not allowed in insecure mode");
}

TEST_F(SdvGatewaySessionCreated, RequestCertificateChainSucceedsAfterInitComms) {
    ndk::SpAIBinder linkToDeath;
    std::vector<std::string> emptyStringPackageName{""};
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(emptyStringPackageName),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mDataTunnelAgent, Connect(_, _))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));
    EXPECT_CALL(*mCertificateAuthority, isEnabled(_))
            .WillOnce(DoAll(SetArgPointee<0>(true), Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mIdentityAgent, findIdentityByProcess(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(std::make_optional(mServiceIdentity)),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mPrivilegedIdentityAgent,
                createIdentityForProcess(Eq(ServiceIdentity::EcPublicKey{mKey.keyValue}),
                                         Eq(std::ref(mFqin)), _, _, _))
            .Times(0);

    std::string expectedCertChain = "---BEGIN CERTIFICATE---\n...\n---END CERTIFICATE---";
    EXPECT_CALL(*mCertificateAuthority, requestCertification(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(expectedCertChain),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));

    InitCommsParams initCommsParams;
    initCommsParams.linkToDeath = linkToDeath;
    initCommsParams.identityKey = mKey;
    initCommsParams.sdvPackageName = mFqin.sdvPackageName;
    initCommsParams.serviceBundleName = mFqin.serviceBundleName;
    auto status = mGatewaySession->initComms(initCommsParams);

    EXPECT_TRUE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), IsEmpty());

    const RequestCertificateChainParams params;
    RequestCertificateChainResult outResult;
    status = mGatewaySession->requestCertificateChain(params, &outResult);

    EXPECT_TRUE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), IsEmpty());
}

TEST_F(SdvGatewaySessionCreated, RpcCredentialsConfigSucceedsAfterInitComms) {
    ndk::SpAIBinder linkToDeath;
    std::vector<std::string> emptyStringPackageName{""};
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(emptyStringPackageName),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mDataTunnelAgent, Connect(_, _))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));
    EXPECT_CALL(*mCertificateAuthority, isEnabled(_))
            .WillOnce(DoAll(SetArgPointee<0>(true), Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mIdentityAgent, findIdentityByProcess(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(std::make_optional(mServiceIdentity)),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mPrivilegedIdentityAgent,
                createIdentityForProcess(Eq(ServiceIdentity::EcPublicKey{mKey.keyValue}),
                                         Eq(std::ref(mFqin)), _, _, _))
            .Times(0);

    InitCommsParams initCommsParams;
    initCommsParams.linkToDeath = linkToDeath;
    initCommsParams.identityKey = mKey;
    initCommsParams.sdvPackageName = mFqin.sdvPackageName;
    initCommsParams.serviceBundleName = mFqin.serviceBundleName;
    auto status = mGatewaySession->initComms(initCommsParams);

    EXPECT_TRUE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), IsEmpty());

    RpcCredentialsConfigResult resultObject;
    status = mGatewaySession->rpcCredentialsConfig(&resultObject);

    EXPECT_TRUE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), IsEmpty());
}

TEST_F(SdvGatewaySessionCreated,
       InitCommsFailsWhenClientAppUsingSharedUidsImpersonatePackageNames) {
    ndk::SpAIBinder linkToDeath;
    std::vector<std::string> stringPackageName{"shared:" + mFqin.sdvPackageName};
    int32_t callerUid = AIBinder_getCallingUid();
    int32_t packageUid = callerUid + 1;
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(stringPackageName),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mPackageManagerProxy, getPackageUid(_, _, _, _))
            .WillOnce(
                    DoAll(SetArgPointee<3>(packageUid), Return(ByMove(ndk::ScopedAStatus::ok()))));

    InitCommsParams initCommsParams;
    initCommsParams.linkToDeath = linkToDeath;
    initCommsParams.identityKey = mKey;
    initCommsParams.sdvPackageName = mFqin.sdvPackageName;
    initCommsParams.serviceBundleName = mFqin.serviceBundleName;
    auto status = mGatewaySession->initComms(initCommsParams);

    EXPECT_FALSE(status.isOk());
    EXPECT_EQ(std::string(status.getMessage()),
              "The calling process is not allowed to claim the provided identity.");
}

TEST_F(SdvGatewaySessionCreated, InitCommsFailsWhenClientAppUsingWrongPackageNames) {
    ndk::SpAIBinder linkToDeath;
    std::vector<std::string> stringPackageName{"some.other.package"};
    int32_t callerUid = AIBinder_getCallingUid();
    int32_t packageUid = callerUid;
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(stringPackageName),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));

    InitCommsParams initCommsParams;
    initCommsParams.linkToDeath = linkToDeath;
    initCommsParams.identityKey = mKey;
    initCommsParams.sdvPackageName = mFqin.sdvPackageName;
    initCommsParams.serviceBundleName = mFqin.serviceBundleName;
    auto status = mGatewaySession->initComms(initCommsParams);

    EXPECT_FALSE(status.isOk());
    EXPECT_EQ(std::string(status.getMessage()),
              "The calling process is not allowed to claim the provided identity.");
}

TEST_F(SdvGatewaySessionCreated, InitCommsSucceedsWhenReinitUsingSameServiceIdentity) {
    ndk::SpAIBinder linkToDeath;
    std::vector<std::string> emptyStringPackageName{""};
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(emptyStringPackageName),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mDataTunnelAgent, Connect(_, _))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));
    EXPECT_CALL(*mCertificateAuthority, isEnabled(_))
            .WillOnce(DoAll(SetArgPointee<0>(false), Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mIdentityAgent, findIdentityByProcess(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(std::make_optional(mServiceIdentity)),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mPrivilegedIdentityAgent,
                createIdentityForProcess(Eq(ServiceIdentity::EcPublicKey{mKey.keyValue}),
                                         Eq(std::ref(mFqin)), _, _, _))
            .Times(0);

    InitCommsParams initCommsParams;
    initCommsParams.linkToDeath = linkToDeath;
    initCommsParams.identityKey = mKey;
    initCommsParams.sdvPackageName = mFqin.sdvPackageName;
    initCommsParams.serviceBundleName = mFqin.serviceBundleName;
    const auto status = mGatewaySession->initComms(initCommsParams);

    EXPECT_TRUE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), IsEmpty());
}

TEST_F(SdvGatewaySessionCreated, InitCommsFailedWhenReinitUsingDifferentServiceIdentity) {
    ndk::SpAIBinder linkToDeath;
    std::vector<std::string> emptyStringPackageName{""};
    ServiceIdentity fakeOldServiceIdentity = ServiceIdentity{
            .sid = 12345,
            .name =
                    ServiceFqin{
                            .sdvVmName = kSdvVmName,
                            .sdvPackageName = "com.android.sdv.gateway.test",
                            .serviceBundleName = "some_different_service_bundle_name",
                            .serviceInstanceName = "some_different_instance_name",
                    },
    };
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(emptyStringPackageName),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mIdentityAgent, findIdentityByProcess(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(std::make_optional(fakeOldServiceIdentity)),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mPrivilegedIdentityAgent,
                createIdentityForProcess(Eq(ServiceIdentity::EcPublicKey{mKey.keyValue}),
                                         Eq(std::ref(mFqin)), _, _, _))
            .Times(0);
    EXPECT_CALL(*mDataTunnelAgent, Connect(_, _)).Times(0);
    EXPECT_CALL(*mCertificateAuthority, isEnabled(_)).Times(0);

    InitCommsParams initCommsParams;
    initCommsParams.linkToDeath = linkToDeath;
    initCommsParams.identityKey = mKey;
    initCommsParams.sdvPackageName = mFqin.sdvPackageName;
    initCommsParams.serviceBundleName = mFqin.serviceBundleName;
    const auto status = mGatewaySession->initComms(initCommsParams);

    EXPECT_FALSE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()),
                "Must use the same identity when recovering comm stack.");
}

TEST_F(SdvGatewaySessionCreated, GetVersionSucceeds) {
    std::string result;
    auto status = mSdvGateway->getVersion(&result);

    EXPECT_TRUE(status.isOk());
    EXPECT_THAT(result, "1_0");
}

TEST_F(SdvGatewaySessionCreated, InitCommsFailsWhenPackageManagerFetchesIncorrectNumberOfNames) {
    mFqin.sdvPackageName = kSdvPackageName;
    mServiceIdentity.name.sdvPackageName = kSdvPackageName;
    ndk::SpAIBinder linkToDeath;
    std::vector<std::string> listOfTwoNames{"package1", "package2"};
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(listOfTwoNames),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));

    InitCommsParams initCommsParams;
    initCommsParams.linkToDeath = linkToDeath;
    initCommsParams.identityKey = mKey;
    initCommsParams.serviceBundleName = mFqin.serviceBundleName;
    initCommsParams.sdvPackageName = kSdvPackageName;
    auto status = mGatewaySession->initComms(initCommsParams);

    EXPECT_FALSE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()),
                HasSubstr("Package manager fetched incorrect number of package names"));
}

TEST_F(SdvGatewaySessionCreated, InitCommsFailsWhenPackageManagerFailsToGetNames) {
    mFqin.sdvPackageName = kSdvPackageName;
    mServiceIdentity.name.sdvPackageName = kSdvPackageName;
    ndk::SpAIBinder linkToDeath;
    std::vector<std::string> emptyStringPackageName{""};
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(emptyStringPackageName),
                            Return(ByMove(ndk::ScopedAStatus::fromExceptionCode(-1)))));

    InitCommsParams initCommsParams;
    initCommsParams.linkToDeath = linkToDeath;
    initCommsParams.identityKey = mKey;
    initCommsParams.serviceBundleName = mFqin.serviceBundleName;
    initCommsParams.sdvPackageName = kSdvPackageName;
    auto status = mGatewaySession->initComms(initCommsParams);

    EXPECT_FALSE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), HasSubstr("Failed to get the package name"));
}

TEST_F(SdvGatewaySessionCreated, InitCommsFailsWhenPackageManagerFailsToGetPackageUid) {
    mFqin.sdvPackageName = kSdvPackageName;
    mServiceIdentity.name.sdvPackageName = kSdvPackageName;
    ndk::SpAIBinder linkToDeath;
    std::vector<std::string> sharedPackageName{"shared:com.google.sdv"};
    int32_t callerUid = AIBinder_getCallingUid();

    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(sharedPackageName),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mPackageManagerProxy, getPackageUid(_, _, _, _))
            .WillOnce(DoAll(SetArgPointee<3>(callerUid),
                            Return(ByMove(ndk::ScopedAStatus::fromExceptionCode(-1)))));

    InitCommsParams initCommsParams;
    initCommsParams.linkToDeath = linkToDeath;
    initCommsParams.identityKey = mKey;
    initCommsParams.serviceBundleName = mFqin.serviceBundleName;
    initCommsParams.sdvPackageName = kSdvPackageName;
    auto status = mGatewaySession->initComms(initCommsParams);

    EXPECT_FALSE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()),
                HasSubstr("Failed to get the package UID with exception"));
}

TEST_F(SdvGatewaySessionCreated, InitCommsFailsWhenIdentityAgentFailsToFindIdentityByProcess) {
    mFqin.sdvPackageName = kSdvPackageName;
    mServiceIdentity.name.sdvPackageName = kSdvPackageName;
    ndk::SpAIBinder linkToDeath;
    std::vector<std::string> sharedPackageName{"shared:com.google.sdv"};
    int32_t callerUid = AIBinder_getCallingUid();

    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(sharedPackageName),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mPackageManagerProxy, getPackageUid(_, _, _, _))
            .WillOnce(DoAll(SetArgPointee<3>(callerUid), Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mIdentityAgent, findIdentityByProcess(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(std::make_optional(mServiceIdentity)),
                            Return(ByMove(ndk::ScopedAStatus::fromExceptionCode(-1)))));

    InitCommsParams initCommsParams;
    initCommsParams.linkToDeath = linkToDeath;
    initCommsParams.identityKey = mKey;
    initCommsParams.serviceBundleName = mFqin.serviceBundleName;
    initCommsParams.sdvPackageName = kSdvPackageName;
    auto status = mGatewaySession->initComms(initCommsParams);

    EXPECT_FALSE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()),
                HasSubstr("Failed to check for existing identity"));
}

TEST_F(SdvGatewaySessionCreated,
       InitCommsFailsWhenPrivilegedIdentityAgentFailsToCreateIdentityForProcess) {
    mFqin.sdvPackageName = kSdvPackageName;
    mServiceIdentity.name.sdvPackageName = kSdvPackageName;
    ndk::SpAIBinder linkToDeath;
    std::vector<std::string> sharedPackageName{"shared:com.google.sdv"};
    int32_t callerUid = AIBinder_getCallingUid();

    std::optional<ServiceIdentity> existingServiceIdentity = std::nullopt;
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(sharedPackageName),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mPackageManagerProxy, getPackageUid(_, _, _, _))
            .WillOnce(DoAll(SetArgPointee<3>(callerUid), Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mIdentityAgent, findIdentityByProcess(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(existingServiceIdentity),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));

    EXPECT_CALL(*mPrivilegedIdentityAgent, createIdentityForProcess(_, _, _, _, _))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::fromExceptionCode(-1))));

    InitCommsParams initCommsParams;
    initCommsParams.linkToDeath = linkToDeath;
    initCommsParams.identityKey = mKey;
    initCommsParams.serviceBundleName = mFqin.serviceBundleName;
    initCommsParams.sdvPackageName = kSdvPackageName;
    auto status = mGatewaySession->initComms(initCommsParams);

    EXPECT_FALSE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), HasSubstr("Failed to create identity for"));
}

TEST_F(SdvGatewaySessionCreated, SdvGatewayFailsWhenStartedTwice) {
    // Arrange: Given that a correct JSON configuration is provided.
    auto configText = createValidJsonConfigurationString();

    // And SdvGateway::startService is called
    SdvGatewayResult result;
    std::optional<SdvGatewayConfig> gatewayConfig =
            SdvGatewayConfig::createFromJson(configText, &result);
    std::shared_ptr<android::sdv::gateway::SdvGatewayContextImpl> gatewayContext =
            std::make_shared<android::sdv::gateway::SdvGatewayContextImpl>(*gatewayConfig);
    auto startResult = google::sdv::gateway::SdvGateway::startService(gatewayContext);

    // Act: When we try to start the SdvGateway service again (ie call SdvGateway::startService)
    std::shared_ptr<android::sdv::gateway::SdvGatewayContextImpl> gatewayContext2 =
            std::make_shared<android::sdv::gateway::SdvGatewayContextImpl>(*gatewayConfig);
    startResult = google::sdv::gateway::SdvGateway::startService(gatewayContext2);

    // Assert: the call to startService should return an error
    ASSERT_FALSE(startResult.ok());
    EXPECT_THAT(std::string(startResult.error().message()),
                HasSubstr("Cannot start service more than once"));
}

TEST_F(SdvGatewaySessionCreated, InitCommsFailsWhenCertificateAuthorityFailsToGetEnabledStatus) {
    mFqin.sdvPackageName = kSdvPackageName;
    mServiceIdentity.name.sdvPackageName = kSdvPackageName;
    ndk::SpAIBinder linkToDeath;
    std::vector<std::string> sharedPackageName{"shared:com.google.sdv"};
    int32_t callerUid = AIBinder_getCallingUid();

    std::optional<ServiceIdentity> existingServiceIdentity = std::nullopt;
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(sharedPackageName),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mPackageManagerProxy, getPackageUid(_, _, _, _))
            .WillOnce(DoAll(SetArgPointee<3>(callerUid), Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mIdentityAgent, findIdentityByProcess(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(existingServiceIdentity),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mPrivilegedIdentityAgent, createIdentityForProcess(_, _, _, _, _))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));
    EXPECT_CALL(*mDataTunnelAgent, Connect(_, _))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));
    EXPECT_CALL(*mCertificateAuthority, isEnabled(_))
            .WillOnce(DoAll(Return(ByMove(ndk::ScopedAStatus::fromExceptionCode(-1)))));

    InitCommsParams initCommsParams;
    initCommsParams.linkToDeath = linkToDeath;
    initCommsParams.identityKey = mKey;
    initCommsParams.serviceBundleName = mFqin.serviceBundleName;
    initCommsParams.sdvPackageName = kSdvPackageName;
    auto status = mGatewaySession->initComms(initCommsParams);

    EXPECT_FALSE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), HasSubstr("Failed to get CA enabled status"));
}

// SdvGatewaySessionImplTest calls initComms successfully in setUp(). Used to avoid duplicating the
// expectations and asserts for initComms() for tests that require the bidirectional SDV-IVI
// communication to already be established.
class SdvGatewaySessionImplTest : public SdvGatewaySessionCreated {
protected:
    void SetUp() override {
        SdvGatewaySessionCreated::SetUp();

        ndk::SpAIBinder linkToDeath;
        std::vector<std::string> emptyStringPackageName{""};
        EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
                .WillOnce(DoAll(SetArgPointee<1>(emptyStringPackageName),
                                Return(ByMove(ndk::ScopedAStatus::ok()))));
        EXPECT_CALL(*mPrivilegedIdentityAgent,
                    createIdentityForProcess(Eq(ServiceIdentity::EcPublicKey{mKey.keyValue}),
                                             Eq(std::ref(mFqin)), _, _, _))
                .WillOnce(DoAll(SetArgPointee<4>(mServiceIdentity),
                                Return(ByMove(ndk::ScopedAStatus::ok()))));
        EXPECT_CALL(*mDataTunnelAgent, Connect(_, _))
                .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));
        EXPECT_CALL(*mCertificateAuthority, isEnabled(_))
                .WillOnce(DoAll(SetArgPointee<0>(false), Return(ByMove(ndk::ScopedAStatus::ok()))));

        InitCommsParams initCommsParams;
        initCommsParams.linkToDeath = linkToDeath;
        initCommsParams.identityKey = mKey;
        initCommsParams.sdvPackageName = mFqin.sdvPackageName;
        initCommsParams.serviceBundleName = mFqin.serviceBundleName;
        const auto status = mGatewaySession->initComms(initCommsParams);

        EXPECT_TRUE(status.isOk());
        EXPECT_THAT(std::string(status.getMessage()), IsEmpty());
    }
};

TEST_F(SdvGatewaySessionImplTest, AuthzServiceIsSuccessfulAfterInitComms) {
    std::shared_ptr<IAuthzService> authzService;
    const auto status = mGatewaySession->authzService(&authzService);

    EXPECT_TRUE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), IsEmpty());
    EXPECT_NE(authzService, nullptr);
}

TEST_F(SdvGatewaySessionImplTest, ServiceDiscoveryAgentIsSuccessfulAfterInitComms) {
    std::shared_ptr<IServiceDiscoveryAgent> serviceDiscoveryAgent;
    const auto status = mGatewaySession->serviceDiscoveryAgent(&serviceDiscoveryAgent);

    EXPECT_TRUE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), IsEmpty());
    EXPECT_NE(serviceDiscoveryAgent, nullptr);
}

TEST_F(SdvGatewaySessionImplTest, DataTunnelAgentIsSuccessfulAfterInitComms) {
    std::shared_ptr<IDataTunnelAgent> dataTunnelAgent;
    const auto status = mGatewaySession->dataTunnelAgent(&dataTunnelAgent);

    EXPECT_TRUE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), IsEmpty());
    EXPECT_NE(dataTunnelAgent, nullptr);
}

TEST_F(SdvGatewaySessionImplTest, ServiceRegistrationAgentIsSuccessfulAfterInitComms) {
    std::shared_ptr<IServiceRegistrationAgent> serviceRegistrationAgent;
    const auto status = mGatewaySession->serviceRegistrationAgent(&serviceRegistrationAgent);

    EXPECT_TRUE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), IsEmpty());
    EXPECT_NE(serviceRegistrationAgent, nullptr);
}

TEST_F(SdvGatewaySessionImplTest, OwnServiceIdentityIsSuccessfulAfterInitComms) {
    ServiceIdentity serviceIdentity;
    const auto status = mGatewaySession->ownServiceIdentity(&serviceIdentity);

    EXPECT_TRUE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), IsEmpty());
    EXPECT_EQ(serviceIdentity, mServiceIdentity);
}

TEST_F(SdvGatewaySessionImplTest, SetListenerForSessionIsSuccessfulAfterInitComms) {
    std::shared_ptr<MockSdvGatewaySessionListener> listener =
            ndk::SharedRefBase::make<MockSdvGatewaySessionListener>();
    auto status = mGatewaySession->setListener(listener);

    EXPECT_TRUE(status.isOk());
}

TEST_F(SdvGatewaySessionImplTest, SetListenerForSessionFailsIfCalledTwice) {
    std::shared_ptr<MockSdvGatewaySessionListener> listener =
            ndk::SharedRefBase::make<MockSdvGatewaySessionListener>();
    auto status = mGatewaySession->setListener(listener);
    status = mGatewaySession->setListener(listener);
    EXPECT_FALSE(status.isOk());
    ASSERT_THAT(status.getMessage(), HasSubstr("listener is already set"));
}

TEST_F(SdvGatewaySessionImplTest, SetListenerForSessionFailsIfArgumentIsNull) {
    auto status = mGatewaySession->setListener(nullptr);
    EXPECT_FALSE(status.isOk());
    ASSERT_THAT(status.getMessage(), HasSubstr("listener is null"));
}

TEST_F(SdvGatewaySessionImplTest, takeOwnershipOfClientDescriptorFailsWhenCalledASecondTime) {
    ::aidl::google::sdv::gateway::data_tunnel::ClientDescriptor clientDescriptor;
    auto status = mGatewaySession->takeOwnershipOfClientDescriptor(&clientDescriptor);

    EXPECT_FALSE(status.isOk());
    ASSERT_THAT(status.getMessage(),
                HasSubstr("Failed to return filled ClientDescriptor. Likely means it was already "
                          "returned"));
}

TEST_F(SdvGatewaySessionImplTest, GetRpcNetworkHandleFailsBeforeHandleIsSet) {
    // Arrange: Given a mock for getNamesForUids that should not be called.
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _)).Times(0);
    // Act: When the network handle is retrieved.
    int64_t networkHandle;
    auto status = mGatewaySession->getRpcNetworkHandle(&networkHandle);

    // Assert: The status of the response is error.
    EXPECT_FALSE(status.isOk());
    ASSERT_THAT(status.getMessage(), HasSubstr("RPC network handle not yet available"));
}

TEST_F(SdvGatewaySessionImplTest, GetRpcNetworkHandleSucceedsAfterHandleIsSet) {
    // Arrange: Given a mock for getNamesForUids.
    std::vector<std::string> stringPackageName{"com.google.sdv.gateway.networking"};
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(stringPackageName),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));

    // And that the handle is correctly set.
    auto setStatus = waitForPrivilegedGatewayNetworking()->setRpcNetworkHandle(0xdeadbeef);

    // Act: When the network handle is retrieved.
    int64_t networkHandle;
    auto status = mGatewaySession->getRpcNetworkHandle(&networkHandle);

    // Assert: The status of the response is correct and the obtained value matches the set value.
    EXPECT_TRUE(setStatus.isOk());
    EXPECT_TRUE(status.isOk());
    EXPECT_EQ(networkHandle, 0xdeadbeef);
}

TEST_F(SdvGatewaySessionImplTest, RegisterRpcServerSucceedsWhenRpcAgentRegisterPortSucceeds) {
    const int listeningPort = 50505;
    RegistrationToken expectedToken;
    EXPECT_CALL(*mPrivilegedServiceRegistrationAgent,
                registerServiceUnitForProcess(_, _, _, _, _, _))
            .WillOnce(DoAll(SetArgPointee<5>(expectedToken),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mRpcAgent,
                registerServerPort(Eq(expectedToken), mRegisterRpcServerParams.listeningPort))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));

    const auto status = mGatewaySession->registerRpcServer(mRegisterRpcServerParams);

    EXPECT_TRUE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), IsEmpty());
}

TEST_F(SdvGatewaySessionImplTest,
       RegisterRpcServerInternalFailureWhenRpcAgentRegisterServerPortFails) {
    const int listeningPort = 12345;
    RegistrationToken expectedToken;
    EXPECT_CALL(*mPrivilegedServiceRegistrationAgent,
                registerServiceUnitForProcess(_, _, _, _, _, _))
            .WillOnce(DoAll(SetArgPointee<5>(expectedToken),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mRpcAgent,
                registerServerPort(Eq(expectedToken), mRegisterRpcServerParams.listeningPort))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::fromExceptionCode(-1))));

    const auto status = mGatewaySession->registerRpcServer(mRegisterRpcServerParams);

    EXPECT_FALSE(status.isOk());
    const std::string expectedErrorString =
            "RPC Agent failed to register the service's listening port " +
            std::to_string(mRegisterRpcServerParams.listeningPort);
    EXPECT_THAT(std::string(status.getMessage()), expectedErrorString);
}

TEST_F(SdvGatewaySessionImplTest,
       RegisterRpcServiceInternalFailureWhenServiceRegistrationAgentRegisterServiceUnitFails) {
    EXPECT_CALL(*mPrivilegedServiceRegistrationAgent,
                registerServiceUnitForProcess(_, _, _, _, _, _))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::fromExceptionCode(-1))));

    const auto status = mGatewaySession->registerRpcServer(mRegisterRpcServerParams);

    EXPECT_FALSE(status.isOk());
    const std::string expectedErrorString =
            "Service Discovery Registration Agent failed to register service";
    EXPECT_THAT(std::string(status.getMessage()), expectedErrorString);
}

TEST_F(SdvGatewaySessionImplTest, UnregisterRpcServerSucceedsWhenServiceRegistrationAgentSucceeds) {
    const int listeningPort = 50505;
    RegistrationToken expectedToken;
    EXPECT_CALL(*mPrivilegedServiceRegistrationAgent, unregisterServiceUnitForProcess(_, _))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));

    const auto status = mGatewaySession->unregisterRpcServer("rpc-service-unit-name");

    EXPECT_TRUE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), IsEmpty());
}

TEST_F(SdvGatewaySessionImplTest, UnregisterRpcServerFailsWhenServiceRegistrationAgentFails) {
    const int listeningPort = 50505;
    RegistrationToken expectedToken;
    EXPECT_CALL(*mPrivilegedServiceRegistrationAgent, unregisterServiceUnitForProcess(_, _))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::fromExceptionCode(-1))));

    const auto status = mGatewaySession->unregisterRpcServer("rpc-service-unit-name");

    EXPECT_FALSE(status.isOk());
    const std::string expectedErrorString =
            "Service Discovery Registration Agent failed to unregister service";
    EXPECT_THAT(std::string(status.getMessage()), expectedErrorString);
}

TEST_F(SdvGatewaySessionImplTest,
       FindRpcServerFailsWhenNoServiceUnitsFoundByServiceDiscoveryAgent) {
    std::vector<ServiceUnitDefinition> emptyServices;

    EXPECT_CALL(*mPrivilegedServiceDiscoveryAgent,
                fetchServiceUnitsByNameForProcess(Eq(mQueryParameters), _, _))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));

    FindRpcServerResult findResult;
    const auto status =
            mGatewaySession->findRpcServerByName(mFindRpcServerByNameParams, &findResult);

    EXPECT_FALSE(status.isOk());
    const std::string expectedErrorString =
            "No services found for " + mQueryParameters.unitName.value();
    EXPECT_THAT(std::string(status.getMessage()), expectedErrorString);
}

TEST_F(SdvGatewaySessionImplTest,
       FindRpcServerByNameRpcAgentGetAddressConnectionCalledForFirstService) {
    ServiceFqin remoteServerFqin = ServiceFqin{
            .sdvVmName = kSdvVmName,
            .sdvPackageName = kSdvPackageName,
            .serviceBundleName = kServiceBundleName,
            .serviceInstanceName = kInstanceName,
    };

    ServiceIdentity serviceIdentity1;
    serviceIdentity1.sid = 12345;
    serviceIdentity1.name = remoteServerFqin;

    std::string serviceUnitName1 = kServiceUnitName;
    ServiceUnitDefinition serviceDefinition1;
    serviceDefinition1.identity = serviceIdentity1;
    serviceDefinition1.serviceUnitName = serviceUnitName1;

    ServiceIdentity serviceIdentity2;
    serviceIdentity2.sid = 98765;
    serviceIdentity2.name = remoteServerFqin;

    std::string serviceUnitName2 = "ServiceUnit2";
    ServiceUnitDefinition serviceDefinition2;
    serviceDefinition2.identity = serviceIdentity2;
    serviceDefinition2.serviceUnitName = serviceUnitName2;

    std::vector<ServiceUnitDefinition> services{serviceDefinition1, serviceDefinition2};

    std::shared_ptr<IServiceUnitFetchListener> capturedListener = nullptr;

    EXPECT_CALL(*mPrivilegedServiceDiscoveryAgent,
                fetchServiceUnitsByNameForProcess(Eq(mQueryParameters), _, _))
            .WillOnce(DoAll(SaveArg<1>(&capturedListener),  // Capture the listener
                            [&capturedListener, services](const auto&, const auto&, const auto&) {
                                capturedListener->onServiceUnitFound(services);
                                return ndk::ScopedAStatus::ok();
                            }));

    // RpcAgent::getAddressConnection is only called for first service's identity.
    EXPECT_CALL(*mRpcAgent,
                getAddressConnection(serviceIdentity1.sid, serviceDefinition1.serviceUnitName, _))
            .Times(1);
    EXPECT_CALL(*mRpcAgent,
                getAddressConnection(serviceIdentity2.sid, serviceDefinition2.serviceUnitName, _))
            .Times(0);

    FindRpcServerResult findResult;
    const auto status =
            mGatewaySession->findRpcServerByName(mFindRpcServerByNameParams, &findResult);
}

TEST_F(SdvGatewaySessionImplTest, ConnectToServerSucceedsWhenRpcAgentGetAddressConnectionSucceeds) {
    ServiceFqin remoteServerFqin = ServiceFqin{
            .sdvVmName = kSdvVmName,
            .sdvPackageName = kSdvPackageName,
            .serviceBundleName = kServiceBundleName,
            .serviceInstanceName = kInstanceName,
    };

    ServiceIdentity serviceIdentity1;
    serviceIdentity1.sid = 12345;
    serviceIdentity1.name = remoteServerFqin;

    std::string serviceUnitName1 = kServiceUnitName;
    ServiceUnitDefinition serviceDefinition1;
    serviceDefinition1.identity = serviceIdentity1;
    serviceDefinition1.serviceUnitName = serviceUnitName1;

    ServiceIdentity serviceIdentity2;
    serviceIdentity2.sid = 98765;
    serviceIdentity2.name = remoteServerFqin;

    std::string serviceUnitName2 = "ServiceUnit2";
    ServiceUnitDefinition serviceDefinition2;
    serviceDefinition2.identity = serviceIdentity2;
    serviceDefinition2.serviceUnitName = serviceUnitName2;

    std::vector<ServiceUnitDefinition> services{serviceDefinition1, serviceDefinition2};

    std::shared_ptr<IServiceUnitFetchListener> capturedListener = nullptr;

    EXPECT_CALL(*mPrivilegedServiceDiscoveryAgent,
                fetchServiceUnitsByNameForProcess(Eq(mQueryParameters), _, _))
            .WillOnce(DoAll(SaveArg<1>(&capturedListener),  // Capture the listener
                            [&capturedListener, services](const auto&, const auto&, const auto&) {
                                capturedListener->onServiceUnitFound(services);
                                return ndk::ScopedAStatus::ok();
                            }));

    const std::string expectedAddress = "host2:8080";

    EXPECT_CALL(*mRpcAgent,
                getAddressConnection(serviceIdentity1.sid, serviceDefinition1.serviceUnitName, _))
            .WillOnce(DoAll(SetArgPointee<2>(expectedAddress),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));

    FindRpcServerResult findResult;
    const auto status =
            mGatewaySession->findRpcServerByName(mFindRpcServerByNameParams, &findResult);

    EXPECT_TRUE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), IsEmpty());
    EXPECT_EQ(findResult.socketAddress.host, "host2");
    EXPECT_EQ(findResult.socketAddress.port, 8080);
    EXPECT_EQ(findResult.vmName, remoteServerFqin.sdvVmName);
}

TEST_F(SdvGatewaySessionImplTest, FindRpcServerByNameFailsWhenRpcAgentGetAddressConnectionFails) {
    ServiceFqin remoteServerFqin = ServiceFqin{
            .sdvVmName = kSdvVmName,
            .sdvPackageName = kSdvPackageName,
            .serviceBundleName = kServiceBundleName,
            .serviceInstanceName = kInstanceName,
    };

    ServiceIdentity serviceIdentity1;
    serviceIdentity1.sid = 12345;
    serviceIdentity1.name = remoteServerFqin;

    std::string serviceUnitName1 = kServiceUnitName;
    ServiceUnitDefinition serviceDefinition1;
    serviceDefinition1.identity = serviceIdentity1;
    serviceDefinition1.serviceUnitName = serviceUnitName1;

    ServiceIdentity serviceIdentity2;
    serviceIdentity2.sid = 98765;
    serviceIdentity2.name = remoteServerFqin;

    std::string serviceUnitName2 = "ServiceUnit2";
    ServiceUnitDefinition serviceDefinition2;
    serviceDefinition2.identity = serviceIdentity2;
    serviceDefinition2.serviceUnitName = serviceUnitName2;

    std::vector<ServiceUnitDefinition> services{serviceDefinition1, serviceDefinition2};

    std::shared_ptr<IServiceUnitFetchListener> capturedListener = nullptr;

    EXPECT_CALL(*mPrivilegedServiceDiscoveryAgent,
                fetchServiceUnitsByNameForProcess(Eq(mQueryParameters), _, _))
            .WillOnce(DoAll(SaveArg<1>(&capturedListener),  // Capture the listener
                            [&capturedListener, services](const auto&, const auto&, const auto&) {
                                capturedListener->onServiceUnitFound(services);
                                return ndk::ScopedAStatus::ok();
                            }));

    EXPECT_CALL(*mRpcAgent,
                getAddressConnection(serviceIdentity1.sid, serviceDefinition1.serviceUnitName, _))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::fromExceptionCode(-1))));

    FindRpcServerResult findResult;
    const auto status =
            mGatewaySession->findRpcServerByName(mFindRpcServerByNameParams, &findResult);

    EXPECT_FALSE(status.isOk());
    const std::string expectedErrorString =
            "RPC Agent failed to get the remote server's address for " +
            mQueryParameters.unitName.value();
    EXPECT_THAT(std::string(status.getMessage()), expectedErrorString);
}

TEST_F(SdvGatewaySessionImplTest, FindRpcServerByNameFailsWhenHostAndPortCannotBeParsed) {
    ServiceFqin remoteServerFqin = ServiceFqin{
            .sdvVmName = kSdvVmName,
            .sdvPackageName = kSdvPackageName,
            .serviceBundleName = kServiceBundleName,
            .serviceInstanceName = kInstanceName,
    };

    ServiceIdentity serviceIdentity1;
    serviceIdentity1.sid = 12345;
    serviceIdentity1.name = remoteServerFqin;

    std::string serviceUnitName1 = kServiceUnitName;
    ServiceUnitDefinition serviceDefinition1;
    serviceDefinition1.identity = serviceIdentity1;
    serviceDefinition1.serviceUnitName = serviceUnitName1;

    std::vector<ServiceUnitDefinition> services{serviceDefinition1};

    std::shared_ptr<IServiceUnitFetchListener> capturedListener = nullptr;

    EXPECT_CALL(*mPrivilegedServiceDiscoveryAgent,
                fetchServiceUnitsByNameForProcess(Eq(mQueryParameters), _, _))
            .WillOnce(DoAll(SaveArg<1>(&capturedListener),  // Capture the listener
                            [&capturedListener, services](const auto&, const auto&, const auto&) {
                                capturedListener->onServiceUnitFound(services);
                                return ndk::ScopedAStatus::ok();
                            }));

    std::string expectedHostAndPort = "192.168.0.1:80:";
    EXPECT_CALL(*mRpcAgent,
                getAddressConnection(serviceIdentity1.sid, serviceDefinition1.serviceUnitName, _))
            .WillOnce(
                    DoAll(SetArgPointee<2>(expectedHostAndPort), Return(ndk::ScopedAStatus::ok())));

    FindRpcServerResult findResult;
    const auto status =
            mGatewaySession->findRpcServerByName(mFindRpcServerByNameParams, &findResult);

    EXPECT_FALSE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), HasSubstr("Failed to parse host/port"));
}

TEST_F(SdvGatewaySessionImplTest, FindRpcServerByNameFailsWhenPortNumberCannotBeParsed) {
    ServiceFqin remoteServerFqin = ServiceFqin{
            .sdvVmName = kSdvVmName,
            .sdvPackageName = kSdvPackageName,
            .serviceBundleName = kServiceBundleName,
            .serviceInstanceName = kInstanceName,
    };

    ServiceIdentity serviceIdentity1;
    serviceIdentity1.sid = 12345;
    serviceIdentity1.name = remoteServerFqin;

    std::string serviceUnitName1 = kServiceUnitName;
    ServiceUnitDefinition serviceDefinition1;
    serviceDefinition1.identity = serviceIdentity1;
    serviceDefinition1.serviceUnitName = serviceUnitName1;

    std::vector<ServiceUnitDefinition> services{serviceDefinition1};

    std::shared_ptr<IServiceUnitFetchListener> capturedListener = nullptr;

    EXPECT_CALL(*mPrivilegedServiceDiscoveryAgent,
                fetchServiceUnitsByNameForProcess(Eq(mQueryParameters), _, _))
            .WillOnce(DoAll(SaveArg<1>(&capturedListener),  // Capture the listener
                            [&capturedListener, services](const auto&, const auto&, const auto&) {
                                capturedListener->onServiceUnitFound(services);
                                return ndk::ScopedAStatus::ok();
                            }));

    std::string addressWithWrongPort = "192.168.0.1:wrong_port";
    EXPECT_CALL(*mRpcAgent,
                getAddressConnection(serviceIdentity1.sid, serviceDefinition1.serviceUnitName, _))
            .WillOnce(DoAll(SetArgPointee<2>(addressWithWrongPort),
                            Return(ndk::ScopedAStatus::ok())));

    FindRpcServerResult findResult;
    const auto status =
            mGatewaySession->findRpcServerByName(mFindRpcServerByNameParams, &findResult);

    EXPECT_FALSE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), HasSubstr("Failed to parse port number"));
}

TEST_F(SdvGatewaySessionImplTest, SubscribeToPublicationByNameFailsWhenServiceUnitNotFound) {
    EXPECT_CALL(*mPrivilegedServiceDiscoveryAgent, fetchServiceUnitsByNameForProcess(_, _, _))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));
    EXPECT_CALL(*mDataTunnelAgent, SubscribeToPublication(_, _)).Times(0);

    SubscribeToPublicationByNameParams params{.sdvVmName = kSdvVmName,
                                              .sdvPackageName = kSdvPackageName,
                                              .serviceBundleName = kServiceBundleName,
                                              .serviceUnitName = kServiceUnitName};
    std::shared_ptr<IDataTunnelPublication> dataTunnelPublication;
    const auto status =
            mGatewaySession->subscribeToPublicationByName(params, &dataTunnelPublication);

    EXPECT_FALSE(status.isOk());
    const std::string expectedErrorString = "No publication service unit found";
    EXPECT_THAT(std::string(status.getMessage()), expectedErrorString);
}

TEST_F(SdvGatewaySessionImplTest, SubscribeToPublicationByNameFailsWhenMultipleServiceUnitsFound) {
    std::shared_ptr<IServiceUnitFetchListener> capturedListener = nullptr;

    EXPECT_CALL(*mPrivilegedServiceDiscoveryAgent,
                fetchServiceUnitsByNameForProcess(Eq(mQueryParameters), _, _))
            .WillOnce(DoAll(SaveArg<1>(&capturedListener),  // Capture the listener
                            [&capturedListener](const auto&, const auto&, const auto&) {
                                capturedListener->onServiceUnitFound(
                                        std::vector<ServiceUnitDefinition>(2));
                                return ndk::ScopedAStatus::ok();
                            }));

    EXPECT_CALL(*mDataTunnelAgent, SubscribeToPublication(_, _)).Times(0);

    SubscribeToPublicationByNameParams params{.sdvVmName = kSdvVmName,
                                              .sdvPackageName = kSdvPackageName,
                                              .serviceBundleName = kServiceBundleName,
                                              .serviceUnitName = kServiceUnitName};
    std::shared_ptr<IDataTunnelPublication> dataTunnelPublication;
    const auto status =
            mGatewaySession->subscribeToPublicationByName(params, &dataTunnelPublication);

    EXPECT_FALSE(status.isOk());
    const std::string expectedErrorString = "Multiple publication service units found";
    EXPECT_THAT(std::string(status.getMessage()), expectedErrorString);
}

TEST_F(SdvGatewaySessionImplTest, SubscribeToPublicationByNameFailsWhenServiceIsNotPublisher) {
    std::shared_ptr<IServiceUnitFetchListener> capturedListener = nullptr;

    EXPECT_CALL(*mPrivilegedServiceDiscoveryAgent,
                fetchServiceUnitsByNameForProcess(Eq(mQueryParameters), _, _))
            .WillOnce(DoAll(SaveArg<1>(&capturedListener),  // Capture the listener
                            [&capturedListener](const auto&, const auto&, const auto&) {
                                capturedListener->onServiceUnitFound(
                                        std::vector<ServiceUnitDefinition>(1));
                                return ndk::ScopedAStatus::ok();
                            }));

    EXPECT_CALL(*mDataTunnelAgent, SubscribeToPublication(_, _)).Times(0);

    SubscribeToPublicationByNameParams params{.sdvVmName = kSdvVmName,
                                              .sdvPackageName = kSdvPackageName,
                                              .serviceBundleName = kServiceBundleName,
                                              .serviceUnitName = kServiceUnitName};
    std::shared_ptr<IDataTunnelPublication> dataTunnelPublication;
    const auto status =
            mGatewaySession->subscribeToPublicationByName(params, &dataTunnelPublication);

    EXPECT_FALSE(status.isOk());
    const std::string expectedErrorString = "Service does not container publisher metadata";
    EXPECT_THAT(std::string(status.getMessage()), expectedErrorString);
}

TEST_F(SdvGatewaySessionImplTest, SubscribeToPublicationByNameFailsWhenDtSubscribeFails) {
    std::vector<ServiceUnitDefinition> services{ServiceUnitDefinition{
            .appMetadata = ApplicationMetadata{.typedMetadata = PublisherUnitMetadata{}}}};
    std::shared_ptr<IServiceUnitFetchListener> capturedListener = nullptr;

    EXPECT_CALL(*mPrivilegedServiceDiscoveryAgent,
                fetchServiceUnitsByNameForProcess(Eq(mQueryParameters), _, _))
            .WillOnce(DoAll(SaveArg<1>(&capturedListener),  // Capture the listener
                            [&capturedListener, services](const auto&, const auto&, const auto&) {
                                capturedListener->onServiceUnitFound(services);
                                return ndk::ScopedAStatus::ok();
                            }));
    EXPECT_CALL(*mDataTunnelAgent, SubscribeToPublication(_, _))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::fromExceptionCode(-1))));

    SubscribeToPublicationByNameParams params{.sdvVmName = kSdvVmName,
                                              .sdvPackageName = kSdvPackageName,
                                              .serviceBundleName = kServiceBundleName,
                                              .serviceUnitName = kServiceUnitName};
    std::shared_ptr<IDataTunnelPublication> dataTunnelPublication;
    const auto status =
            mGatewaySession->subscribeToPublicationByName(params, &dataTunnelPublication);

    EXPECT_FALSE(status.isOk());
    const std::string expectedErrorString =
            "Cannot subscribe to DT publication: Status(-1, EX_SECURITY): ''";
    EXPECT_THAT(std::string(status.getMessage()), expectedErrorString);
}

TEST_F(SdvGatewaySessionImplTest,
       SubscribeToPublicationByNameFailsWhenPrivilegedServiceDiscoveryFails) {
    std::vector<ServiceUnitDefinition> services{ServiceUnitDefinition{
            .appMetadata = ApplicationMetadata{.typedMetadata = PublisherUnitMetadata{}}}};
    std::shared_ptr<IServiceUnitFetchListener> capturedListener = nullptr;

    EXPECT_CALL(*mPrivilegedServiceDiscoveryAgent,
                fetchServiceUnitsByNameForProcess(Eq(mQueryParameters), _, _))
            .WillOnce(DoAll(SaveArg<1>(&capturedListener),  // Capture the listener
                            [&capturedListener, services](const auto&, const auto&, const auto&) {
                                capturedListener->onServiceUnitFound(services);
                                return ndk::ScopedAStatus::fromExceptionCode(-1);
                            }));

    SubscribeToPublicationByNameParams params{.sdvVmName = kSdvVmName,
                                              .sdvPackageName = kSdvPackageName,
                                              .serviceBundleName = kServiceBundleName,
                                              .serviceUnitName = kServiceUnitName};
    std::shared_ptr<IDataTunnelPublication> dataTunnelPublication;
    const auto status =
            mGatewaySession->subscribeToPublicationByName(params, &dataTunnelPublication);

    EXPECT_FALSE(status.isOk());
    const std::string expectedErrorString = "Status(-1, EX_SECURITY): ''";
    EXPECT_THAT(std::string(status.getMessage()), expectedErrorString);
}

TEST_F(SdvGatewaySessionImplTest, SubscribeToPublicationSucceeds) {
    std::vector<ServiceUnitDefinition> services{ServiceUnitDefinition{
            .appMetadata = ApplicationMetadata{.typedMetadata = PublisherUnitMetadata{}}}};
    std::shared_ptr<IServiceUnitFetchListener> capturedListener = nullptr;

    EXPECT_CALL(*mPrivilegedServiceDiscoveryAgent, fetchServiceUnitsByNameForProcess(_, _, _))
            .WillOnce(DoAll(SaveArg<1>(&capturedListener),  // Capture the listener
                            [&capturedListener, services](const auto&, const auto&, const auto&) {
                                capturedListener->onServiceUnitFound(services);
                                return ndk::ScopedAStatus::ok();
                            }));

    aidl::google::sdv::data_tunnel::PublicationDescriptor
            expectedPublicationDescriptor{.publication_id = 1,
                                          .message_size = 4096,
                                          .message_count = 100};

    EXPECT_CALL(*mDataTunnelAgent, SubscribeToPublication(_, _))
            .WillOnce(DoAll(
                    // The lambda with the Invoke captures the expectedPublicationDescriptor by
                    // reference so it can be moved. The reason why this is needed is because the
                    // descriptor has a an MQDescriptor member that does not support to be copied so
                    // it should be moved instead.
                    Invoke([&](const ::aidl::google::sdv::identity::
                                       UnitIdentifier& /*in_unit_identifier*/,
                               ::aidl::google::sdv::data_tunnel::PublicationDescriptor*
                                       out_publication_descriptor_ptr) {
                        *out_publication_descriptor_ptr = std::move(expectedPublicationDescriptor);
                    }),
                    Return(::ndk::ScopedAStatus::ok())));

    SubscribeToPublicationByNameParams params{.sdvVmName = kSdvVmName,
                                              .sdvPackageName = kSdvPackageName,
                                              .serviceBundleName = kServiceBundleName,
                                              .serviceUnitName = kServiceUnitName};

    std::shared_ptr<IDataTunnelPublication> dataTunnelPublication;
    const auto status =
            mGatewaySession->subscribeToPublicationByName(params, &dataTunnelPublication);

    EXPECT_TRUE(status.isOk());
}

class SdvGatewaySessionImplAuthoritiesTest : public SdvGatewaySessionCreated {
protected:
    void SetUp() override {
        SdvGatewaySessionCreated::SetUp();

        ndk::SpAIBinder linkToDeath;
        std::vector<std::string> emptyStringPackageName{""};
        EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
                .WillOnce(DoAll(SetArgPointee<1>(emptyStringPackageName),
                                Return(ByMove(ndk::ScopedAStatus::ok()))));
        EXPECT_CALL(*mPrivilegedIdentityAgent,
                    createIdentityForProcess(Eq(ServiceIdentity::EcPublicKey{mKey.keyValue}),
                                             Eq(std::ref(mFqin)), _, _, _))
                .WillOnce(DoAll(SetArgPointee<4>(mServiceIdentity),
                                Return(ByMove(ndk::ScopedAStatus::ok()))));
        EXPECT_CALL(*mDataTunnelAgent, Connect(_, _))
                .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));
        EXPECT_CALL(*mCertificateAuthority, isEnabled(_))
                .WillOnce(DoAll(SetArgPointee<0>(true), Return(ByMove(ndk::ScopedAStatus::ok()))));
        ON_CALL(*mCertificateAuthority, removeAuthoritiesListener(_))
                .WillByDefault(
                        [](const std::shared_ptr<aidl::google::sdv::ca::IAuthoritiesListener>&) {
                            return ndk::ScopedAStatus::ok();
                        });

        InitCommsParams initCommsParams;
        initCommsParams.linkToDeath = linkToDeath;
        initCommsParams.identityKey = mKey;
        initCommsParams.sdvPackageName = mFqin.sdvPackageName;
        initCommsParams.serviceBundleName = mFqin.serviceBundleName;
        const auto status = mGatewaySession->initComms(initCommsParams);

        EXPECT_TRUE(status.isOk());
        EXPECT_THAT(std::string(status.getMessage()), IsEmpty());
    }
};

TEST_F(SdvGatewaySessionImplAuthoritiesTest, SetAuthoritiesListenerShouldRegisterToCommStack) {
    auto authoritiesListener = ndk::SharedRefBase::make<MockAuthoritiesListener>();
    EXPECT_CALL(*mCertificateAuthority, addAuthoritiesListener(_))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));

    const auto status = mGatewaySession->setAuthoritiesListener(authoritiesListener);

    EXPECT_TRUE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), IsEmpty());
}

TEST_F(SdvGatewaySessionImplAuthoritiesTest, CloseShouldUnregisterAuthoritiesListener) {
    auto authoritiesListener = ndk::SharedRefBase::make<MockAuthoritiesListener>();
    EXPECT_CALL(*mCertificateAuthority, addAuthoritiesListener(_))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));
    EXPECT_CALL(*mCertificateAuthority, removeAuthoritiesListener(_))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));

    const auto status = mGatewaySession->setAuthoritiesListener(authoritiesListener);
    mGatewaySession->close();

    EXPECT_TRUE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), IsEmpty());
}

TEST_F(SdvGatewaySessionImplAuthoritiesTest,
       SetAuthoritiesListenerFailedWhenCertificateAuthorityCallFails) {
    auto authoritiesListener = ndk::SharedRefBase::make<MockAuthoritiesListener>();
    EXPECT_CALL(*mCertificateAuthority, addAuthoritiesListener(_))
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::fromExceptionCode(-1))));

    const auto status = mGatewaySession->setAuthoritiesListener(authoritiesListener);

    EXPECT_FALSE(status.isOk());
}

TEST_F(SdvGatewaySessionImplAuthoritiesTest, SetAuthoritiesListenerTwiceShouldBeRejected) {
    auto authoritiesListener1 = ndk::SharedRefBase::make<MockAuthoritiesListener>();
    auto authoritiesListener2 = ndk::SharedRefBase::make<MockAuthoritiesListener>();
    EXPECT_CALL(*mCertificateAuthority, addAuthoritiesListener(_))
            .Times(1)
            .WillOnce(Return(ByMove(ndk::ScopedAStatus::ok())));

    const auto status1 = mGatewaySession->setAuthoritiesListener(authoritiesListener1);
    const auto status2 = mGatewaySession->setAuthoritiesListener(authoritiesListener2);

    EXPECT_TRUE(status1.isOk());
    EXPECT_THAT(std::string(status1.getMessage()), IsEmpty());

    EXPECT_FALSE(status2.isOk());
    EXPECT_THAT(std::string(status2.getMessage()), "listener is already set");
}

TEST_F(SdvGatewaySessionImplAuthoritiesTest, SetNullAuthoritiesListenerReturnsFailure) {
    EXPECT_CALL(*mCertificateAuthority, addAuthoritiesListener(_)).Times(0);

    const auto status = mGatewaySession->setAuthoritiesListener(nullptr);

    EXPECT_FALSE(status.isOk());
    EXPECT_THAT(std::string(status.getMessage()), "listener is null");
}

}  // namespace test
}  // namespace android::sdv::gateway
