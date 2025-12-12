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

#include "IdentityVerifierImpl.h"
#include "SdvGateway.h"
#include "SdvGatewayConfig.h"
#include "SdvGatewayResult.h"
#include "SdvGatewayServiceTestBaseAgentsStarted.h"

#include <aidl/google/sdv/identity/LocalServiceFqin.h>
#include <aidl/google/sdv/identity/ProcessIdentifier.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <log/log.h>

#include <string>

namespace android::sdv::gateway {
namespace test {

using ::aidl::google::sdv::identity::LocalServiceFqin;
using ::aidl::google::sdv::identity::ProcessIdentifier;
using ::android::sdv::gateway::SdvGatewayConfig;
using ::testing::_;
using ::testing::ByMove;
using ::testing::DoAll;
using ::testing::HasSubstr;
using ::testing::Return;
using ::testing::SetArgPointee;

class IdentityVerifierImplTest : public SdvGatewayServiceTestBaseAgentsStarted {
protected:
    void SetUp() override {
        SdvGatewayServiceTestBaseAgentsStarted::SetUp();

        SdvGatewayResult result;
        auto maybeConfig =
                SdvGatewayConfig::createFromJson(createValidJsonConfigurationString(), &result);
        ASSERT_TRUE(maybeConfig.has_value());
        ASSERT_TRUE(result.isOk());
        mGatewayConfig = *maybeConfig;

        mIdentityVerifier = std::make_shared<IdentityVerifierImpl>(mGatewayConfig, nullptr);
        mIdentityVerifier->init();

        mIdentity =
                ProcessIdentifier{.pid = AIBinder_getCallingPid(), .uid = AIBinder_getCallingUid()};
    }

    std::shared_ptr<IdentityVerifierImpl> mIdentityVerifier;
    SdvGatewayConfig mGatewayConfig;
    ProcessIdentifier mIdentity;
    LocalServiceFqin mTestFqin = LocalServiceFqin{.sdvPackageName = "random.package",
                                                  .serviceBundleName = "Bundle",
                                                  .serviceInstanceName = "default"};
};

TEST_F(IdentityVerifierImplTest, ReturnsErrorWhenNoPackageManagerProxyProvided) {
    auto identityVerifier = std::make_shared<IdentityVerifierImpl>(mGatewayConfig, nullptr);
    auto identity =
            ProcessIdentifier{.pid = AIBinder_getCallingPid(), .uid = AIBinder_getCallingUid()};
    bool verdict = false;

    auto status =
            identityVerifier->verifyFqinForProcess(LocalServiceFqin{.sdvPackageName =
                                                                            "random.package",
                                                                    .serviceBundleName = "Bundle",
                                                                    .serviceInstanceName =
                                                                            "default"},
                                                   identity, &verdict);

    EXPECT_FALSE(status.isOk());
    EXPECT_EQ(status.errorMessage, "IdentityVerifierImpl has no connection to PackageManager.");
}

TEST_F(IdentityVerifierImplTest, PassesWithValidSharedUid) {
    std::vector<std::string> stringPackageName{"shared:" + mTestFqin.sdvPackageName};
    int32_t callerUid = AIBinder_getCallingUid();
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(stringPackageName),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mPackageManagerProxy, getPackageUid(_, _, _, _))
            .WillOnce(DoAll(SetArgPointee<3>(callerUid), Return(ByMove(ndk::ScopedAStatus::ok()))));
    bool verdict = false;

    auto status = mIdentityVerifier->verifyFqinForProcess(mTestFqin, mIdentity, &verdict);

    EXPECT_TRUE(status.isOk());
    EXPECT_TRUE(verdict);
}

TEST_F(IdentityVerifierImplTest, ReturnsErrorWithEmptySdvPackageName) {
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _)).Times(0);
    bool verdict = false;

    auto status =
            mIdentityVerifier->verifyFqinForProcess(LocalServiceFqin{.sdvPackageName = "",
                                                                     .serviceBundleName = "Bundle",
                                                                     .serviceInstanceName =
                                                                             "default"},
                                                    mIdentity, &verdict);

    EXPECT_FALSE(status.isOk());
    EXPECT_EQ(status.errorMessage, "SdvPackageName must be provided.");
}

