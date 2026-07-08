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

#include "libsdvgatewayclient.h"

#include <atomic>
#include <memory>
#include <shared_mutex>
#include <unordered_map>

#include <sdv/sdv_comms.hpp>

namespace android::sdv::gateway::client {

class PublicationManager final {
public:
    PublicationManager(sdv_comms::SdvComms& sdvComms, std::atomic<int32_t>& publicationIdSeq);
    ~PublicationManager();

    ASDVGateway_StatusCode_t createPublicationV2(
            const ASDVGateway_CreatePublicationParamsV2_t* createPublicationParams,
            ASDVGateway_PublicationMetadata_t* outPublicationMetadata,
            ASDVGateway_Status_t* outStatus);

    ASDVGateway_StatusCode_t destroyPublication(int32_t publicationId,
                                                ASDVGateway_Status_t* outStatus);

    ASDVGateway_StatusCode_t publishMessages(const uint8_t* srcMessagesBuffer,
                                             uint32_t srcMessagesBufferSize,
                                             int32_t destPublicationId,
                                             ASDVGateway_Status_t* outStatus);

private:
    sdv_comms::SdvComms& mSdvComms;
    std::atomic<int32_t>& mPublicationIdSeq;

    std::shared_mutex mPublishersLock;
    std::unordered_map<int32_t, std::unique_ptr<sdv_comms::dt::Publisher>> mPublishers;
};

}  // namespace android::sdv::gateway::client
