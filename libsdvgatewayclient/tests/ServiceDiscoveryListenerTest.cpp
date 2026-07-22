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

#include "SdvGatewayClientSdkImpl.h"
#include "ServiceUnitDefinition.h"
#include "StatusWithErrorMsg.h"
#include "libsdvgatewayclient.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

#include <sdv/mock_sdv_comms.hpp>
#include <sdv/sd_listener.hpp>
#include <sdv/sdv_comms.hpp>

namespace android::sdv::gateway::client::test {

using ::testing::_;
using ::testing::ByMove;
using ::testing::DoAll;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::SaveArg;

class MockServiceUnitChangeListener : public ::sdv_comms::sd::ServiceUnitChangeListener {
public:
    virtual ~MockServiceUnitChangeListener() override { Die(); }
    MOCK_METHOD(void, Die, ());
    MOCK_METHOD(void, Stop, (), (override));
};

class ServiceDiscoveryListenerTest : public ::testing::Test {
protected:
    void SetUp() override {
        OverrideGetSdvCommsFnForTesting([this](const sdv_comms::id::ServiceFqin&) {
            return ::sdv::SdvResult<std::reference_wrapper<sdv_comms::SdvComms>>(mMockSdvComms);
        });

        StatusWithErrorMsg status;
        ASSERT_EQ(ASDVGateway_Client_new(&mClient, &status), ASDVGateway_StatusCode_OK);
        ASSERT_NE(mClient, nullptr);

        constexpr ASDVGateway_InitCommsParams_t kLocalInitCommsParams = {
                .packageName = "test.package.name",
                .serviceBundleName = "TestBundle",
                .serviceInstanceName = "default",
        };
        ASSERT_EQ(ASDVGateway_Client_initComms(mClient, &kLocalInitCommsParams, &status),
                  ASDVGateway_StatusCode_OK);
    }

    void TearDown() override {
        if (mClient != nullptr) {
            StatusWithErrorMsg status;
            EXPECT_EQ(ASDVGateway_Client_delete(mClient, &status), ASDVGateway_StatusCode_OK);
            mClient = nullptr;
        }
        OverrideGetSdvCommsFnForTesting(nullptr);
    }