TEST_F(IdentityVerifierImplTest, ReturnsErrorWithNullResultPointer) {
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _)).Times(0);

    auto status = mIdentityVerifier->verifyFqinForProcess(mTestFqin, mIdentity, nullptr);

    EXPECT_FALSE(status.isOk());
    EXPECT_EQ(status.errorMessage, "outResult cannot be null.");
}

TEST_F(IdentityVerifierImplTest, ReturnsErrorWhenPackageManagerFailsToGetNames) {
    std::vector<std::string> emptyStringPackageName{""};
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(emptyStringPackageName),
                            Return(ByMove(ndk::ScopedAStatus::fromExceptionCode(-1)))));
    bool verdict = false;

    auto status = mIdentityVerifier->verifyFqinForProcess(mTestFqin, mIdentity, &verdict);

    EXPECT_FALSE(status.isOk());
    EXPECT_THAT(status.errorMessage, HasSubstr("Failed to get the package name"));
}

TEST_F(IdentityVerifierImplTest, ReturnsErrorWhenPackageManagerFailsToGetPackageUid) {
    std::vector<std::string> sharedPackageName{"shared:com.google.sdv"};
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(sharedPackageName),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mPackageManagerProxy, getPackageUid(_, _, _, _))
            .WillOnce(DoAll(SetArgPointee<3>(AIBinder_getCallingUid()),
                            Return(ByMove(ndk::ScopedAStatus::fromExceptionCode(-1)))));
    bool unusedVerdict = false;

    auto status = mIdentityVerifier->verifyFqinForProcess(mTestFqin, mIdentity, &unusedVerdict);

    EXPECT_FALSE(status.isOk());
    EXPECT_THAT(status.errorMessage, HasSubstr("Failed to get the package UID with exception"));
}

TEST_F(IdentityVerifierImplTest, FailsWithInvalidSharedUid) {
    std::vector<std::string> stringPackageName{"shared:" + mTestFqin.sdvPackageName};
    int32_t callerUid = AIBinder_getCallingUid();
    int32_t expectedUid = callerUid + 1;
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(stringPackageName),
                            Return(ByMove(ndk::ScopedAStatus::ok()))));
    EXPECT_CALL(*mPackageManagerProxy, getPackageUid(_, _, _, _))
            .WillOnce(
                    DoAll(SetArgPointee<3>(expectedUid), Return(ByMove(ndk::ScopedAStatus::ok()))));
    auto identity =
            ProcessIdentifier{.pid = AIBinder_getCallingPid(), .uid = AIBinder_getCallingUid()};
    bool verdict = false;

    auto status =
            mIdentityVerifier->verifyFqinForProcess(LocalServiceFqin{.sdvPackageName =
                                                                             "random.package",
                                                                     .serviceBundleName = "Bundle",
                                                                     .serviceInstanceName =
                                                                             "default"},
                                                    identity, &verdict);

    EXPECT_TRUE(status.isOk());
    EXPECT_FALSE(verdict);
}

struct IdentityVerifierImplTestCase {
    std::string testName;
    std::string packageName;
    std::string pmQueryResult;
};

class IdentityVerifierImplTestPositiveTest :
      public IdentityVerifierImplTest,
      public testing::WithParamInterface<IdentityVerifierImplTestCase> {
protected:
    void SetUp() override { IdentityVerifierImplTest::SetUp(); }
};

