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

#include "SdvGatewaySdkTestBase.h"

#include <android/binder_process.h>
#include <binder/IServiceManager.h>

#include <mutex>

namespace android::sdv::gateway::client::test {

namespace {

android::sp<FakeServiceManager> fakeServiceManager() {
    static android::sp<FakeServiceManager>* instance = []() {
        auto sm = android::sp<FakeServiceManager>::make();
        android::setDefaultServiceManager(sm);

        ABinderProcess_setThreadPoolMaxThreadCount(1);
        ABinderProcess_startThreadPool();
        return new android::sp<FakeServiceManager>(sm);
    }();
    return *instance;
}

}  // namespace

void SdvGatewaySdkTestBase::SetUp() {
    fakeServiceManager()->clear();

    mCertificateAuthority =
            ndk::SharedRefBase::make<::android::sdv::gateway::client::test::CertificateAuthority>();
    ON_CALL(*mCertificateAuthority, removeAuthoritiesListener(::testing::_))
            .WillByDefault([](const std::shared_ptr<aidl::google::sdv::ca::IAuthoritiesListener>&) {
                return ndk::ScopedAStatus::ok();
            });
    ON_CALL(*mCertificateAuthority, isEnabled(::testing::_)).WillByDefault([](bool* outIsEnabled) {
        if (outIsEnabled) *outIsEnabled = false;
        return ndk::ScopedAStatus::ok();
    });
    AServiceManager_addService(mCertificateAuthority->asBinder().get(),
                               "google.sdv.ca.ICertificateAuthority/default");

    mRpcAgent = ndk::SharedRefBase::make<::android::sdv::gateway::test::MockRpcAgent>();
    AServiceManager_addService(mRpcAgent->asBinder().get(), "google.sdv.rpc.IRpcAgent/default");

    auto fqin = sdv_comms::id::ServiceFqin::Create("vm1", kSdkInitCommsParams.packageName,
                                                   kSdkInitCommsParams.serviceBundleName,
                                                   kSdkInitCommsParams.serviceInstanceName)
                        .value();
    sdv_comms::id::ServicePublicKey pubKey;
    auto identity = sdv_comms::id::ServiceIdentity::Create(12345, fqin, pubKey).value();

    ON_CALL(mMockSdvComms, GetSelfIdentity())
            .WillByDefault(
                    ::testing::Return(::sdv::SdvResult<sdv_comms::id::ServiceIdentity>(identity)));

    OverrideGetSdvCommsFnForTesting([this](const sdv_comms::id::ServiceFqin&) {
        return ::sdv::SdvResult<std::reference_wrapper<sdv_comms::SdvComms>>(mMockSdvComms);
    });

    StatusWithErrorMsg status;
    ASSERT_EQ(ASDVGateway_Client_new(&mClient, &status), ASDVGateway_StatusCode_OK);
    ASSERT_NE(mClient, nullptr);
}

void SdvGatewaySdkTestBase::TearDown() {
    if (mClient != nullptr) {
        StatusWithErrorMsg status;
        EXPECT_EQ(ASDVGateway_Client_delete(mClient, &status), ASDVGateway_StatusCode_OK);
        mClient = nullptr;
    }
    OverrideGetSdvCommsFnForTesting(nullptr);
    fakeServiceManager()->clear();
    mCertificateAuthority.reset();
    mRpcAgent.reset();
}

void SdvGatewaySdkInitTestBase::SetUp() {
    SdvGatewaySdkTestBase::SetUp();

    StatusWithErrorMsg status;
    ASSERT_EQ(ASDVGateway_Client_initComms(mClient, &kSdkInitCommsParams, &status),
              ASDVGateway_StatusCode_OK)
            << "Init comms failed.  Error: " << status.errorMessage;
}

}  // namespace android::sdv::gateway::client::test
