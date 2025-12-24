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

#include "SdvGatewayResult.h"

#include <aidl/google/sdv/data_tunnel/IAgentService.h>
#include <aidl/google/sdv/gateway/data_tunnel/PublicationDescriptor.h>
#include <aidl/google/sdv/gateway/service_discovery/PublisherUnitMetadata.h>
#include <aidl/google/sdv/privileged/service_discovery/IPrivilegedServiceRegistrationAgent.h>

#include <memory>
#include <mutex>

namespace android::sdv::gateway {

// TODO: b/380389105 - Refactor to be able to only pass the parameters for a publication or
// subscription
class DataTunnelSubscriptionImpl {
public:
    // Creates a new Data Tunnel publication used by a subscriber or a publisher.
    DataTunnelSubscriptionImpl(
            std::shared_ptr<aidl::google::sdv::data_tunnel::IAgentService> commsDataTunnelService,
            std::shared_ptr<aidl::google::sdv::privileged::service_discovery::
                                    IPrivilegedServiceRegistrationAgent>
                    privilegedServiceRegistrationAgent,
            const std::string& serviceUnitName,
            aidl::google::sdv::identity::ProcessIdentifier callerProcessIdentifier,
            aidl::google::sdv::gateway::data_tunnel::PublicationDescriptor publicationDescriptor,
            aidl::google::sdv::gateway::service_discovery::PublisherUnitMetadata metadata);
    ~DataTunnelSubscriptionImpl();

    SdvGatewayResult takeOwnershipOfPublicationDescriptor(
            aidl::google::sdv::gateway::data_tunnel::PublicationDescriptor*
                    outPublicationDescriptor);

    SdvGatewayResult getMetadata(
            aidl::google::sdv::gateway::service_discovery::PublisherUnitMetadata* outMetadada);

    // Closes the Data Tunnel subscription or destroys the
    SdvGatewayResult closeOrDestroy();

private:
    std::shared_ptr<aidl::google::sdv::data_tunnel::IAgentService> mCommsDataTunnelService;
    std::shared_ptr<
            aidl::google::sdv::privileged::service_discovery::IPrivilegedServiceRegistrationAgent>
            mPrivilegedServiceRegistrationAgent;
    std::string mServiceUnitName;
    aidl::google::sdv::identity::ProcessIdentifier mCallerProcessIdentifier;
    aidl::google::sdv::gateway::data_tunnel::PublicationDescriptor mPublicationDescriptor;
    aidl::google::sdv::gateway::service_discovery::PublisherUnitMetadata mMetadata;
    bool mIsActive = true;

    std::mutex mMutex;
};

}  // namespace android::sdv::gateway