TEST_P(IdentityVerifierImplTestPositiveTest, IdentityVerifySucceedsWhenPackageNameAllowed) {
    const IdentityVerifierImplTestCase& testCase = GetParam();

    auto identity =
            ProcessIdentifier{.pid = AIBinder_getCallingPid(), .uid = AIBinder_getCallingUid()};
    std::vector<std::string> pmResult = {testCase.pmQueryResult};
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(pmResult), Return(ByMove(ndk::ScopedAStatus::ok()))));

    bool verdict = false;
    auto status =
            mIdentityVerifier->verifyFqinForProcess(LocalServiceFqin{.sdvPackageName =
                                                                             testCase.packageName,
                                                                     .serviceBundleName = "Bundle",
                                                                     .serviceInstanceName =
                                                                             "default"},
                                                    identity, &verdict);

    EXPECT_TRUE(status.isOk());
    EXPECT_TRUE(verdict);
}

INSTANTIATE_TEST_SUITE_P(
        IdentityVerifierImplTestPositiveTestSuiteInstantiation,
        IdentityVerifierImplTestPositiveTest,
        testing::ValuesIn<IdentityVerifierImplTestCase>({
                {.testName = "FullPackagenameAllowed",
                 .packageName = "com.android.sdv.gateway.test",
                 .pmQueryResult = ""},
                {.testName = "WildcardPackagenameAllowed",
                 .packageName = "c.d.e",
                 .pmQueryResult = ""},
                {.testName = "PackageNameAllowedForUid",
                 .packageName = "u.v.w",
                 .pmQueryResult = ""},
                {.testName = "PackageNameMatchesPmRecord",
                 .packageName = "aa.bb.cc",
                 .pmQueryResult = "aa.bb.cc"},
        }),
        [](const testing::TestParamInfo<IdentityVerifierImplTestPositiveTest::ParamType>& info) {
            return info.param.testName;
        });

class IdentityVerifierImplTestNegativeTest :
      public IdentityVerifierImplTest,
      public testing::WithParamInterface<IdentityVerifierImplTestCase> {
protected:
    void SetUp() override { IdentityVerifierImplTest::SetUp(); }
};

TEST_P(IdentityVerifierImplTestNegativeTest, PackageNameShouldBeRejected) {
    const IdentityVerifierImplTestCase& testCase = GetParam();

    auto identity =
            ProcessIdentifier{.pid = AIBinder_getCallingPid(), .uid = AIBinder_getCallingUid()};
    std::vector<std::string> pmResult = {testCase.pmQueryResult};
    EXPECT_CALL(*mPackageManagerProxy, getNamesForUids(_, _))
            .WillOnce(DoAll(SetArgPointee<1>(pmResult), Return(ByMove(ndk::ScopedAStatus::ok()))));

    bool verdict = false;
    auto status =
            mIdentityVerifier->verifyFqinForProcess(LocalServiceFqin{.sdvPackageName =
                                                                             testCase.packageName,
                                                                     .serviceBundleName = "Bundle",
                                                                     .serviceInstanceName =
                                                                             "default"},
                                                    identity, &verdict);

    EXPECT_TRUE(status.isOk());
    EXPECT_FALSE(verdict);
}

INSTANTIATE_TEST_SUITE_P(
        IdentityVerifierImplTestNegativeTestSuiteInstantiation,
        IdentityVerifierImplTestNegativeTest,
        testing::ValuesIn<IdentityVerifierImplTestCase>({
                {.testName = "WildcardOnlyMatchesOneLevel",
                 .packageName = "c.d.e.f",
                 .pmQueryResult = ""},
                {.testName = "FullPackagenameDoesNotMatchChildPackages",
                 .packageName = "a.b.c",
                 .pmQueryResult = ""},
                {.testName = "PackagenameInAllowlistOfOtherUid",
                 .packageName = "x.y.z",
                 .pmQueryResult = ""},
                {.testName = "PackagenameNotInAllowlist",
                 .packageName = "asd.qwe",
                 .pmQueryResult = ""},
                {.testName = "PackagenameNotMatchPmResult",
                 .packageName = "cc.bb.aa",
                 .pmQueryResult = "aa.bb.cc"},
        }),
        [](const testing::TestParamInfo<IdentityVerifierImplTestNegativeTest::ParamType>& info) {
            return info.param.testName;
        });

}  // namespace test
}  // namespace android::sdv::gateway
