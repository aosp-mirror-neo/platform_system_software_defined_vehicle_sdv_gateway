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

#include "PublicationManager.h"

#include "Conversion.h"
#include "SdvGatewayClientSdkImpl.h"

#include <sdv/sd_registration.hpp>

namespace android::sdv::gateway::client {

namespace {

namespace sd = sdv_comms::sd;
namespace dt = sdv_comms::dt;

void convertSdkPublisherMetadataToV1(const sd::PublisherUnitMetadata& src,
                                     ASDVGateway_PublicationMetadata_t* dest) {
    dest->messageSizeBytes = src.GetMessageSize();
    dest->messageCount = src.GetMessageCount();
}

::sdv::SdvResult<sd::UnitRegistrationArgs> createPublisherRegistrationArgs(
        const ASDVGateway_CreatePublicationParamsV2_t& args) {
    auto result = sd::UnitRegistrationArgs::Create();
    if (!result.IsValid()) {
        return android::base::unexpected(::sdv::SdvStatus(::sdv::SdvStatusCode::kInternal,
                                                          "Failed to create UnitRegistrationArgs"));
    }

    if (auto status = result.SetUnitName(args.serviceUnitName); !status.isOk()) {
        return android::base::unexpected(status);
    }

    auto unitTypeResult =
            sd::UnitType::Create(args.unitType.sdvPackageName, args.unitType.serviceBundleName,
                                 args.unitType.unitTypeName);
    if (!unitTypeResult.has_value()) {
        return android::base::unexpected(unitTypeResult.error());
    }
    if (auto status = result.SetUnitType(unitTypeResult.value()); !status.isOk()) {
        return android::base::unexpected(status);
    }

    auto pubMetadata = sd::PublisherUnitMetadata::Create();
    if (!pubMetadata.IsValid()) {
        return android::base::unexpected(
                ::sdv::SdvStatus(::sdv::SdvStatusCode::kInternal,
                                 "Failed to create PublisherUnitMetadata"));
    }
    if (auto status = pubMetadata.SetVersion(args.publisherUnitMetadata.version); !status.isOk()) {
        return android::base::unexpected(status);
    }
    if (auto status = pubMetadata.SetMessageSize(args.publisherUnitMetadata.messageSizeBytes);
        !status.isOk()) {
        return android::base::unexpected(status);
    }
    if (auto status = pubMetadata.SetMessageCount(args.publisherUnitMetadata.messageCount);
        !status.isOk()) {
        return android::base::unexpected(status);
    }
    if (args.publisherUnitMetadata.topicName[0] != '\0') {
        if (auto status = pubMetadata.SetTopic(args.publisherUnitMetadata.topicName);
            !status.isOk()) {
            return android::base::unexpected(status);
        }
    }
    if (auto status = result.SetPublisherUnitMetadata(pubMetadata); !status.isOk()) {
        return android::base::unexpected(status);
    }

    if (args.applicationMetadata.valueHolderSizeBytes > 0) {
        if (args.applicationMetadata.valueHolder == nullptr) {
            return android::base::unexpected(
                    ::sdv::SdvStatus(::sdv::SdvStatusCode::kInvalidArgument,
                                     "null applicationMetadata.valueHolder with "
                                     "valueHolderSizeBytes > 0"));
        }
        if (auto status =
                    result.SetApplicationMetadata(args.applicationMetadata.valueHolder,
                                                  args.applicationMetadata.valueHolderSizeBytes);
            !status.isOk()) {
            return android::base::unexpected(status);
        }
    }

    return result;
}

}  // namespace

PublicationManager::PublicationManager(sdv_comms::SdvComms& sdvComms,
                                       std::atomic<int32_t>& publicationIdSeq) :
      mSdvComms(sdvComms), mPublicationIdSeq(publicationIdSeq) {}

PublicationManager::~PublicationManager() = default;

ASDVGateway_StatusCode_t PublicationManager::createPublicationV2(
        const ASDVGateway_CreatePublicationParamsV2_t* params,
        ASDVGateway_PublicationMetadata_t* outPublicationMetadata,
        ASDVGateway_Status_t* outStatus) {
    if (params == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "params is null",
                                      outStatus);
    }
    if (outPublicationMetadata == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outPublicationMetadata is null", outStatus);
    }

