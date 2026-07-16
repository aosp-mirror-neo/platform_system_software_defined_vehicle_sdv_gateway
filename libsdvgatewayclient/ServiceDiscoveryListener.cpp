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

#include "Conversion.h"
#include "NotificationExecutor.h"
#include "SdvGatewayClientSdkImpl.h"
#include "ServiceDiscoveryCommon.h"
#include "ServiceUnitDefinition.h"
#include "libsdvgatewayclient.h"

#include <memory>
#include <mutex>

#include <sdv/sd_listener.hpp>
#include <sdv/sdv_comms.hpp>

using android::base::unexpected;
using android::sdv::gateway::client::charBufferToString;
using android::sdv::gateway::client::fillStatusIfFirstError;
using android::sdv::gateway::client::fillStatusWithOk;
using android::sdv::gateway::client::NotificationExecutor;
using android::sdv::gateway::client::toSdkUnitNameDiscoveryArgs;
using android::sdv::gateway::client::toSdkUnitType;
using sdv_comms::sd::ServiceUnitChangeEvent;
using sdv_comms::sd::ServiceUnitChangeListener;

using SdkListenerCreateResult = ::sdv::SdvResult<std::unique_ptr<ServiceUnitChangeListener>>;

namespace {

// This class wraps a listener callback/userdata and provides an instance of an SDK ListenerCallback
// that enqueues the execution of the application callback on a shared executor, and provides a
// disable() method that prevents further callbacks from being sent back to the application.
class ListenerCallbackWrapper final {
public:
    // Create a ListenerCallbackWrapper for the given application callback and userdata, and
    // provide an SDK-compatible callback that enqueues invocations on the given executor.
    static auto CreateWithPairedSdkCallback(const std::shared_ptr<NotificationExecutor>& executor,
                                            ASDVGateway_ServiceUnitChangeListenerCallback callback,
                                            void* userData) {
        // We manage the wrapper with shared_ptr because it's captured by lambdas that
        // get enqueued on the executor, and thus need to ensure that they stick around
        // until there are no further tasks referencing them.
        auto cbWrapper = std::make_shared<ListenerCallbackWrapper>(callback, userData);

        ServiceUnitChangeListener::ListenerCallback sdkCallback =
                [executor, cbWrapper](std::optional<ServiceUnitChangeEvent> optEvent) {
                    if (!optEvent.has_value()) {
                        return sdv::SdvStatusCode::kOk;
                    }
                    executor->enqueue([cbWrapper, event = std::move(optEvent.value())]() {
                        cbWrapper->invoke(event);
                    });
                    return sdv::SdvStatusCode::kOk;
                };
        return std::make_pair(std::move(cbWrapper), std::move(sdkCallback));
    }

    // Disable further runs of the application callback.  This method is synchronous: It ensures
    // that when it returns that the callback is not running and will never run again.  This means
    // that the application can destroy the userData associated with the callback without risk of
    // use-after-free in a callback run.
    //
    // The exception to this is if unregister (and therefore disable()) is called from within a
    // callback run: in that case disable() will return while the callback is still running.
    // But in that case everything is happening in the same thread and the application developer can
    // avoid use-after-free by destroying the userData from within the callback once it's no longer
    // needed there.
    void disable() {
        std::unique_lock<std::recursive_mutex> guard(mLock);
        mCallback = nullptr;
    }

    // Public for make_shared; do not use!
    ListenerCallbackWrapper(ASDVGateway_ServiceUnitChangeListenerCallback callback,
                            void* userData) :
          mCallback(callback), mUserData(userData) {}

private:
    void invoke(const ServiceUnitChangeEvent& event) {
        ASDVGateway_ServiceUnitChangeEventType eventType;
        switch (event.event_type) {
            case ServiceUnitChangeEvent::Type::Registered:
                eventType = ASDVGateway_ServiceUnitChangeEventType_REGISTERED;
                break;
            case ServiceUnitChangeEvent::Type::Unregistered:
                eventType = ASDVGateway_ServiceUnitChangeEventType_UNREGISTERED;
                break;
            default:
                return;
        }

        // We hold the lock while running the callback to ensure that disable() doesn't
        // clear mCallback and return while a callback is still running.
        std::unique_lock<std::recursive_mutex> guard(mLock);
        if (!mCallback) {
            return;
        }
        mCallback(eventType,
                  static_cast<const ASDVGateway_ServiceUnitDefinition*>(&event.unit_definition),
                  mUserData);
    }

