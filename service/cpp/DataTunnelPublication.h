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

#include "DataTunnelSubscriptionImpl.h"

#include <aidl/google/sdv/data_tunnel/IAgentService.h>
#include <aidl/google/sdv/gateway/BnDataTunnelPublication.h>
#include <aidl/google/sdv/gateway/data_tunnel/PublicationDescriptor.h>
#include <aidl/google/sdv/gateway/service_discovery/PublisherUnitMetadata.h>

#include <memory>

namespace google::sdv::gateway {

//
class DataTunnelPublication : public aidl::google::sdv::gateway::BnDataTunnelPublication {
public:
    // Creates a new Data Tunnel publication used by a subscriber or a publisher.
    DataTunnelPublication(std::shared_ptr<android::sdv::gateway::DataTunnelSubscriptionImpl> impl);

    ndk::ScopedAStatus takeOwnershipOfPublicationDescriptor(
            aidl::google::sdv::gateway::data_tunnel::PublicationDescriptor*
                    outPublicationDescriptor) override;

    ndk::ScopedAStatus getMetadata(
            aidl::google::sdv::gateway::service_discovery::PublisherUnitMetadata* outMetadada)
            override;

    // Closes the Data Tunnel subscription or destroys the Data Tunnel publication.
    ndk::ScopedAStatus closeOrDestroy() override;

private:
    std::shared_ptr<android::sdv::gateway::DataTunnelSubscriptionImpl> mImpl;
};

}  // namespace google::sdv::gateway
