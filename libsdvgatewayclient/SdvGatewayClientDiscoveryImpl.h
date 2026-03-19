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

#include "SdvGatewayClientImpl.h"
#include "libsdvgatewayclient.h"

#include <aidl/google/sdv/service_discovery/discovery/BnServiceUnitChangeListener.h>
#include <aidl/google/sdv/service_discovery/discovery/BnServiceUnitFetchListener.h>
#include <aidl/google/sdv/service_discovery/discovery/IServiceDiscoveryAgent.h>
#include <aidl/google/sdv/service_discovery/discovery/UnitNameParameters.h>

#include <atomic>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <tuple>

extern "C" {

// Private implementation of the opaque handle of the public interface.
struct ASDVGateway_ServiceUnitDefinition {
    aidl::google::sdv::service_discovery::discovery::ServiceUnitDefinition
            aidlServiceUnitDefinition;
};

// Private implementation of the opaque handle of the public interface.
struct ASDVGateway_ServiceUnitChangeByTypeListenerHandle {
    std::shared_ptr<aidl::google::sdv::service_discovery::discovery::IServiceUnitChangeListener>
            listener;
    aidl::google::sdv::service_discovery::common::UnitType unitType;
};

// Private implementation of the opaque handle of the public interface.
struct ASDVGateway_ServiceUnitChangeByNameListenerHandle {
    std::shared_ptr<aidl::google::sdv::service_discovery::discovery::IServiceUnitChangeListener>
            listener;
    aidl::google::sdv::service_discovery::discovery::UnitNameParameters unitNameParams;
};
}

namespace android::sdv::gateway::client {

// EventDispatcher creates a thread and allows the processing of events to be dispatched to that
// thread.
template <typename TEvent>
class EventDispatcher {
public:
    // Handler called in the dispatcher thread to handle events.
    using EventHandler = std::function<void(const TEvent& event)>;

    EventDispatcher(EventHandler eventHandler) : mIsStopped(false), mEventHandler(eventHandler) {
        mDispatcher = std::thread([this]() { dispatchNotifications(); });
    }

    ~EventDispatcher() {
        stop();
        if (mDispatcher.joinable()) {
            mDispatcher.join();
        }
    }

    void enqueue(const TEvent& event) {
        std::lock_guard guard(mQueueMutex);
        if (!mIsStopped) {
            mQueue.push_back(event);
            mDispatchWakeupCondition.notify_all();
        }
    }

    void stop() {
        std::lock_guard guard(mQueueMutex);
        if (!mIsStopped) {
            mIsStopped = true;
            mDispatchWakeupCondition.notify_all();
        }
    }

private:
    void dispatchNotifications() {
        while (true) {
            TEvent event;
            {
                std::unique_lock lk(mQueueMutex);
                mDispatchWakeupCondition.wait(lk, [this] { return mIsStopped || !mQueue.empty(); });
                if (mIsStopped) {
                    break;
                }
                event = mQueue.front();
                mQueue.pop_front();
            }

            mEventHandler(event);
        }
    }

    std::thread mDispatcher;
    std::condition_variable mDispatchWakeupCondition;
    std::mutex mQueueMutex;
    std::deque<TEvent> mQueue;
    bool mIsStopped;
    EventHandler mEventHandler;
};

using ServiceUnitChangeEvent =
        std::tuple<ASDVGateway_ServiceUnitChangeEventType,
                   aidl::google::sdv::service_discovery::discovery::ServiceUnitDefinition,
                   ASDVGateway_ServiceUnitChangeListenerCallback, void*,
                   std::shared_ptr<std::atomic<bool>>>;

using ServiceUnitChangeEventDispatcher = EventDispatcher<ServiceUnitChangeEvent>;

// Aidl listener implementation for service unit changes.
class ServiceUnitChangeListenerImpl :
      public aidl::google::sdv::service_discovery::discovery::BnServiceUnitChangeListener {
public:
    ServiceUnitChangeListenerImpl(std::shared_ptr<ServiceUnitChangeEventDispatcher> eventDispatcher,
                                  ASDVGateway_ServiceUnitChangeListenerCallback listenerCallback,
                                  void* userData);
    ~ServiceUnitChangeListenerImpl() = default;

    ndk::ScopedAStatus onServiceUnitRegistered(
            const aidl::google::sdv::service_discovery::discovery::ServiceUnitDefinition&
                    definition) override;
    ndk::ScopedAStatus onServiceUnitUnregistered(
            const aidl::google::sdv::service_discovery::discovery::ServiceUnitDefinition&
                    definition) override;
    ndk::ScopedAStatus onServiceUnitChanged(
            const aidl::google::sdv::service_discovery::discovery::ServiceUnitDefinition&
                    definition) override;
    void unregister();

private:
    std::shared_ptr<ServiceUnitChangeEventDispatcher> mEventDispatcher;
    ASDVGateway_ServiceUnitChangeListenerCallback mListenerCallback;
    void* mUserData;
    std::shared_ptr<std::atomic<bool>> mIsListenerCallbackRegistered;
};

// Aidl listener implementation for querying service units.
class ServiceUnitFetchListenerImpl :
      public aidl::google::sdv::service_discovery::discovery::BnServiceUnitFetchListener {
public:
    ServiceUnitFetchListenerImpl(ASDVGateway_FetchServiceUnitsCallback callback, void* userData);
    ~ServiceUnitFetchListenerImpl() = default;

    ndk::ScopedAStatus onServiceUnitFound(
            const std::vector<
                    aidl::google::sdv::service_discovery::discovery::ServiceUnitDefinition>&
                    definitions) override;

private:
    ASDVGateway_FetchServiceUnitsCallback mCallback;
    void* mUserData;
};

// Class that implements the service discovery business logic of the SDV Gateway Client on IVI.
class SdvGatewayClientDiscoveryImpl {
public:
    SdvGatewayClientDiscoveryImpl(SdvGatewayClientImpl* client);