    auto regArgs = createPublisherRegistrationArgs(*params);
    if (!regArgs.has_value()) {
        return fillStatusIfFirstError(regArgs.error(), outStatus);
    }

    auto createResult = mSdvComms.CreatePublisher(std::move(*regArgs));
    if (!createResult.has_value()) {
        return fillStatusIfFirstError(createResult.error(), outStatus);
    }

    if (!createResult.value()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL, "Failed to get publisher",
                                      outStatus);
    }

    convertSdkPublisherMetadataToV1(createResult.value()->GetMetadata(), outPublicationMetadata);
    auto id = ++mPublicationIdSeq;
    {
        std::unique_lock<std::shared_mutex> guard(mPublishersLock);
        mPublishers.emplace(id, std::move(*createResult));
    }
    outPublicationMetadata->publicationId = id;
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t PublicationManager::destroyPublication(int32_t publicationId,
                                                                ASDVGateway_Status_t* outStatus) {
    std::unique_lock<std::shared_mutex> guard(mPublishersLock);
    if (mPublishers.erase(publicationId) == 0) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_NOT_FOUND, "Unknown publisher id",
                                      outStatus);
    }
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t PublicationManager::publishMessages(const uint8_t* srcMessagesBuffer,
                                                             uint32_t srcMessagesBufferSize,
                                                             int32_t destPublicationId,
                                                             ASDVGateway_Status_t* outStatus) {
    std::shared_lock<std::shared_mutex> guard(mPublishersLock);
    auto pubEntry = mPublishers.find(destPublicationId);
    if (pubEntry == mPublishers.end()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_NOT_FOUND, "Unknown publisher id",
                                      outStatus);
    }
    auto writeResult = pubEntry->second->WriteMessages(srcMessagesBuffer, srcMessagesBufferSize);
    if (!writeResult.has_value()) {
        return fillStatusIfFirstError(writeResult.error(), outStatus);
    }
    return ASDVGateway_StatusCode_OK;
}

}  // namespace android::sdv::gateway::client

// libsdvgatewayclient ASDVGateway_Client_ publication function implementations

ASDVGateway_StatusCode_t ASDVGateway_Client_createPublication(
        const ASDVGateway_Client* client,
        const ASDVGateway_CreatePublicationParams_t* createPublicationParams,
        ASDVGateway_PublicationMetadata_t* outPublicationMetadata,
        ASDVGateway_Status_t* outStatus) {
    android::sdv::gateway::client::fillStatusWithOk(outStatus);
    if (client == nullptr) {
        return android::sdv::gateway::client::
                fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "client is null",
                                       outStatus);
    }
    if (createPublicationParams == nullptr) {
        return android::sdv::gateway::client::
                fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                       "createPublicationParams is null", outStatus);
    }

    if (!client->isInitialized()) {
        return android::sdv::gateway::client::
                fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                       "Cannot create publication before initComms", outStatus);
    }

    ASDVGateway_CreatePublicationParamsV2_t createPublicationParamsV2 =
            android::sdv::gateway::client::convertCreatePublicationParamsToV2(
                    createPublicationParams);

    return client->getPubMgr()->createPublicationV2(&createPublicationParamsV2,
                                                    outPublicationMetadata, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_createPublicationV2(
        const ASDVGateway_Client* client,
        const ASDVGateway_CreatePublicationParamsV2_t* createPublicationParams,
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
                                       "Cannot create publication before initComms", outStatus);
    }

    return client->getPubMgr()->createPublicationV2(createPublicationParams, outPublicationMetadata,
                                                    outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_destroyPublication(ASDVGateway_Client* client,
                                                               int32_t publicationId,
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
                                       "Cannot destroy publication before initComms", outStatus);
    }

    return client->getPubMgr()->destroyPublication(publicationId, outStatus);
}

ASDVGateway_StatusCode_t ASDVGateway_Client_publishMessages(ASDVGateway_Client* client,
                                                            const uint8_t* srcMessagesBuffer,
                                                            uint32_t srcMessagesBufferSize,
                                                            int32_t destPublicationId,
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
                                       "Cannot publish messages before initComms", outStatus);
    }

    return client->getPubMgr()->publishMessages(srcMessagesBuffer, srcMessagesBufferSize,
                                                destPublicationId, outStatus);
}