    // std::recursive_mutex so that an attempt to unregister a listener from within its
    // own callback won't self-deadlock.
    std::recursive_mutex mLock;
    ASDVGateway_ServiceUnitChangeListenerCallback mCallback;
    void* mUserData;
};

template <typename TListenerHandle, typename ListenerCreateFn>
ASDVGateway_StatusCode_t registerListener(
        const ASDVGateway_Client* client,
        ASDVGateway_ServiceUnitChangeListenerCallback listenerCallback, void* userData,
        TListenerHandle** outListenerHandle, ASDVGateway_Status_t* outStatus,
        ListenerCreateFn&& listenerCreateFn) {
    fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                      outStatus);
    }
    if (!client->isInitialized()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      "Comms is not initialized", outStatus);
    }
    if (listenerCallback == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "listenerCallback is null", outStatus);
    }
    if (outListenerHandle == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outListenerHandle is null", outStatus);
    }

    auto [cbWrapper, sdkCallback] =
            ListenerCallbackWrapper::CreateWithPairedSdkCallback(client->getNotificationExecutor(),
                                                                 listenerCallback, userData);
    auto listenerResult = listenerCreateFn(std::move(sdkCallback));
    if (!listenerResult.has_value()) {
        return fillStatusIfFirstError(listenerResult.error(), outStatus);
    }

    *outListenerHandle =
            new TListenerHandle{std::move(listenerResult.value()), std::move(cbWrapper)};

    return ASDVGateway_StatusCode_OK;
}

template <typename TListenerHandle>
ASDVGateway_StatusCode_t unregisterListener(TListenerHandle* listenerHandle,
                                            ASDVGateway_Status_t* outStatus) {
    fillStatusWithOk(outStatus);

    if (listenerHandle == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "listenerHandle is null", outStatus);
    }

    listenerHandle->cbWrapper->disable();
    delete listenerHandle;
    return ASDVGateway_StatusCode_OK;
}

}  // namespace

// These handle types are functionally identical and are only separate because the
// API declared them with separate names.

struct ASDVGateway_ServiceUnitChangeByTypeListenerHandle {
    std::unique_ptr<sdv_comms::sd::ServiceUnitChangeListener> sdkListener;
    std::shared_ptr<ListenerCallbackWrapper> cbWrapper;
};

struct ASDVGateway_ServiceUnitChangeByNameListenerHandle {
    std::unique_ptr<sdv_comms::sd::ServiceUnitChangeListener> sdkListener;
    std::shared_ptr<ListenerCallbackWrapper> cbWrapper;
};

extern "C" {

ASDVGateway_StatusCode_t ASDVGateway_Client_registerListenerForServiceUnitChangeByType(
        const ASDVGateway_Client* client, const ASDVGateway_UnitType_t* unitType,
        ASDVGateway_ServiceUnitChangeListenerCallback listenerCallback, void* userData,
        ASDVGateway_ServiceUnitChangeByTypeListenerHandle** outListenerHandle,
        ASDVGateway_Status_t* outStatus) {
    return registerListener(client, listenerCallback, userData, outListenerHandle, outStatus,
                            [&](auto&& sdkCallback) -> SdkListenerCreateResult {
                                auto sdkUnitTypeResult = toSdkUnitType(unitType);
                                if (!sdkUnitTypeResult.has_value()) {
                                    return unexpected(sdkUnitTypeResult.error());
                                }
                                return client->getSdvComms()->CreateServiceUnitChangeListenerByType(
                                        sdkUnitTypeResult.value(), std::move(sdkCallback));
                            });
}

ASDVGateway_StatusCode_t ASDVGateway_Client_unregisterListenerForServiceUnitChangeByType(
        const ASDVGateway_Client* /* client */,
        ASDVGateway_ServiceUnitChangeByTypeListenerHandle* listenerHandle,
        ASDVGateway_Status_t* outStatus) {
    return unregisterListener(listenerHandle, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_registerListenerForServiceUnitChangeByName(
        const ASDVGateway_Client* client, const ASDVGateway_UnitNameDiscoveryArgs_t* unitName,
        ASDVGateway_ServiceUnitChangeListenerCallback listenerCallback, void* userData,
        ASDVGateway_ServiceUnitChangeByNameListenerHandle** outListenerHandle,
        ASDVGateway_Status_t* outStatus) {
    return registerListener(client, listenerCallback, userData, outListenerHandle, outStatus,
                            [&](auto&& sdkCallback) -> SdkListenerCreateResult {
                                auto sdkUnitNameResult = toSdkUnitNameDiscoveryArgs(unitName);
                                if (!sdkUnitNameResult.has_value()) {
                                    return unexpected(sdkUnitNameResult.error());
                                }
                                return client->getSdvComms()->CreateServiceUnitChangeListenerByName(
                                        sdkUnitNameResult.value(), std::move(sdkCallback));
                            });
}

ASDVGateway_StatusCode_t ASDVGateway_Client_unregisterListenerForServiceUnitChangeByName(
        const ASDVGateway_Client* /* client */,
        ASDVGateway_ServiceUnitChangeByNameListenerHandle* listenerHandle,
        ASDVGateway_Status_t* outStatus) {
    return unregisterListener(listenerHandle, outStatus);
}

}  // extern "C"