    ASDVGateway_StatusCode_t getServiceUnitIdentifier(
            const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
            ASDVGateway_ServiceUnitIdentifier_t* outServiceUnitIdentifier,
            ASDVGateway_Status_t* outStatus);

    ASDVGateway_StatusCode_t getUnitType(
            const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
            ASDVGateway_UnitType_t* outUnitType, ASDVGateway_Status_t* outStatus);

    bool hasServerUnitMetadata(const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition);
    bool hasPublisherUnitMetadata(const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition);

    ASDVGateway_StatusCode_t getValueHolderSizeBytes(
            const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
            uint32_t* outValueHolderSize, ASDVGateway_Status_t* outStatus);

    ASDVGateway_StatusCode_t getValueHolderBuffer(
            const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
            uint32_t maxValueHolderBufferSize, uint8_t* outValueHolder,
            ASDVGateway_Status_t* outStatus);

    ASDVGateway_StatusCode_t getServerUnitMetadata(
            const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
            ASDVGateway_ServerUnitMetadata_t* outServerUnitMetadata,
            ASDVGateway_Status_t* outStatus);

    ASDVGateway_StatusCode_t getPublisherUnitMetadata(
            const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
            ASDVGateway_PublisherUnitMetadata_t* outPublisherUnitMetadata,
            ASDVGateway_Status_t* outStatus);

    ASDVGateway_StatusCode_t getPublisherUnitMetadataV2(
            const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
            ASDVGateway_PublisherUnitMetadataV2_t* outPublisherUnitMetadata,
            ASDVGateway_Status_t* outStatus);

    ASDVGateway_StatusCode_t fetchServiceUnitsByType(const ASDVGateway_UnitType_t* unitType,
                                                     ASDVGateway_FetchServiceUnitsCallback callback,
                                                     void* userData,
                                                     ASDVGateway_Status_t* outStatus);

    ASDVGateway_StatusCode_t fetchServiceUnitsByName(
            const ASDVGateway_UnitNameDiscoveryArgs_t* unitNameDiscoveryArgs,
            ASDVGateway_FetchServiceUnitsCallback callback, void* userData,
            ASDVGateway_Status_t* outStatus);

    ASDVGateway_StatusCode_t registerListenerForServiceUnitChangeByType(
            const ASDVGateway_UnitType_t* unitType,
            ASDVGateway_ServiceUnitChangeListenerCallback listenerCallback, void* userData,
            ASDVGateway_ServiceUnitChangeByTypeListenerHandle** outListenerHandle,
            ASDVGateway_Status_t* outStatus);

    ASDVGateway_StatusCode_t unregisterListenerForServiceUnitChangeByType(
            ASDVGateway_ServiceUnitChangeByTypeListenerHandle* listenerHandle,
            ASDVGateway_Status_t* outStatus);

    ASDVGateway_StatusCode_t registerListenerForServiceUnitChangeByName(
            const ASDVGateway_UnitNameDiscoveryArgs_t* unitNameDiscoveryArgs,
            ASDVGateway_ServiceUnitChangeListenerCallback listenerCallback, void* userData,
            ASDVGateway_ServiceUnitChangeByNameListenerHandle** outListenerHandle,
            ASDVGateway_Status_t* outStatus);

    ASDVGateway_StatusCode_t unregisterListenerForServiceUnitChangeByName(
            ASDVGateway_ServiceUnitChangeByNameListenerHandle* listenerHandle,
            ASDVGateway_Status_t* outStatus);

private:
    SdvGatewayClientImpl* mClient;
    std::shared_ptr<ServiceUnitChangeEventDispatcher> mServiceUnitChangeEventDispatcher;
};

}  // namespace android::sdv::gateway::client
