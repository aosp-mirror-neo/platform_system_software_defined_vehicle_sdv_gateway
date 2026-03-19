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

#define LOG_TAG "libsdvgatewayclient"

#include "SdvGatewayClientDiscoveryImpl.h"

#include "Conversion.h"

#include <aidl/google/sdv/service_discovery/common/metadata/ApplicationMetadata.h>
#include <log/log.h>

#include <algorithm>
#include <memory>

namespace android::sdv::gateway::client {

namespace {
using aidl::google::sdv::service_discovery::common::UnitType;
using aidl::google::sdv::service_discovery::common::metadata::ApplicationMetadata;
using aidl::google::sdv::service_discovery::discovery::IServiceDiscoveryAgent;
using aidl::google::sdv::service_discovery::discovery::ServiceUnitDefinition;
using aidl::google::sdv::service_discovery::discovery::UnitNameParameters;
using ndk::ScopedAStatus;
using ndk::SpAIBinder;

/*
 * Fills out the fields that are common between
 * ASDVGateway_PublisherUnitMetadata_t and ASDVGateway_PublisherUnitMetadataV2_t
 */
template <typename T>
ASDVGateway_StatusCode_t fillCommonPublisherUnitMetadata(
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition, T* outPublisherUnitMetadata,
        ASDVGateway_Status_t* outStatus) {
    if (serviceUnitDefinition == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceUnitDefinition is null", outStatus);
    }
    if (outPublisherUnitMetadata == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outPublisherUnitMetadata is null", outStatus);
    }

    const auto& aidlServiceUnitDefinition = serviceUnitDefinition->aidlServiceUnitDefinition;
    const auto& typedMetadata = aidlServiceUnitDefinition.appMetadata.typedMetadata;
    if (typedMetadata.getTag() != ApplicationMetadata::TypedMetadata::publisherUnit) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      "Not a Publisher unit", outStatus);
    }
    const auto& publisherMetadata =
            typedMetadata.get<ApplicationMetadata::TypedMetadata::publisherUnit>();
    outPublisherUnitMetadata->version = publisherMetadata.version;
    outPublisherUnitMetadata->messageCount = publisherMetadata.message_count;
    outPublisherUnitMetadata->messageSizeBytes = publisherMetadata.message_size;
    return ASDVGateway_StatusCode_OK;
}
}  // namespace

ServiceUnitChangeListenerImpl::ServiceUnitChangeListenerImpl(
        std::shared_ptr<ServiceUnitChangeEventDispatcher> eventDispatcher,
        ASDVGateway_ServiceUnitChangeListenerCallback listenerCallback, void* userData) :
      mEventDispatcher(eventDispatcher),
      mListenerCallback(listenerCallback),
      mUserData(userData),
      mIsListenerCallbackRegistered(std::make_shared<std::atomic<bool>>(true)) {}

ScopedAStatus ServiceUnitChangeListenerImpl::onServiceUnitRegistered(
        const ServiceUnitDefinition& definition) {
    mEventDispatcher->enqueue(std::make_tuple(ASDVGateway_ServiceUnitChangeEventType_REGISTERED,
                                              definition, mListenerCallback, mUserData,
                                              mIsListenerCallbackRegistered));
    return ScopedAStatus::ok();
}

ScopedAStatus ServiceUnitChangeListenerImpl::onServiceUnitUnregistered(
        const ServiceUnitDefinition& definition) {
    mEventDispatcher->enqueue(std::make_tuple(ASDVGateway_ServiceUnitChangeEventType_UNREGISTERED,
                                              definition, mListenerCallback, mUserData,
                                              mIsListenerCallbackRegistered));
    return ScopedAStatus::ok();
}

ScopedAStatus ServiceUnitChangeListenerImpl::onServiceUnitChanged(const ServiceUnitDefinition&) {
    // Should never be called by the SD agent. Must be implemented because it is part of the API.
    ALOGE("onServiceUnitChanged - not handled");
    return ScopedAStatus::ok();
}

void ServiceUnitChangeListenerImpl::unregister() {
    mIsListenerCallbackRegistered->store(false);
}