    ::sdv_comms::MockSdvComms mMockSdvComms;
    ASDVGateway_Client* mClient = nullptr;
};

TEST_F(ServiceDiscoveryListenerTest, RegisterAndUnregisterByTypeSucceeds) {
    auto mockListener = std::make_unique<NiceMock<MockServiceUnitChangeListener>>();
    EXPECT_CALL(*mockListener, Die());

    EXPECT_CALL(mMockSdvComms, CreateServiceUnitChangeListenerByType(_, _))
            .WillOnce(Return(ByMove(std::move(mockListener))));

    constexpr ASDVGateway_UnitType_t kUnitType = {
            .sdvPackageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .unitTypeName = "MyUnitType",
    };

    ASDVGateway_ServiceUnitChangeByTypeListenerHandle* handle = nullptr;
    StatusWithErrorMsg status;

    auto callback = [](ASDVGateway_ServiceUnitChangeEventType,
                       const ASDVGateway_ServiceUnitDefinition*, void*) {};

    EXPECT_EQ(ASDVGateway_Client_registerListenerForServiceUnitChangeByType(mClient, &kUnitType,
                                                                            callback, nullptr,
                                                                            &handle, &status),
              ASDVGateway_StatusCode_OK);
    EXPECT_NE(handle, nullptr);

    EXPECT_EQ(ASDVGateway_Client_unregisterListenerForServiceUnitChangeByType(mClient, handle,
                                                                              &status),
              ASDVGateway_StatusCode_OK);
}

TEST_F(ServiceDiscoveryListenerTest, RegisterByTypeFiresCallbacksOnExecutor) {
    auto mockListener = std::make_unique<NiceMock<MockServiceUnitChangeListener>>();
    EXPECT_CALL(*mockListener, Die());

    ::sdv_comms::sd::ServiceUnitChangeListener::ListenerCallback capturedCallback;

    EXPECT_CALL(mMockSdvComms, CreateServiceUnitChangeListenerByType(_, _))
            .WillOnce(
                    DoAll(SaveArg<1>(&capturedCallback), Return(ByMove(std::move(mockListener)))));

    constexpr ASDVGateway_UnitType_t kUnitType = {
            .sdvPackageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .unitTypeName = "MyUnitType",
    };

    struct CallbackData {
        std::mutex mutex;
        std::condition_variable cv;
        int eventCount = 0;
        ASDVGateway_ServiceUnitChangeEventType lastEventType;
    } data;

    auto callback = [](ASDVGateway_ServiceUnitChangeEventType eventType,
                       const ASDVGateway_ServiceUnitDefinition*, void* userData) {
        auto* dataPtr = static_cast<CallbackData*>(userData);
        std::lock_guard<std::mutex> lock(dataPtr->mutex);
        dataPtr->eventCount++;
        dataPtr->lastEventType = eventType;
        dataPtr->cv.notify_one();
    };

    ASDVGateway_ServiceUnitChangeByTypeListenerHandle* handle = nullptr;
    StatusWithErrorMsg status;

    EXPECT_EQ(ASDVGateway_Client_registerListenerForServiceUnitChangeByType(mClient, &kUnitType,
                                                                            callback, &data,
                                                                            &handle, &status),
              ASDVGateway_StatusCode_OK);
    ASSERT_NE(handle, nullptr);
    ASSERT_TRUE(capturedCallback);

    auto fqin = ::sdv_comms::id::ServiceFqin::Create("my-vm", "test.package.name", "TestBundle",
                                                     "default")
                        .value();
    auto serviceId = ::sdv_comms::id::ServiceIdentity::Create(42, fqin, {}).value();
    auto unitId = ::sdv_comms::id::UnitIdentifier::Create(serviceId, "MyUnit").value();
    auto sdkUnitType =
            ::sdv_comms::sd::UnitType::Create("test.package.name", "TestBundle", "MyUnitType")
                    .value();

    ::sdv_comms::sd::ServiceUnitDefinition dummyDef{
            .unit_identifier = unitId,
            .unit_type = sdkUnitType,
    };

    // Fire a Registered event
    ::sdv_comms::sd::ServiceUnitChangeEvent regEvent{
            .event_type = ::sdv_comms::sd::ServiceUnitChangeEvent::Type::Registered,
            .unit_definition = dummyDef,
    };
    EXPECT_EQ(capturedCallback(regEvent), ::sdv::SdvStatusCode::kOk);

    {
        std::unique_lock<std::mutex> lock(data.mutex);
        data.cv.wait(lock, [&]() { return data.eventCount == 1; });
        EXPECT_EQ(data.lastEventType, ASDVGateway_ServiceUnitChangeEventType_REGISTERED);
    }

    // Fire an Unregistered event
    ::sdv_comms::sd::ServiceUnitChangeEvent unregEvent{
            .event_type = ::sdv_comms::sd::ServiceUnitChangeEvent::Type::Unregistered,
            .unit_definition = dummyDef,
    };
    EXPECT_EQ(capturedCallback(unregEvent), ::sdv::SdvStatusCode::kOk);

    {
        std::unique_lock<std::mutex> lock(data.mutex);
        data.cv.wait(lock, [&]() { return data.eventCount == 2; });
        EXPECT_EQ(data.lastEventType, ASDVGateway_ServiceUnitChangeEventType_UNREGISTERED);
    }

    EXPECT_EQ(ASDVGateway_Client_unregisterListenerForServiceUnitChangeByType(mClient, handle,
                                                                              &status),
              ASDVGateway_StatusCode_OK);
}

TEST_F(ServiceDiscoveryListenerTest, UnregisterByTypePreventsEnqueuedCallbacksFromFiring) {
    auto mockListener = std::make_unique<NiceMock<MockServiceUnitChangeListener>>();
    EXPECT_CALL(*mockListener, Die());

    ::sdv_comms::sd::ServiceUnitChangeListener::ListenerCallback capturedCallback;

    EXPECT_CALL(mMockSdvComms, CreateServiceUnitChangeListenerByType(_, _))
            .WillOnce(
                    DoAll(SaveArg<1>(&capturedCallback), Return(ByMove(std::move(mockListener)))));

    constexpr ASDVGateway_UnitType_t kUnitType = {
            .sdvPackageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .unitTypeName = "MyUnitType",
    };

    struct CallbackData {
        std::mutex mutex;
        std::condition_variable cv;
        int eventCount = 0;
        bool firstCallbackEntered = false;
        bool unregisterDone = false;
        bool allTasksProcessed = false;
    } data;

    auto callback = [](ASDVGateway_ServiceUnitChangeEventType,
                       const ASDVGateway_ServiceUnitDefinition*, void* userData) {
        auto* dataPtr = static_cast<CallbackData*>(userData);
        {
            std::lock_guard<std::mutex> lock(dataPtr->mutex);
            dataPtr->eventCount++;
            dataPtr->firstCallbackEntered = true;
        }
        dataPtr->cv.notify_one();
        // Sleep to ensure Callback 1 is still in-progress when the main thread calls unregister
        std::this_thread::sleep_for(std::chrono::seconds(1));
    };

    ASDVGateway_ServiceUnitChangeByTypeListenerHandle* handle = nullptr;
    StatusWithErrorMsg status;

    EXPECT_EQ(ASDVGateway_Client_registerListenerForServiceUnitChangeByType(mClient, &kUnitType,
                                                                            callback, &data,
                                                                            &handle, &status),
              ASDVGateway_StatusCode_OK);
    ASSERT_NE(handle, nullptr);
    ASSERT_TRUE(capturedCallback);

    auto fqin = ::sdv_comms::id::ServiceFqin::Create("my-vm", "test.package.name", "TestBundle",
                                                     "default")
                        .value();
    auto serviceId = ::sdv_comms::id::ServiceIdentity::Create(42, fqin, {}).value();
    auto unitId = ::sdv_comms::id::UnitIdentifier::Create(serviceId, "MyUnit").value();
    auto sdkUnitType =
            ::sdv_comms::sd::UnitType::Create("test.package.name", "TestBundle", "MyUnitType")
                    .value();

    ::sdv_comms::sd::ServiceUnitDefinition dummyDef{
            .unit_identifier = unitId,
            .unit_type = sdkUnitType,
    };

    ::sdv_comms::sd::ServiceUnitChangeEvent regEvent{
            .event_type = ::sdv_comms::sd::ServiceUnitChangeEvent::Type::Registered,
            .unit_definition = dummyDef,
    };

    auto executor = mClient->getNotificationExecutor();

    // Fire callback first time
    EXPECT_EQ(capturedCallback(regEvent), ::sdv::SdvStatusCode::kOk);

    // Enqueue an unrelated task to run after the first callback task.
    // This task will block the executor until the test thread finishes unregistering the listener.
    // We do this to avoid having both the NotificationExecutor thread (running the second callback
    // task) and the thread running unregister both blocking on the callback lock at the same time.
    // If that happened then it'll be nondeterministic which thread gets the lock after callback
    // 1 completes, and we'll get flaky test failures.
    executor->enqueue([&]() {
        std::unique_lock<std::mutex> lock(data.mutex);
        data.cv.wait(lock, [&]() { return data.unregisterDone; });
    });

    // Fire callback second time (gets enqueued after the unrelated task)
    EXPECT_EQ(capturedCallback(regEvent), ::sdv::SdvStatusCode::kOk);

    // Enqueue a final synchronization task that will run after Callback 2 completes.
    executor->enqueue([&]() {
        std::lock_guard<std::mutex> lock(data.mutex);
        data.allTasksProcessed = true;
        data.cv.notify_one();
    });

    // Wait until the first callback has been entered on the executor thread
    {
        std::unique_lock<std::mutex> lock(data.mutex);
        data.cv.wait(lock, [&]() { return data.firstCallbackEntered; });
    }

    // Synchronously unregister handle while first callback is in progress.
    // This will block until the first callback completes, and disable the second callback.
    EXPECT_EQ(ASDVGateway_Client_unregisterListenerForServiceUnitChangeByType(mClient, handle,
                                                                              &status),
              ASDVGateway_StatusCode_OK);

    // Unblock the unrelated task so the executor can proceed to the second callback task.
    {
        std::lock_guard<std::mutex> lock(data.mutex);
        data.unregisterDone = true;
    }
    data.cv.notify_one();

    // Wait for the executor to finish processing the task that was scheduled for callback
    // 2 (which shouldn't actually run the callback) and also our synchronization task.
    {
        std::unique_lock<std::mutex> lock(data.mutex);
        data.cv.wait(lock, [&]() { return data.allTasksProcessed; });
    }

    // Verify that the second callback did NOT execute (eventCount remains 1).
    {
        std::lock_guard<std::mutex> lock(data.mutex);
        EXPECT_EQ(data.eventCount, 1);
    }
}

TEST_F(ServiceDiscoveryListenerTest, RegisterByTypeNullArgs) {
    constexpr ASDVGateway_UnitType_t kUnitType = {
            .sdvPackageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .unitTypeName = "MyUnitType",
    };
    ASDVGateway_ServiceUnitChangeByTypeListenerHandle* handle = nullptr;
    StatusWithErrorMsg status;
    auto callback = [](ASDVGateway_ServiceUnitChangeEventType,
                       const ASDVGateway_ServiceUnitDefinition*, void*) {};

    EXPECT_EQ(ASDVGateway_Client_registerListenerForServiceUnitChangeByType(nullptr, &kUnitType,
                                                                            callback, nullptr,
                                                                            &handle, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);

    EXPECT_EQ(ASDVGateway_Client_registerListenerForServiceUnitChangeByType(mClient, nullptr,
                                                                            callback, nullptr,
                                                                            &handle, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);

    EXPECT_EQ(ASDVGateway_Client_registerListenerForServiceUnitChangeByType(mClient, &kUnitType,
                                                                            nullptr, nullptr,
                                                                            &handle, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);

    EXPECT_EQ(ASDVGateway_Client_registerListenerForServiceUnitChangeByType(mClient, &kUnitType,
                                                                            callback, nullptr,
                                                                            nullptr, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(ServiceDiscoveryListenerTest, RegisterByTypeUninitializedClient) {
    ASDVGateway_Client client;
    constexpr ASDVGateway_UnitType_t kUnitType = {
            .sdvPackageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .unitTypeName = "MyUnitType",
    };
    ASDVGateway_ServiceUnitChangeByTypeListenerHandle* handle = nullptr;
    StatusWithErrorMsg status;
    auto callback = [](ASDVGateway_ServiceUnitChangeEventType,
                       const ASDVGateway_ServiceUnitDefinition*, void*) {};

    EXPECT_EQ(ASDVGateway_Client_registerListenerForServiceUnitChangeByType(&client, &kUnitType,
                                                                            callback, nullptr,
                                                                            &handle, &status),
              ASDVGateway_StatusCode_FAILED_PRECONDITION);
}

TEST_F(ServiceDiscoveryListenerTest, RegisterAndUnregisterByNameSucceeds) {
    auto mockListener = std::make_unique<NiceMock<MockServiceUnitChangeListener>>();
    EXPECT_CALL(*mockListener, Die());

    EXPECT_CALL(mMockSdvComms, CreateServiceUnitChangeListenerByName(_, _))
            .WillOnce(Return(ByMove(std::move(mockListener))));

    constexpr ASDVGateway_UnitNameDiscoveryArgs_t kUnitName = {
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "MyUnit",
            .sdvVmName = "my-vm",
    };

    ASDVGateway_ServiceUnitChangeByNameListenerHandle* handle = nullptr;
    StatusWithErrorMsg status;

    auto callback = [](ASDVGateway_ServiceUnitChangeEventType,
                       const ASDVGateway_ServiceUnitDefinition*, void*) {};

    EXPECT_EQ(ASDVGateway_Client_registerListenerForServiceUnitChangeByName(mClient, &kUnitName,
                                                                            callback, nullptr,
                                                                            &handle, &status),
              ASDVGateway_StatusCode_OK);
    EXPECT_NE(handle, nullptr);

    EXPECT_EQ(ASDVGateway_Client_unregisterListenerForServiceUnitChangeByName(mClient, handle,
                                                                              &status),
              ASDVGateway_StatusCode_OK);
}

TEST_F(ServiceDiscoveryListenerTest, UnregisterByNamePreventsEnqueuedCallbacksFromFiring) {
    auto mockListener = std::make_unique<NiceMock<MockServiceUnitChangeListener>>();
    EXPECT_CALL(*mockListener, Die());

    ::sdv_comms::sd::ServiceUnitChangeListener::ListenerCallback capturedCallback;

    EXPECT_CALL(mMockSdvComms, CreateServiceUnitChangeListenerByName(_, _))
            .WillOnce(
                    DoAll(SaveArg<1>(&capturedCallback), Return(ByMove(std::move(mockListener)))));

    constexpr ASDVGateway_UnitNameDiscoveryArgs_t kUnitName = {
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "MyUnit",
            .sdvVmName = "my-vm",
    };

    struct CallbackData {
        std::mutex mutex;
        std::condition_variable cv;
        int eventCount = 0;
        bool firstCallbackEntered = false;
        bool unregisterDone = false;
        bool allTasksProcessed = false;
    } data;

    auto callback = [](ASDVGateway_ServiceUnitChangeEventType,
                       const ASDVGateway_ServiceUnitDefinition*, void* userData) {
        auto* dataPtr = static_cast<CallbackData*>(userData);
        {
            std::lock_guard<std::mutex> lock(dataPtr->mutex);
            dataPtr->eventCount++;
            dataPtr->firstCallbackEntered = true;
        }
        dataPtr->cv.notify_one();
        // Sleep to ensure Callback 1 is still in-progress when the main thread calls unregister.
        std::this_thread::sleep_for(std::chrono::seconds(1));
    };

    ASDVGateway_ServiceUnitChangeByNameListenerHandle* handle = nullptr;
    StatusWithErrorMsg status;

    EXPECT_EQ(ASDVGateway_Client_registerListenerForServiceUnitChangeByName(mClient, &kUnitName,
                                                                            callback, &data,
                                                                            &handle, &status),
              ASDVGateway_StatusCode_OK);
    ASSERT_NE(handle, nullptr);
    ASSERT_TRUE(capturedCallback);

    auto fqin = ::sdv_comms::id::ServiceFqin::Create("my-vm", "test.package.name", "TestBundle",
                                                     "default")
                        .value();
    auto serviceId = ::sdv_comms::id::ServiceIdentity::Create(42, fqin, {}).value();
    auto unitId = ::sdv_comms::id::UnitIdentifier::Create(serviceId, "MyUnit").value();
    auto sdkUnitType =
            ::sdv_comms::sd::UnitType::Create("test.package.name", "TestBundle", "MyUnitType")
                    .value();

    ::sdv_comms::sd::ServiceUnitDefinition dummyDef{
            .unit_identifier = unitId,
            .unit_type = sdkUnitType,
    };

    ::sdv_comms::sd::ServiceUnitChangeEvent regEvent{
            .event_type = ::sdv_comms::sd::ServiceUnitChangeEvent::Type::Registered,
            .unit_definition = dummyDef,
    };

    // Fire callback first time
    EXPECT_EQ(capturedCallback(regEvent), ::sdv::SdvStatusCode::kOk);

    // Enqueue an unrelated task to run after the first callback task.
    // This task will block the executor until the test thread finishes unregistering the listener.
    // We do this to avoid having both the NotificationExecutor thread (running the second callback
    // task) and the thread running unregister both blocking on the callback lock at the same time.
    // If that happened then it'll be nondeterministic which thread gets the lock after callback
    // 1 completes, and we'll get flaky test failures.
    auto executor = mClient->getNotificationExecutor();
    executor->enqueue([&]() {
        std::unique_lock<std::mutex> lock(data.mutex);
        data.cv.wait(lock, [&]() { return data.unregisterDone; });
    });

    // Fire callback second time (gets enqueued after the unrelated task)
    EXPECT_EQ(capturedCallback(regEvent), ::sdv::SdvStatusCode::kOk);

    // Enqueue a final synchronization task that will run after Callback 2 completes.
    executor->enqueue([&]() {
        std::lock_guard<std::mutex> lock(data.mutex);
        data.allTasksProcessed = true;
        data.cv.notify_one();
    });

    // Wait until the first callback has been entered on the executor thread
    {
        std::unique_lock<std::mutex> lock(data.mutex);
        data.cv.wait(lock, [&]() { return data.firstCallbackEntered; });
    }

    // Synchronously unregister handle while first callback is in progress.
    // This will block until the first callback completes, and disable the second callback.
    EXPECT_EQ(ASDVGateway_Client_unregisterListenerForServiceUnitChangeByName(mClient, handle,
                                                                              &status),
              ASDVGateway_StatusCode_OK);

    // Unblock the unrelated task so the executor can proceed to the second callback task.
    {
        std::lock_guard<std::mutex> lock(data.mutex);
        data.unregisterDone = true;
    }
    data.cv.notify_one();

    // Wait for the executor to finish processing the task that was scheduled for callback
    // 2 (which shouldn't actually run the callback) and also our synchronization task.
    {
        std::unique_lock<std::mutex> lock(data.mutex);
        data.cv.wait(lock, [&]() { return data.allTasksProcessed; });
    }

    // Verify that the second callback did NOT execute (eventCount remains 1).
    {
        std::lock_guard<std::mutex> lock(data.mutex);
        EXPECT_EQ(data.eventCount, 1);
    }
}

TEST_F(ServiceDiscoveryListenerTest, RegisterByNameNullArgs) {
    constexpr ASDVGateway_UnitNameDiscoveryArgs_t kUnitName = {
            .packageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .serviceUnitName = "MyUnit",
            .sdvVmName = "my-vm",
    };
    ASDVGateway_ServiceUnitChangeByNameListenerHandle* handle = nullptr;
    StatusWithErrorMsg status;
    auto callback = [](ASDVGateway_ServiceUnitChangeEventType,
                       const ASDVGateway_ServiceUnitDefinition*, void*) {};

    EXPECT_EQ(ASDVGateway_Client_registerListenerForServiceUnitChangeByName(nullptr, &kUnitName,
                                                                            callback, nullptr,
                                                                            &handle, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);

    EXPECT_EQ(ASDVGateway_Client_registerListenerForServiceUnitChangeByName(mClient, nullptr,
                                                                            callback, nullptr,
                                                                            &handle, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);

    EXPECT_EQ(ASDVGateway_Client_registerListenerForServiceUnitChangeByName(mClient, &kUnitName,
                                                                            nullptr, nullptr,
                                                                            &handle, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);

    EXPECT_EQ(ASDVGateway_Client_registerListenerForServiceUnitChangeByName(mClient, &kUnitName,
                                                                            callback, nullptr,
                                                                            nullptr, &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(ServiceDiscoveryListenerTest, UnregisterNullHandleFails) {
    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_unregisterListenerForServiceUnitChangeByType(mClient, nullptr,
                                                                              &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);

    EXPECT_EQ(ASDVGateway_Client_unregisterListenerForServiceUnitChangeByName(mClient, nullptr,
                                                                              &status),
              ASDVGateway_StatusCode_INVALID_ARGUMENT);
}

TEST_F(ServiceDiscoveryListenerTest, UnregisterFromWithinCallbackSucceedsWithoutDeadlock) {
    auto mockListener = std::make_unique<NiceMock<MockServiceUnitChangeListener>>();
    EXPECT_CALL(*mockListener, Die());

    ::sdv_comms::sd::ServiceUnitChangeListener::ListenerCallback capturedCallback;

    EXPECT_CALL(mMockSdvComms, CreateServiceUnitChangeListenerByType(_, _))
            .WillOnce(
                    DoAll(SaveArg<1>(&capturedCallback), Return(ByMove(std::move(mockListener)))));

    constexpr ASDVGateway_UnitType_t kUnitType = {
            .sdvPackageName = "test.package.name",
            .serviceBundleName = "TestBundle",
            .unitTypeName = "MyUnitType",
    };

    ASDVGateway_ServiceUnitChangeByTypeListenerHandle* handle = nullptr;

    struct CallbackData {
        ASDVGateway_Client* client;
        ASDVGateway_ServiceUnitChangeByTypeListenerHandle** handlePtr;
        std::mutex mutex;
        std::condition_variable cv;
        bool completed = false;
        ASDVGateway_StatusCode_t unregisterStatus = ASDVGateway_StatusCode_UNKNOWN;
    } data = {
            .client = mClient,
            .handlePtr = &handle,
    };

    auto callback = [](ASDVGateway_ServiceUnitChangeEventType,
                       const ASDVGateway_ServiceUnitDefinition*, void* userData) {
        auto* dataPtr = static_cast<CallbackData*>(userData);
        StatusWithErrorMsg status;
        dataPtr->unregisterStatus = ASDVGateway_Client_unregisterListenerForServiceUnitChangeByType(
                dataPtr->client, *(dataPtr->handlePtr), &status);

        std::lock_guard<std::mutex> lock(dataPtr->mutex);
        dataPtr->completed = true;
        dataPtr->cv.notify_one();
    };

    StatusWithErrorMsg status;
    EXPECT_EQ(ASDVGateway_Client_registerListenerForServiceUnitChangeByType(mClient, &kUnitType,
                                                                            callback, &data,
                                                                            &handle, &status),
              ASDVGateway_StatusCode_OK);
    ASSERT_NE(handle, nullptr);
    ASSERT_TRUE(capturedCallback);

    auto fqin = ::sdv_comms::id::ServiceFqin::Create("my-vm", "test.package.name", "TestBundle",
                                                     "default")
                        .value();
    auto serviceId = ::sdv_comms::id::ServiceIdentity::Create(42, fqin, {}).value();
    auto unitId = ::sdv_comms::id::UnitIdentifier::Create(serviceId, "MyUnit").value();
    auto sdkUnitType =
            ::sdv_comms::sd::UnitType::Create("test.package.name", "TestBundle", "MyUnitType")
                    .value();

    ::sdv_comms::sd::ServiceUnitDefinition dummyDef{
            .unit_identifier = unitId,
            .unit_type = sdkUnitType,
    };

    ::sdv_comms::sd::ServiceUnitChangeEvent regEvent{
            .event_type = ::sdv_comms::sd::ServiceUnitChangeEvent::Type::Registered,
            .unit_definition = dummyDef,
    };

    EXPECT_EQ(capturedCallback(regEvent), ::sdv::SdvStatusCode::kOk);

    {
        std::unique_lock<std::mutex> lock(data.mutex);
        data.cv.wait(lock, [&]() { return data.completed; });
    }

    EXPECT_EQ(data.unregisterStatus, ASDVGateway_StatusCode_OK);
}

}  // namespace android::sdv::gateway::client::test
