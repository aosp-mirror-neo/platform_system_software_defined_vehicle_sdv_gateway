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

#include "NotificationExecutor.h"
#include "RpcCredentialsManager.h"
#include "SdvGatewaySdkTestBase.h"
#include "StatusWithErrorMsg.h"
#include "TlsCert.h"
#include "libsdvgatewayclient.h"

#include <android/binder_auto_utils.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>
#include <binder/IServiceManager.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>

#include <sdv/mock_sdv_comms.hpp>
#include <sdv/sdv_comms.hpp>

namespace android::sdv::gateway::client {
namespace test {

using ::testing::DoAll;
using ::testing::NiceMock;
using ::testing::Return;

class RpcCredentialsManagerTest : public SdvGatewaySdkTestBase {
protected:
    void SetUp() override {
        SdvGatewaySdkTestBase::SetUp();

        mCertificateAuthority = ndk::SharedRefBase::make<
                ::android::sdv::gateway::client::test::CertificateAuthority>();
        ON_CALL(*mCertificateAuthority, requestCertification(::testing::_, ::testing::_))
                .WillByDefault(
                        [](const std::string&, std::string*) { return ndk::ScopedAStatus::ok(); });
        ON_CALL(*mCertificateAuthority, addAuthoritiesListener(::testing::_))
                .WillByDefault(
                        [](const std::shared_ptr<aidl::google::sdv::ca::IAuthoritiesListener>&) {
                            return ndk::ScopedAStatus::ok();
                        });
        ON_CALL(*mCertificateAuthority, removeAuthoritiesListener(::testing::_))
                .WillByDefault(
                        [](const std::shared_ptr<aidl::google::sdv::ca::IAuthoritiesListener>&) {
                            return ndk::ScopedAStatus::ok();
                        });
        ON_CALL(*mCertificateAuthority, isEnabled(::testing::_))
                .WillByDefault([](bool* outIsEnabled) {
                    if (outIsEnabled) *outIsEnabled = false;
                    return ndk::ScopedAStatus::ok();
                });

        AServiceManager_addService(mCertificateAuthority->asBinder().get(),
                                   "google.sdv.ca.ICertificateAuthority/default");
    }