ServiceUnitFetchListenerImpl::ServiceUnitFetchListenerImpl(
        ASDVGateway_FetchServiceUnitsCallback callback, void* userData) :
      mCallback(callback), mUserData(userData) {}

ScopedAStatus ServiceUnitFetchListenerImpl::onServiceUnitFound(
        const std::vector<ServiceUnitDefinition>& definitions) {
    for (const auto& definition : definitions) {
        ASDVGateway_ServiceUnitDefinition cServiceUnitDefinition{
                .aidlServiceUnitDefinition = definition,
        };
        mCallback(&cServiceUnitDefinition, mUserData);
    }
    return ScopedAStatus::ok();
}

SdvGatewayClientDiscoveryImpl::SdvGatewayClientDiscoveryImpl(SdvGatewayClientImpl* client) :
      mClient(client),
      mServiceUnitChangeEventDispatcher(
              std::make_shared<ServiceUnitChangeEventDispatcher>([](const auto& eventTuple) {
                  ASDVGateway_ServiceUnitChangeEventType eventType;
                  ServiceUnitDefinition definition;
                  ASDVGateway_ServiceUnitChangeListenerCallback listenerCallback;
                  void* userData;
                  std::shared_ptr<std::atomic<bool>> isEnabled;
                  std::tie(eventType, definition, listenerCallback, userData, isEnabled) =
                          eventTuple;
                  ASDVGateway_ServiceUnitDefinition cServiceUnitDefinition{
                          .aidlServiceUnitDefinition = definition,
                  };
                  if (listenerCallback != nullptr && isEnabled->load()) {
                      listenerCallback(eventType, &cServiceUnitDefinition, userData);
                  }
              })) {}

ASDVGateway_StatusCode_t SdvGatewayClientDiscoveryImpl::getServiceUnitIdentifier(
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        ASDVGateway_ServiceUnitIdentifier_t* outServiceUnitIdentifier,
        ASDVGateway_Status_t* outStatus) {
    if (serviceUnitDefinition == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceUnitDefinition is null", outStatus);
    }
    if (outServiceUnitIdentifier == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outServiceUnitIdentifier is null", outStatus);
    }

    const auto& aidlServiceUnitDefinition = serviceUnitDefinition->aidlServiceUnitDefinition;
    return fillServiceUnitIdentifierFromAidl(aidlServiceUnitDefinition, outServiceUnitIdentifier,
                                             outStatus);
}

ASDVGateway_StatusCode_t SdvGatewayClientDiscoveryImpl::getUnitType(
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        ASDVGateway_UnitType_t* outUnitType, ASDVGateway_Status_t* outStatus) {
    if (serviceUnitDefinition == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceUnitDefinition is null", outStatus);
    }
    if (outUnitType == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outUnitType is null", outStatus);
    }

    const auto& aidlServiceUnitDefinition = serviceUnitDefinition->aidlServiceUnitDefinition;
    return fillUnitTypeFromAidl(aidlServiceUnitDefinition.unitType, outUnitType, outStatus);
}

bool SdvGatewayClientDiscoveryImpl::hasServerUnitMetadata(
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition) {
    if (serviceUnitDefinition == nullptr) {
        return false;
    }
    const auto& aidlServiceUnitDefinition = serviceUnitDefinition->aidlServiceUnitDefinition;
    const auto& typedMetadata = aidlServiceUnitDefinition.appMetadata.typedMetadata;
    return typedMetadata.getTag() == ApplicationMetadata::TypedMetadata::serverUnit;
}

bool SdvGatewayClientDiscoveryImpl::hasPublisherUnitMetadata(
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition) {
    if (serviceUnitDefinition == nullptr) {
        return false;
    }
    const auto& aidlServiceUnitDefinition = serviceUnitDefinition->aidlServiceUnitDefinition;
    const auto& typedMetadata = aidlServiceUnitDefinition.appMetadata.typedMetadata;
    return typedMetadata.getTag() == ApplicationMetadata::TypedMetadata::publisherUnit;
}

