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

#include "SubscriptionManager.h"

#include "Conversion.h"
#include "SdvGatewayClientSdkImpl.h"

#include <android-base/logging.h>

#include <algorithm>
#include <cstring>
#include <vector>

#include <sdv/sd_registration.hpp>

namespace {
template <size_t N>
bool isNullTerminated(const char (&arr)[N]) {
    return std::memchr(arr, '\0', N) != nullptr;
}
}  // namespace

namespace android::sdv::gateway::client {

namespace sd = sdv_comms::sd;
namespace id = sdv_comms::id;
namespace dt = sdv_comms::dt;

struct SubscriptionManager::SubscriptionEntry {
    std::unique_ptr<sdv_comms::dt::Subscriber> subscriber;
    uint32_t messageSizeBytes = 0;
    ASDVGateway_SubscriptionNotificationData_t notificationData = {};
    // We use recursive_mutex to avoid self-deadlock if an application tries to modify
    // a subscription callback from within a callback execution.
    std::recursive_mutex callbackLock;
    ASDVGateway_SubscriptionNotificationCallback callback = nullptr;
    void* callbackUserData = nullptr;
    uint32_t minIntervalMs = 0;
    std::atomic<bool> hasPendingDataAvailable = false;
    std::atomic<bool> hasPendingPubDestroyed = false;
};

SubscriptionManager::SubscriptionManager(
        sdv_comms::SdvComms& sdvComms, std::atomic<int32_t>& publicationIdSeq,
        std::shared_ptr<NotificationExecutor> notificationExecutor) :
      mSdvComms(sdvComms),
      mPublicationIdSeq(publicationIdSeq),
      mNotificationExecutor(std::move(notificationExecutor)) {}

SubscriptionManager::~SubscriptionManager() {
    // Disable all callbacks so that no subscription notification callbacks are fired
    // after the SubscriptionManager is destroyed, and it's safe for the application
    // to destroy any userData that might have been referenced by those callbacks.
    //
    // Simply clearing mSubscriptions here might not work because it's not guaranteed to
    // immediately destroy all the SubscriptionEntrys due to shared_ptr management.

    // Move subscriptions out of member and release lock before iterating over and locking
    // individual subscription entries to avoid possible deadlock.
    std::unique_lock<std::shared_mutex> guard(mSubscriptionsLock);
    auto subscriptions = std::exchange(mSubscriptions, {});
    guard.unlock();

    for (auto& [pubId, subEntry] : subscriptions) {
        std::unique_lock<std::recursive_mutex> guard(subEntry->callbackLock);
        if (subEntry->callback) {
            auto status = subEntry->subscriber->ClearNotificationHandler();
            if (!status.isOk()) {
                LOG(ERROR) << "Error clearing subscription notification handler on shutdown: "
                           << status;
            }
            subEntry->callback = nullptr;
            subEntry->callbackUserData = nullptr;
        }
    }
}

ASDVGateway_StatusCode_t SubscriptionManager::subscribeToPublicationByName(
        const ASDVGateway_SubscribeToPublicationByNameParams_t& subscribeParams,
        const ASDVGateway_Subscriber_Options_t* options,
        ASDVGateway_SubscriptionNotificationCallback notificationCallback,
        void* notificationCallbackUserData,
        ASDVGateway_PublicationMetadata_t& outPublicationMetadata,
        ASDVGateway_Status_t* outStatus) {
    auto undaResult = sd::UnitNameDiscoveryArgs::Create(subscribeParams.packageName,
                                                        subscribeParams.serviceBundleName,
                                                        subscribeParams.serviceUnitName,
                                                        subscribeParams.sdvVmName);
    if (!undaResult.has_value()) {
        return fillStatusIfFirstError(undaResult.error(), outStatus);
    }

    auto listResult = mSdvComms.ListUnitsByName(undaResult.value());
    if (!listResult.has_value()) {
        return fillStatusIfFirstError(listResult.error(), outStatus);
    }

    const auto& units = listResult.value();
    if (units.empty()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_NOT_FOUND,
                                      "Publication unit not found", outStatus);
    }
    if (units.size() > 1) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Multiple services found for " +
                                              std::string(subscribeParams.serviceUnitName),
                                      outStatus);
    }
    // Get the only matching unit
    const auto& unitDef = units[0];

    dt::Subscriber::CreateOptions sdkOptions;
    if (options != nullptr) {
        sdkOptions.fetch_last_message =
                (options->flags & ASDVGATEWAY_SUBSCRIBER_OPTIONS_FLAG_FETCHLASTMESSAGE) != 0;
    }

    auto createResult = mSdvComms.CreateSubscriber(unitDef.unit_identifier, sdkOptions);
    if (!createResult.has_value()) {
        return fillStatusIfFirstError(createResult.error(), outStatus);
    }

    if (!createResult.value()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL, "Failed to get subscriber",
                                      outStatus);
    }

    auto subscriber = std::move(createResult.value());
    auto sdkMetadata = subscriber->GetMetadata();
    if (sdkMetadata.GetMessageSize() == 0) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Message size in publisher metadata is 0", outStatus);
    }
    outPublicationMetadata.messageSizeBytes = sdkMetadata.GetMessageSize();
    outPublicationMetadata.messageCount = sdkMetadata.GetMessageCount();

    int32_t id = ++mPublicationIdSeq;
    outPublicationMetadata.publicationId = id;

    auto entry = std::make_shared<SubscriptionEntry>();
    entry->subscriber = std::move(subscriber);
    entry->messageSizeBytes = sdkMetadata.GetMessageSize();
    entry->notificationData = {
            .notificationType = ASDVGateway_SubscriptionNotificationType_DataAvailable,
            .publication =
                    {
                            .publicationId = id,
                            .messageSizeBytes = sdkMetadata.GetMessageSize(),
                            .messageCount = sdkMetadata.GetMessageCount(),
                    },
    };
    entry->minIntervalMs = (options != nullptr) ? options->minIntervalMs : 0;

    {
        std::unique_lock<std::shared_mutex> guard(mSubscriptionsLock);
        mSubscriptions.emplace(id, entry);
    }

    if (notificationCallback != nullptr) {
        auto status =
                setNotificationCallbackForPublicationId(id, notificationCallback,
                                                        notificationCallbackUserData, outStatus);
        if (status != ASDVGateway_StatusCode_OK) {
            std::unique_lock<std::shared_mutex> guard(mSubscriptionsLock);
            mSubscriptions.erase(id);
            return status;
        }
    }

    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t SubscriptionManager::unsubscribeFromPublication(
        int32_t publicationId, ASDVGateway_Status_t* outStatus) {
    std::unique_lock<std::shared_mutex> subsGuard(mSubscriptionsLock);
    auto node = mSubscriptions.extract(publicationId);
    subsGuard.unlock();

    if (node.empty()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_NOT_FOUND,
                                      "Unknown publication id: " + std::to_string(publicationId),
                                      outStatus);
    }
    auto& subEntry = node.mapped();

    // We clear the callback to ensure that after this function returns no further events will
    // be delivered for the subscription.
    std::unique_lock<std::recursive_mutex> callbackGuard(subEntry->callbackLock);
    if (subEntry->callback) {
        auto status = subEntry->subscriber->ClearNotificationHandler();
        if (!status.isOk()) {
            LOG(ERROR) << "Error clearing notification handler on unsubscribe: " << status;
        }
        subEntry->callback = nullptr;
        subEntry->callbackUserData = nullptr;
    }

    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t SubscriptionManager::setNotificationCallbackForPublicationId(
        int32_t publicationId, ASDVGateway_SubscriptionNotificationCallback notificationCallback,
        void* notificationCallbackUserData, ASDVGateway_Status_t* outStatus) {
    std::shared_lock<std::shared_mutex> subsGuard(mSubscriptionsLock);
    auto it = mSubscriptions.find(publicationId);
    if (it == mSubscriptions.end()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_NOT_FOUND,
                                      "Unknown publication id: " + std::to_string(publicationId),
                                      outStatus);
    }
    std::shared_ptr<SubscriptionEntry> subEntry = it->second;
    subsGuard.unlock();

    std::unique_lock<std::recursive_mutex> callbackGuard(subEntry->callbackLock);

    if (notificationCallback == nullptr) {
        if (subEntry->callback) {
            auto status = subEntry->subscriber->ClearNotificationHandler();
            if (!status.isOk()) {
                return fillStatusIfFirstError(status, outStatus);
            }
            subEntry->callback = nullptr;
            subEntry->callbackUserData = nullptr;
        }
        return ASDVGateway_StatusCode_OK;
    }

    // Only need to SetNotificationHandler with the SDK when there wasn't an existing callback.
    // We do this rather than calling SetNotificationHandler every time because otherwise we'd
    // get a callback invocation with std::nullopt when the callback was dropped, which we wouldn't
    // be able to distinguish from a callback drop due to publication destruction.
    if (!subEntry->callback) {
        std::weak_ptr<SubscriptionEntry> subEntryWeak(subEntry);
        auto executor = mNotificationExecutor;
        auto status = subEntry->subscriber->SetNotificationHandler(
                [executor, subEntryWeak](std::optional<dt::Subscriber::NotificationType> type) {
                    auto subEntry = subEntryWeak.lock();
                    if (!subEntry) {
                        return ::sdv::SdvStatusCode::kOk;
                    }

                    // Atomically set the event flag and check whether it was already set.
                    //
                    // An exception for a publication always means that it has been destroyed.  The
                    // C-API implementation simply drops the registered callback when it receives an
                    // exception (without firing the callback with an exception event), but dropping
                    // the callback results in us getting std::nullopt here.
                    bool hasPendingTask = type.has_value()
                            ? subEntry->hasPendingDataAvailable.exchange(true)
                            : subEntry->hasPendingPubDestroyed.exchange(true);

                    // If the flag was already true then we definitely already have an unstarted
                    // task enqueued in the executor and don't need to enqueue another.
                    //
                    // If the flag was false then there might still be a task enqueued for another
                    // notification type, and the task we'll enqueue here will be redundant since
                    // the already-enqueued task will process both events.  We can't avoid this by
                    // checking both flags here as we'd risk dropped tasks due to a race between two
                    // simultaneous events of different types setting different flags.
                    //
                    // But redundant tasks are a resource cost not a functional error, and in any
                    // case they should be rare since pub destroyed messages are rare.
                    if (hasPendingTask) {
                        return ::sdv::SdvStatusCode::kOk;
                    }

                    executor->enqueue([subEntryWeak]() {
                        auto subEntry = subEntryWeak.lock();
                        if (!subEntry) {
                            return;
                        }

                        // Check and clear the flags first.  This means we'll get redundant enqueues
                        // when an event arrives after the flag is cleared but before the callback
                        // runs.  But if we cleared them after running callbacks we'd risk dropped
                        // events.
                        //
                        // Doing this before any possible early returns also ensures we don't leave
                        // them in a stuck `true` state and never enqueue another task.
                        bool sendDataAvailable = subEntry->hasPendingDataAvailable.exchange(false);
                        bool sendPubDestroyed = subEntry->hasPendingPubDestroyed.exchange(false);

                        // This was a redundant task so there's nothing to do.
                        if (!sendDataAvailable && !sendPubDestroyed) {
                            return;
                        }

                        // NOTE: We hold the entry lock while firing the callback; if we didn't,
                        // then we couldn't guarantee that no further notifications would be sent to
                        // it after a call to setNotificationCallbackForPublicationId to clear or
                        // replace it returns.  This would make it very hard to avoid a race between
                        // a callback invocation that was already scheduled at the time the callback
                        // was cleared and the client code's (likely) destruction of the userdata.
                        //
                        // We use std::recursive_mutex for callbackLock so that modifying or
                        // clearing the callback for a subscription within the callback itself does
                        // not self-deadlock.
                        std::unique_lock<std::recursive_mutex> callbackGuard(
                                subEntry->callbackLock);
                        if (subEntry->callback == nullptr) {
                            return;
                        }

                        // We send data available first since pub destroyed should always be the
                        // final event for a subscription.

                        if (sendDataAvailable) {
                            subEntry->notificationData.notificationType =
                                    ASDVGateway_SubscriptionNotificationType_DataAvailable;
                            subEntry->callback(&subEntry->notificationData,
                                               subEntry->callbackUserData);
                            // Re-check the callback pointer since it could have been cleared from
                            // within the invocation.
                            if (subEntry->callback == nullptr) {
                                return;
                            }
                        }

                        if (sendPubDestroyed) {
                            subEntry->notificationData.notificationType =
                                    ASDVGateway_SubscriptionNotificationType_PublicationDestroyed;
                            subEntry->callback(&subEntry->notificationData,
                                               subEntry->callbackUserData);
                        }
                    });
                    return ::sdv::SdvStatusCode::kOk;
                },
                subEntry->minIntervalMs);
        if (!status.isOk()) {
            return fillStatusIfFirstError(status, outStatus);
        }
    }
    subEntry->callback = notificationCallback;
    subEntry->callbackUserData = notificationCallbackUserData;

    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t SubscriptionManager::availableToRead(int32_t srcPublicationId,
                                                              uint32_t* outAvailableToRead,
                                                              ASDVGateway_Status_t* outStatus) {
    *outAvailableToRead = 0;

    std::shared_lock<std::shared_mutex> guard(mSubscriptionsLock);
    auto it = mSubscriptions.find(srcPublicationId);
    if (it == mSubscriptions.end()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_NOT_FOUND,
                                      "Unknown publication id: " + std::to_string(srcPublicationId),
                                      outStatus);
    }

    auto result = it->second->subscriber->AvailableToRead();
    if (!result.has_value()) {
        return fillStatusIfFirstError(result.error(), outStatus);
    }

    *outAvailableToRead = result.value();
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t SubscriptionManager::readMessages(
        int32_t srcPublicationId, uint8_t* destMessagesBuffer, uint32_t destMessagesBufferMaxSize,
        bool readLatest, uint32_t* outActualMessageCount, ASDVGateway_Status_t* outStatus) {
    if (outActualMessageCount == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outActualMessageCount is null", outStatus);
    }
    *outActualMessageCount = 0;

    if (destMessagesBuffer == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "destMessagesBuffer is null", outStatus);
    }

    std::shared_lock<std::shared_mutex> guard(mSubscriptionsLock);
    auto it = mSubscriptions.find(srcPublicationId);
    if (it == mSubscriptions.end()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_NOT_FOUND,
                                      "Unknown publication id: " + std::to_string(srcPublicationId),
                                      outStatus);
    }

    auto& entry = it->second;
    uint32_t desiredMessageCount = destMessagesBufferMaxSize / entry->messageSizeBytes;
    if (desiredMessageCount == 0) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "Destination buffer size too small to fit one message",
                                      outStatus);
    }

    auto availableResult = entry->subscriber->AvailableToRead();
    if (!availableResult.has_value()) {
        return fillStatusIfFirstError(availableResult.error(), outStatus);
    }

    uint32_t availableMessageCount = availableResult.value();
    if (availableMessageCount == 0) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_UNAVAILABLE,
                                      "no messages available for read", outStatus);
    }

    if (readLatest && availableMessageCount > desiredMessageCount) {
        // Skip the oldest messages
        // TODO(b/534411666): Replace this throwaway reads with a call to ASDV_SkipMessages (or
        // the appropriate SDK wrapper method) when available.

        // Do multiple reads in a loop to avoid heap allocation on the read hot path.
        uint32_t skipCount = availableMessageCount - desiredMessageCount;
        while (skipCount > 0) {
            auto toSkip = std::min(skipCount, desiredMessageCount);
            auto skipResult = entry->subscriber->ReadMessages(destMessagesBuffer,
                                                              toSkip * entry->messageSizeBytes);
            if (!skipResult.has_value()) {
                return fillStatusIfFirstError(skipResult.error(), outStatus);
            }
            skipCount -= skipResult.value();
        }
    }

    uint32_t actualMessageCount = std::min(desiredMessageCount, availableMessageCount);
    auto readResult = entry->subscriber->ReadMessages(destMessagesBuffer,
                                                      actualMessageCount * entry->messageSizeBytes);
    if (!readResult.has_value()) {
        return fillStatusIfFirstError(readResult.error(), outStatus);
    }

    *outActualMessageCount = readResult.value();
    return ASDVGateway_StatusCode_OK;
}

}  // namespace android::sdv::gateway::client