    void TearDown() override {
        mCertificateAuthority.reset();
        SdvGatewaySdkTestBase::TearDown();
    }
};

TEST_F(RpcCredentialsManagerTest, InitSucceeds) {
    auto notificationExecutor = std::make_shared<NotificationExecutor>();
    auto managerResult = RpcCredentialsManager::Create(notificationExecutor, mMockSdvComms);
    ASSERT_TRUE(managerResult.has_value());
    EXPECT_NE(managerResult.value(), nullptr);
}

TEST_F(RpcCredentialsManagerTest, CreateFailsWhenNotificationExecutorIsNull) {
    auto managerResult = RpcCredentialsManager::Create(nullptr, mMockSdvComms);
    ASSERT_FALSE(managerResult.has_value());
    EXPECT_EQ(managerResult.error().getStatusCode(), ::sdv::SdvStatusCode::kInvalidArgument);
}

TEST_F(RpcCredentialsManagerTest, OnAuthoritiesChangedTriggersClientNotification) {
    std::shared_ptr<aidl::google::sdv::ca::IAuthoritiesListener> capturedListener;
    EXPECT_CALL(*mCertificateAuthority, isEnabled(::testing::_)).WillOnce([](bool* outIsEnabled) {
        *outIsEnabled = true;
        return ndk::ScopedAStatus::ok();
    });

    EXPECT_CALL(*mCertificateAuthority, addAuthoritiesListener(::testing::_))
            .WillOnce([&capturedListener](
                              const std::shared_ptr<aidl::google::sdv::ca::IAuthoritiesListener>&
                                      listener) {
                capturedListener = listener;
                // Run onAuthoritiesChanged in a detached thread to avoid a self-deadlock.
                // Since onAuthoritiesChanged will normally run in a separate binder thread this
                // is not an issue outside of the test context.
                std::thread([listener]() { listener->onAuthoritiesChanged("certs-pem"); }).detach();
                return ndk::ScopedAStatus::ok();
            });

    EXPECT_CALL(*mCertificateAuthority, requestCertification(::testing::_, ::testing::_))
            .WillOnce(::testing::Return(ndk::ScopedAStatus::ok()));

    ON_CALL(*mCertificateAuthority, removeAuthoritiesListener(::testing::_))
            .WillByDefault([](const std::shared_ptr<aidl::google::sdv::ca::IAuthoritiesListener>&) {
                return ndk::ScopedAStatus::ok();
            });

    auto notificationExecutor = std::make_shared<NotificationExecutor>();
    auto managerResult = RpcCredentialsManager::Create(notificationExecutor, mMockSdvComms);
    ASSERT_TRUE(managerResult.has_value());
    auto manager = std::move(managerResult.value());

    struct CallbackData {
        std::mutex mutex;
        std::condition_variable cv;
        bool triggered = false;
        ASDVGateway_ClientNotificationType_t triggeredType;
    } callbackData;

    manager->setClientNotificationCallback(
            [](ASDVGateway_ClientNotificationType_t type, void* userData) {
                auto* data = static_cast<CallbackData*>(userData);
                std::lock_guard guard(data->mutex);
                data->triggered = true;
                data->triggeredType = type;
                data->cv.notify_all();
            },
            &callbackData);

    ASSERT_NE(capturedListener, nullptr);
    capturedListener->onAuthoritiesChanged("new-certs-pem");

    std::unique_lock lock(callbackData.mutex);
    bool completed = callbackData.cv.wait_for(lock, std::chrono::milliseconds(500),
                                              [&]() { return callbackData.triggered; });
    EXPECT_TRUE(completed);
    EXPECT_EQ(callbackData.triggeredType, ASDVGateway_ClientNotificationType_RootCertsChanged);
}

TEST_F(RpcCredentialsManagerTest, CreateRpcCredentialsSucceedsInsecure) {
    auto notificationExecutor = std::make_shared<NotificationExecutor>();
    auto managerResult = RpcCredentialsManager::Create(notificationExecutor, mMockSdvComms);
    ASSERT_TRUE(managerResult.has_value());
    auto manager = std::move(managerResult.value());

    auto fqin = sdv_comms::id::ServiceFqin::Create("vm1", "test.package", "TestBundle", "default")
                        .value();
    auto credsResult = manager->createRpcCredentials(fqin);
    ASSERT_TRUE(credsResult.has_value());
    EXPECT_EQ(credsResult.value(), nullptr);
}

TEST_F(RpcCredentialsManagerTest, CreateRpcCredentialsSucceedsSecure) {
    EXPECT_CALL(*mCertificateAuthority, isEnabled(::testing::_)).WillOnce([](bool* outIsEnabled) {
        *outIsEnabled = true;
        return ndk::ScopedAStatus::ok();
    });

    EXPECT_CALL(*mCertificateAuthority, addAuthoritiesListener(::testing::_))
            .WillOnce([](const std::shared_ptr<aidl::google::sdv::ca::IAuthoritiesListener>&
                                 listener) {
                std::thread([listener]() {
                    listener->onAuthoritiesChanged("root-certs-pem");
                }).detach();
                return ndk::ScopedAStatus::ok();
            });

    EXPECT_CALL(*mCertificateAuthority, requestCertification(::testing::_, ::testing::_))
            .WillOnce([](const std::string&, std::string* outCertChain) {
                *outCertChain = "cert-chain-pem";
                return ndk::ScopedAStatus::ok();
            });

    ON_CALL(*mCertificateAuthority, removeAuthoritiesListener(::testing::_))
            .WillByDefault([](const std::shared_ptr<aidl::google::sdv::ca::IAuthoritiesListener>&) {
                return ndk::ScopedAStatus::ok();
            });

    auto notificationExecutor = std::make_shared<NotificationExecutor>();
    auto managerResult = RpcCredentialsManager::Create(notificationExecutor, mMockSdvComms);
    ASSERT_TRUE(managerResult.has_value());
    auto manager = std::move(managerResult.value());

    EXPECT_EQ(manager->getCredentialsCount(), 0);

    auto fqin =
            sdv_comms::id::ServiceFqin::Create("customvm", "test.package", "TestBundle", "default")
                    .value();
    auto credsResult = manager->createRpcCredentials(fqin);
    ASSERT_TRUE(credsResult.has_value());
    auto* rpcCredentials = credsResult.value();
    ASSERT_NE(rpcCredentials, nullptr);
    EXPECT_EQ(manager->getCredentialsCount(), 1);

    std::string serviceFqinStr = "customvm:test.package.TestBundle/default";
    auto digest =
            sha256(reinterpret_cast<const uint8_t*>(serviceFqinStr.data()), serviceFqinStr.size());
    std::string expectedSan = base32DnsSec(digest);

    EXPECT_STREQ(rpcCredentials->subjectAlternativeName, expectedSan.c_str());
    EXPECT_STREQ(rpcCredentials->vmName, "customvm");
    EXPECT_STREQ(rpcCredentials->rootCertsPem, "root-certs-pem");
    EXPECT_STREQ(rpcCredentials->certChainPem, "cert-chain-pem");
    EXPECT_NE(rpcCredentials->privateKeyPem, nullptr);

    // Passing an unknown credentials pointer should not delete anything
    ASDVGateway_RpcCredentials_t unknownCredentials{};
    manager->deleteRpcCredentials(&unknownCredentials);
    EXPECT_EQ(manager->getCredentialsCount(), 1);

    // Deleting nullptr should not change count
    manager->deleteRpcCredentials(nullptr);
    EXPECT_EQ(manager->getCredentialsCount(), 1);

    manager->deleteRpcCredentials(rpcCredentials);
    EXPECT_EQ(manager->getCredentialsCount(), 0);
}

TEST_F(RpcCredentialsManagerTest, RpcCredentialsShouldSucceedInsecure) {
    StatusWithErrorMsg status;
    ASSERT_EQ(ASDVGateway_Client_initComms(mClient, &kSdkInitCommsParams, &status),
              ASDVGateway_StatusCode_OK)
            << "Init comms failed: " << status.errorMessage;

    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    EXPECT_EQ(ASDVGateway_Client_rpcCredentials(mClient, &rpcCredentials, &status),
              ASDVGateway_StatusCode_OK)
            << "Error: " << status.errorMessage;
    EXPECT_EQ(rpcCredentials, nullptr);
}

TEST_F(RpcCredentialsManagerTest, RpcCredentialsShouldSucceedSecure) {
    EXPECT_CALL(*mCertificateAuthority, isEnabled(::testing::_)).WillOnce([](bool* outIsEnabled) {
        *outIsEnabled = true;
        return ndk::ScopedAStatus::ok();
    });

    EXPECT_CALL(*mCertificateAuthority, addAuthoritiesListener(::testing::_))
            .WillOnce([](const std::shared_ptr<aidl::google::sdv::ca::IAuthoritiesListener>&
                                 listener) {
                std::thread([listener]() {
                    listener->onAuthoritiesChanged("root-certs-pem");
                }).detach();
                return ndk::ScopedAStatus::ok();
            });

    EXPECT_CALL(*mCertificateAuthority, requestCertification(::testing::_, ::testing::_))
            .WillOnce([](const std::string&, std::string* outCertChain) {
                *outCertChain = "cert-chain-pem";
                return ndk::ScopedAStatus::ok();
            });

    StatusWithErrorMsg status;
    ASSERT_EQ(ASDVGateway_Client_initComms(mClient, &kSdkInitCommsParams, &status),
              ASDVGateway_StatusCode_OK)
            << "Init comms failed: " << status.errorMessage;

    auto* credentialsManager = mClient->getRpcCredentialsManager();
    ASSERT_NE(credentialsManager, nullptr);
    EXPECT_EQ(credentialsManager->getCredentialsCount(), 0);

    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    EXPECT_EQ(ASDVGateway_Client_rpcCredentials(mClient, &rpcCredentials, &status),
              ASDVGateway_StatusCode_OK)
            << "Error: " << status.errorMessage;
    ASSERT_NE(rpcCredentials, nullptr);
    EXPECT_EQ(credentialsManager->getCredentialsCount(), 1);

    std::string serviceFqinStr = "vm1:test.package.name.TestBundle/default";
    auto digest =
            sha256(reinterpret_cast<const uint8_t*>(serviceFqinStr.data()), serviceFqinStr.size());
    std::string expectedSan = base32DnsSec(digest);

    EXPECT_STREQ(rpcCredentials->subjectAlternativeName, expectedSan.c_str());
    EXPECT_STREQ(rpcCredentials->vmName, "vm1");
    EXPECT_STREQ(rpcCredentials->rootCertsPem, "root-certs-pem");
    EXPECT_STREQ(rpcCredentials->certChainPem, "cert-chain-pem");
    EXPECT_NE(rpcCredentials->privateKeyPem, nullptr);

    // Deleting an unknown credentials pointer should not delete anything
    ASDVGateway_RpcCredentials_t unknownCredentials{};
    ASDVGateway_Client_deleteRpcCredentials(mClient, &unknownCredentials);
    EXPECT_EQ(credentialsManager->getCredentialsCount(), 1);

    // Deleting nullptr should not change count
    ASDVGateway_Client_deleteRpcCredentials(mClient, nullptr);
    EXPECT_EQ(credentialsManager->getCredentialsCount(), 1);

    ASDVGateway_Client_deleteRpcCredentials(mClient, rpcCredentials);
    EXPECT_EQ(credentialsManager->getCredentialsCount(), 0);
}

TEST_F(RpcCredentialsManagerTest, RpcCredentialsShouldFailWhenOutRpcCredentialsIsNull) {
    StatusWithErrorMsg status;
    ASSERT_EQ(ASDVGateway_Client_initComms(mClient, &kSdkInitCommsParams, &status),
              ASDVGateway_StatusCode_OK)
            << "Init comms failed: " << status.errorMessage;

    EXPECT_EQ(ASDVGateway_Client_rpcCredentials(mClient, nullptr, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_THAT(status.errorMessage, ::testing::HasSubstr("outRpcCredentials is null"));
}

TEST_F(RpcCredentialsManagerTest, RpcCredentialsShouldFailWhenClientIsNull) {
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_rpcCredentials(nullptr, &rpcCredentials, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_THAT(status.errorMessage, ::testing::HasSubstr("client is null"));
}

TEST_F(RpcCredentialsManagerTest, RpcCredentialsShouldFailWhenClientIsUninitialized) {
    ASDVGateway_RpcCredentials_t* rpcCredentials = nullptr;
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_rpcCredentials(mClient, &rpcCredentials, &status),
              ASDVGateway_StatusCode_FAILED_PRECONDITION);
    EXPECT_THAT(status.errorMessage, ::testing::HasSubstr("Comms is not initialized"));
}

TEST_F(RpcCredentialsManagerTest, DeleteRpcCredentialsWhenClientIsNullDoesNotCrash) {
    ASDVGateway_Client_deleteRpcCredentials(nullptr, nullptr);
    ASDVGateway_RpcCredentials_t unknownCredentials{};
    ASDVGateway_Client_deleteRpcCredentials(nullptr, &unknownCredentials);
}

TEST_F(RpcCredentialsManagerTest, DeleteRpcCredentialsWhenClientIsUninitializedDoesNotCrash) {
    ASDVGateway_Client_deleteRpcCredentials(mClient, nullptr);
    ASDVGateway_RpcCredentials_t unknownCredentials{};
    ASDVGateway_Client_deleteRpcCredentials(mClient, &unknownCredentials);
}

}  // namespace test
}  // namespace android::sdv::gateway::client
