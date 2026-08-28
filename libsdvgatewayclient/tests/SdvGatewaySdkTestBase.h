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

#include "MockCertificateAuthority.h"
#include "MockRpcAgent.h"
#include "SdvGatewayClientSdkImpl.h"
#include "StatusWithErrorMsg.h"
#include "libsdvgatewayclient.h"

#include <android/binder_manager.h>
#include <fakeservicemanager/FakeServiceManager.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <sdv/mock_sdv_comms.hpp>
#include <sdv/sdv_comms.hpp>

namespace android::sdv::gateway::client::test {

constexpr ASDVGateway_InitCommsParams_t kSdkInitCommsParams = {
        .packageName = "test.package.name",
        .serviceBundleName = "TestBundle",
        .serviceInstanceName = "default",
};

/**
 * Common base class for unit tests of SDK-based libsdvgatewayclient implementations.
 * Sets up environment, mock CA service, mock SDV Comms, and creates mClient.
 */
class SdvGatewaySdkTestBase : public ::testing::Test {
protected:
    void SetUp() override;
    void TearDown() override;

    ::testing::NiceMock<sdv_comms::MockSdvComms> mMockSdvComms;
    std::shared_ptr<::android::sdv::gateway::client::test::CertificateAuthority>
            mCertificateAuthority;
    std::shared_ptr<::android::sdv::gateway::test::MockRpcAgent> mRpcAgent;
    ASDVGateway_Client* mClient{nullptr};
};

/**
 * Descendant of SdvGatewaySdkTestBase that also initializes comms in SetUp().
 */
class SdvGatewaySdkInitTestBase : public SdvGatewaySdkTestBase {
protected:
    void SetUp() override;
};

}  // namespace android::sdv::gateway::client::test