// libsdvgatewayclient ASDVGateway_Client_ subscription function implementations

ASDVGateway_StatusCode_t ASDVGateway_Client_subscribeToPublicationByName(
        const ASDVGateway_Client* client,
        const ASDVGateway_SubscribeToPublicationByNameParams_t* subscribeParams,
        const ASDVGateway_Subscriber_Options_t* options,
        ASDVGateway_SubscriptionNotificationCallback notificationCallback,
        void* notificationCallbackUserData,
        ASDVGateway_PublicationMetadata_t* outPublicationMetadata,
        ASDVGateway_Status_t* outStatus) {
    android::sdv::gateway::client::fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return android::sdv::gateway::client::
                fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                       outStatus);
    }

    if (!client->isInitialized()) {
        return android::sdv::gateway::client::
                fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                       "Cannot subscribe before initComms", outStatus);
    }

    if (subscribeParams == nullptr) {
        return android::sdv::gateway::client::
                fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                       "subscribeParams is null", outStatus);
    }

    if (!isNullTerminated(subscribeParams->sdvVmName) ||
        !isNullTerminated(subscribeParams->packageName) ||
        !isNullTerminated(subscribeParams->serviceBundleName) ||
        !isNullTerminated(subscribeParams->serviceUnitName)) {
        return android::sdv::gateway::client::
                fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                       "subscribeParams fields must be null-terminated", outStatus);
    }

    if (outPublicationMetadata == nullptr) {
        return android::sdv::gateway::client::
                fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                       "outPublicationMetadata is null", outStatus);
    }

    return client->getSubMgr()->subscribeToPublicationByName(*subscribeParams, options,
                                                             notificationCallback,
                                                             notificationCallbackUserData,
                                                             *outPublicationMetadata, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_setNotificationCallbackForPublicationId(
        const ASDVGateway_Client* client, const int32_t publicationId,
        ASDVGateway_SubscriptionNotificationCallback notificationCallback,
        void* notificationCallbackUserData, ASDVGateway_Status_t* outStatus) {
    android::sdv::gateway::client::fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return android::sdv::gateway::client::
                fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                       outStatus);
    }

    if (!client->isInitialized()) {
        return android::sdv::gateway::client::
                fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                       "Cannot set notification callback before initComms",
                                       outStatus);
    }

    return client->getSubMgr()
            ->setNotificationCallbackForPublicationId(publicationId, notificationCallback,
                                                      notificationCallbackUserData, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_unsubscribeFromPublication(
        const ASDVGateway_Client* client, int32_t publicationId, ASDVGateway_Status_t* outStatus) {
    android::sdv::gateway::client::fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return android::sdv::gateway::client::
                fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                       outStatus);
    }

    if (!client->isInitialized()) {
        return android::sdv::gateway::client::
                fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                       "Cannot unsubscribe before initComms", outStatus);
    }

    return client->getSubMgr()->unsubscribeFromPublication(publicationId, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_availableToRead(ASDVGateway_Client* client,
                                                            int32_t srcPublicationId,
                                                            uint32_t* outAvailableToRead,
                                                            ASDVGateway_Status_t* outStatus) {
    android::sdv::gateway::client::fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return android::sdv::gateway::client::
                fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                       outStatus);
    }

    if (!client->isInitialized()) {
        return android::sdv::gateway::client::
                fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                       "Cannot query available to read before initComms",
                                       outStatus);
    }

    if (outAvailableToRead == nullptr) {
        return android::sdv::gateway::client::
                fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                       "outAvailableToRead is null", outStatus);
    }

    return client->getSubMgr()->availableToRead(srcPublicationId, outAvailableToRead, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_readAvailableMessages(
        ASDVGateway_Client* client, int32_t srcPublicationId, uint8_t* destMessagesBuffer,
        uint32_t destMessagesBufferMaxSize, uint32_t* outActualMessageCount,
        ASDVGateway_Status_t* outStatus) {
    android::sdv::gateway::client::fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return android::sdv::gateway::client::
                fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                       outStatus);
    }

    if (!client->isInitialized()) {
        return android::sdv::gateway::client::
                fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                       "Cannot read messages before initComms", outStatus);
    }

    return client->getSubMgr()->readMessages(srcPublicationId, destMessagesBuffer,
                                             destMessagesBufferMaxSize, /*readLatest=*/false,
                                             outActualMessageCount, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_readLatestAvailableMessages(
        ASDVGateway_Client* client, int32_t srcPublicationId, uint8_t* destMessagesBuffer,
        uint32_t destMessagesBufferMaxSize, uint32_t* outActualMessageCount,
        ASDVGateway_Status_t* outStatus) {
    android::sdv::gateway::client::fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return android::sdv::gateway::client::
                fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                       outStatus);
    }

    if (!client->isInitialized()) {
        return android::sdv::gateway::client::
                fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                       "Cannot read latest messages before initComms", outStatus);
    }

    return client->getSubMgr()->readMessages(srcPublicationId, destMessagesBuffer,
                                             destMessagesBufferMaxSize, /*readLatest=*/true,
                                             outActualMessageCount, outStatus);
}