ASDVGateway_StatusCode_t SdvGatewayClientDiscoveryImpl::getValueHolderSizeBytes(
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        uint32_t* outValueHolderSize, ASDVGateway_Status_t* outStatus) {
    if (serviceUnitDefinition == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceUnitDefinition is null", outStatus);
    }
    if (outValueHolderSize == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outValueHolderSize is null", outStatus);
    }

    const auto& aidlServiceUnitDefinition = serviceUnitDefinition->aidlServiceUnitDefinition;
    const auto& valueHolder = aidlServiceUnitDefinition.appMetadata.valueHolder;
    *outValueHolderSize = valueHolder.size();
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t SdvGatewayClientDiscoveryImpl::getValueHolderBuffer(
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        uint32_t maxValueHolderBufferSize, uint8_t* outValueHolder,
        ASDVGateway_Status_t* outStatus) {
    if (serviceUnitDefinition == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceUnitDefinition is null", outStatus);
    }
    if (outValueHolder == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outValueHolder is null", outStatus);
    }
    const auto& aidlServiceUnitDefinition = serviceUnitDefinition->aidlServiceUnitDefinition;
    const auto& valueHolder = aidlServiceUnitDefinition.appMetadata.valueHolder;
    if (maxValueHolderBufferSize < valueHolder.size()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "size of valueHolder buffer is less than size of metadata",
                                      outStatus);
    }
    std::memcpy(outValueHolder, valueHolder.data(), valueHolder.size());
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t SdvGatewayClientDiscoveryImpl::getServerUnitMetadata(
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        ASDVGateway_ServerUnitMetadata_t* outServerUnitMetadata, ASDVGateway_Status_t* outStatus) {
    if (serviceUnitDefinition == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceUnitDefinition is null", outStatus);
    }
    if (outServerUnitMetadata == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outServerUnitMetadata is null", outStatus);
    }

    const auto& aidlServiceUnitDefinition = serviceUnitDefinition->aidlServiceUnitDefinition;
    const auto& typedMetadata = aidlServiceUnitDefinition.appMetadata.typedMetadata;
    if (typedMetadata.getTag() != ApplicationMetadata::TypedMetadata::serverUnit) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      "Not an RPC server unit", outStatus);
    }
    const auto& serverMetadata =
            typedMetadata.get<ApplicationMetadata::TypedMetadata::serverUnit>();
    outServerUnitMetadata->version = serverMetadata.version;
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t SdvGatewayClientDiscoveryImpl::getPublisherUnitMetadata(
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        ASDVGateway_PublisherUnitMetadata_t* outPublisherUnitMetadata,
        ASDVGateway_Status_t* outStatus) {
    return fillCommonPublisherUnitMetadata(serviceUnitDefinition, outPublisherUnitMetadata,
                                           outStatus);
}

ASDVGateway_StatusCode_t SdvGatewayClientDiscoveryImpl::getPublisherUnitMetadataV2(
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        ASDVGateway_PublisherUnitMetadataV2_t* outPublisherUnitMetadata,
        ASDVGateway_Status_t* outStatus) {
    ASDVGateway_StatusCode_t status =
            fillCommonPublisherUnitMetadata(serviceUnitDefinition, outPublisherUnitMetadata,
                                            outStatus);
    if (status != ASDVGateway_StatusCode_OK) {
        return status;
    }

    const auto& publisherMetadata =
            serviceUnitDefinition->aidlServiceUnitDefinition.appMetadata.typedMetadata
                    .get<ApplicationMetadata::TypedMetadata::publisherUnit>();
    // V2 has an extra field compared to ASDVGateway_PublisherUnitMetadata_t:
    // topicName
    return copyStrToCStr(publisherMetadata.topic_name, outPublisherUnitMetadata->topicName,
                         sizeof(outPublisherUnitMetadata->topicName), outStatus);
}

