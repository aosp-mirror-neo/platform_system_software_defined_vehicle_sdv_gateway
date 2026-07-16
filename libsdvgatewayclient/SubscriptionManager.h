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

#include "NotificationExecutor.h"
#include "libsdvgatewayclient.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <unordered_map>

#include <sdv/sdv_comms.hpp>

namespace android::sdv::gateway::client {

class SubscriptionManager {
public:
    SubscriptionManager(sdv_comms::SdvComms& sdvComms, std::atomic<int32_t>& publicationIdSeq,
                        std::shared_ptr<NotificationExecutor> notificationExecutor);
    ~SubscriptionManager();

    // Prevent copying and moving
    SubscriptionManager(const SubscriptionManager&) = delete;
    SubscriptionManager& operator=(const SubscriptionManager&) = delete;
    SubscriptionManager(SubscriptionManager&&) = delete;
    SubscriptionManager& operator=(SubscriptionManager&&) = delete;

    ASDVGateway_StatusCode_t subscribeToPublicationByName(
            const ASDVGateway_SubscribeToPublicationByNameParams_t& subscribeParams,
            const ASDVGateway_Subscriber_Options_t* options,
            ASDVGateway_SubscriptionNotificationCallback notificationCallback,
            void* notificationCallbackUserData,
            ASDVGateway_PublicationMetadata_t& outPublicationMetadata,
            ASDVGateway_Status_t* outStatus);

    ASDVGateway_StatusCode_t unsubscribeFromPublication(int32_t publicationId,
                                                        ASDVGateway_Status_t* outStatus);

    ASDVGateway_StatusCode_t setNotificationCallbackForPublicationId(
            int32_t publicationId,
            ASDVGateway_SubscriptionNotificationCallback notificationCallback,
            void* notificationCallbackUserData, ASDVGateway_Status_t* outStatus);

    ASDVGateway_StatusCode_t availableToRead(int32_t srcPublicationId, uint32_t* outAvailableToRead,
                                             ASDVGateway_Status_t* outStatus);

    ASDVGateway_StatusCode_t readMessages(int32_t srcPublicationId, uint8_t* destMessagesBuffer,
                                          uint32_t destMessagesBufferMaxSize, bool readLatest,
                                          uint32_t* outActualMessageCount,
                                          ASDVGateway_Status_t* outStatus);

private:
    struct SubscriptionEntry {
        std::unique_ptr<sdv_comms::dt::Subscriber> subscriber;
        uint32_t messageSizeBytes = 0;
        ASDVGateway_SubscriptionNotificationData_t notificationData;
        // We use recursive_mutex to avoid self-deadlock if an application tries to modify
        // a subscription callback from within a callback execution.
        std::recursive_mutex callbackLock;
        ASDVGateway_SubscriptionNotificationCallback callback = nullptr;
        void* callbackUserData = nullptr;
        uint32_t minIntervalMs = 0;
    };

    sdv_comms::SdvComms& mSdvComms;
    std::atomic<int32_t>& mPublicationIdSeq;
    std::shared_ptr<NotificationExecutor> mNotificationExecutor;

    std::shared_mutex mSubscriptionsLock;
    std::unordered_map<int32_t, std::shared_ptr<SubscriptionEntry>> mSubscriptions;
};

}  // namespace android::sdv::gateway::client