ASDVGateway_StatusCode_t SdvGatewayClientDiscoveryImpl::fetchServiceUnitsByType(
        const ASDVGateway_UnitType_t* unitType, ASDVGateway_FetchServiceUnitsCallback callback,
        void* userData, ASDVGateway_Status_t* outStatus) {
    if (unitType == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "unitType is null",
                                      outStatus);
    }
    if (callback == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "callback is null",
                                      outStatus);
    }

    std::shared_ptr<IServiceDiscoveryAgent> serviceDiscoveryAgent =
            mClient->getServiceDiscoveryAgent();
    if (serviceDiscoveryAgent == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "ServiceDiscoveryAgent is null", outStatus);
    }

    UnitType aidlUnitType;
    ASDVGateway_StatusCode_t statusCode = fillAidlUnitType(unitType, &aidlUnitType, outStatus);
    if (statusCode != ASDVGateway_StatusCode_OK) {
        return statusCode;
    }

    auto aidlListener = ndk::SharedRefBase::make<ServiceUnitFetchListenerImpl>(callback, userData);
    ScopedAStatus status =
            serviceDiscoveryAgent->fetchServiceUnitsByType(aidlUnitType, aidlListener);
    if (!status.isOk()) {
        return fillStatusIfFirstError(status, outStatus);
    }

    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t SdvGatewayClientDiscoveryImpl::fetchServiceUnitsByName(
        const ASDVGateway_UnitNameDiscoveryArgs_t* unitNameDiscoveryArgs,
        ASDVGateway_FetchServiceUnitsCallback callback, void* userData,
        ASDVGateway_Status_t* outStatus) {
    if (unitNameDiscoveryArgs == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "unitNameDiscoveryArgs is null", outStatus);
    }
    if (callback == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "callback is null",
                                      outStatus);
    }

    std::shared_ptr<IServiceDiscoveryAgent> serviceDiscoveryAgent =
            mClient->getServiceDiscoveryAgent();
    if (serviceDiscoveryAgent == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "ServiceDiscoveryAgent is null", outStatus);
    }

    UnitNameParameters aidlUnitNameParameters;
    ASDVGateway_StatusCode_t statusCode =
            fillAidlUnitNameParameters(unitNameDiscoveryArgs, &aidlUnitNameParameters, outStatus);
    if (statusCode != ASDVGateway_StatusCode_OK) {
        return statusCode;
    }

    auto aidlListener = ndk::SharedRefBase::make<ServiceUnitFetchListenerImpl>(callback, userData);
    ScopedAStatus status =
            serviceDiscoveryAgent->fetchServiceUnitsByName(aidlUnitNameParameters, aidlListener);
    if (!status.isOk()) {
        return fillStatusIfFirstError(status, outStatus);
    }

    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t SdvGatewayClientDiscoveryImpl::registerListenerForServiceUnitChangeByType(
        const ASDVGateway_UnitType_t* unitType,
        ASDVGateway_ServiceUnitChangeListenerCallback listenerCallback, void* userData,
        ASDVGateway_ServiceUnitChangeByTypeListenerHandle** outListenerHandle,
        ASDVGateway_Status_t* outStatus) {
    if (unitType == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "unitType is null",
                                      outStatus);
    }
    if (listenerCallback == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "listenerCallback is null", outStatus);
    }

    std::shared_ptr<IServiceDiscoveryAgent> serviceDiscoveryAgent =
            mClient->getServiceDiscoveryAgent();
    if (serviceDiscoveryAgent == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "ServiceDiscoveryAgent is null", outStatus);
    }

    UnitType aidlUnitType;
    ASDVGateway_StatusCode_t statusCode = fillAidlUnitType(unitType, &aidlUnitType, outStatus);
    if (statusCode != ASDVGateway_StatusCode_OK) {
        return statusCode;
    }

    auto aidlListener = ndk::SharedRefBase::make<
            ServiceUnitChangeListenerImpl>(mServiceUnitChangeEventDispatcher, listenerCallback,
                                           userData);
    ScopedAStatus status =
            serviceDiscoveryAgent->registerServiceUnitChangeListenerByType(aidlUnitType,
                                                                           aidlListener);
    if (!status.isOk()) {
        return fillStatusIfFirstError(status, outStatus);
    }

    ALOGI("registerServiceUnitChangeListenerByType %s %s %s", aidlUnitType.sdvPackageName.c_str(),
          aidlUnitType.serviceBundleName.c_str(), aidlUnitType.typeName.c_str());

    auto* handle = new ASDVGateway_ServiceUnitChangeByTypeListenerHandle();
    handle->unitType = aidlUnitType;
    handle->listener = aidlListener;
    if (outListenerHandle != nullptr) {
        *outListenerHandle = handle;
    }
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t
SdvGatewayClientDiscoveryImpl::unregisterListenerForServiceUnitChangeByType(
        ASDVGateway_ServiceUnitChangeByTypeListenerHandle* listenerHandle,
        ASDVGateway_Status_t* outStatus) {
    if (listenerHandle == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "listenerHandle is null", outStatus);
    }

    std::shared_ptr<IServiceDiscoveryAgent> serviceDiscoveryAgent =
            mClient->getServiceDiscoveryAgent();
    if (serviceDiscoveryAgent == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "ServiceDiscoveryAgent is null", outStatus);
    }

    auto* handle = static_cast<ASDVGateway_ServiceUnitChangeByTypeListenerHandle*>(listenerHandle);
    static_cast<ServiceUnitChangeListenerImpl*>(handle->listener.get())->unregister();
    ScopedAStatus status =
            serviceDiscoveryAgent->unregisterServiceUnitChangeListenerByType(handle->unitType,
                                                                             handle->listener);
    delete handle;
    if (!status.isOk()) {
        return fillStatusIfFirstError(status, outStatus);
    }
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t SdvGatewayClientDiscoveryImpl::registerListenerForServiceUnitChangeByName(
        const ASDVGateway_UnitNameDiscoveryArgs_t* unitNameDiscoveryArgs,
        ASDVGateway_ServiceUnitChangeListenerCallback listenerCallback, void* userData,
        ASDVGateway_ServiceUnitChangeByNameListenerHandle** outListenerHandle,
        ASDVGateway_Status_t* outStatus) {
    if (unitNameDiscoveryArgs == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "unitNameDiscoveryArgs is null", outStatus);
    }
    if (listenerCallback == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "listenerCallback is null", outStatus);
    }

    std::shared_ptr<IServiceDiscoveryAgent> serviceDiscoveryAgent =
            mClient->getServiceDiscoveryAgent();
    if (serviceDiscoveryAgent == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "ServiceDiscoveryAgent is null", outStatus);
    }

    UnitNameParameters aidlUnitNameParameters;
    ASDVGateway_StatusCode_t statusCode =
            fillAidlUnitNameParameters(unitNameDiscoveryArgs, &aidlUnitNameParameters, outStatus);
    if (statusCode != ASDVGateway_StatusCode_OK) {
        return statusCode;
    }

    auto aidlListener = ndk::SharedRefBase::make<
            ServiceUnitChangeListenerImpl>(mServiceUnitChangeEventDispatcher, listenerCallback,
                                           userData);
    ScopedAStatus status =
            serviceDiscoveryAgent->registerServiceUnitChangeListenerByName(aidlUnitNameParameters,
                                                                           aidlListener);
    if (!status.isOk()) {
        return fillStatusIfFirstError(status, outStatus);
    }

    auto* handle = new ASDVGateway_ServiceUnitChangeByNameListenerHandle();
    handle->unitNameParams = aidlUnitNameParameters;
    handle->listener = aidlListener;
    if (outListenerHandle != nullptr) {
        *outListenerHandle = handle;
    }
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t
SdvGatewayClientDiscoveryImpl::unregisterListenerForServiceUnitChangeByName(
        ASDVGateway_ServiceUnitChangeByNameListenerHandle* listenerHandle,
        ASDVGateway_Status_t* outStatus) {
    if (listenerHandle == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "listenerHandle is null", outStatus);
    }

    std::shared_ptr<IServiceDiscoveryAgent> serviceDiscoveryAgent =
            mClient->getServiceDiscoveryAgent();
    if (serviceDiscoveryAgent == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "ServiceDiscoveryAgent is null", outStatus);
    }

    auto* handle = static_cast<ASDVGateway_ServiceUnitChangeByNameListenerHandle*>(listenerHandle);
    static_cast<ServiceUnitChangeListenerImpl*>(handle->listener.get())->unregister();
    ScopedAStatus status =
            serviceDiscoveryAgent->unregisterServiceUnitChangeListenerByName(handle->unitNameParams,
                                                                             handle->listener);
    delete handle;
    if (!status.isOk()) {
        return fillStatusIfFirstError(status, outStatus);
    }
    return ASDVGateway_StatusCode_OK;
}

}  // namespace android::sdv::gateway::client
