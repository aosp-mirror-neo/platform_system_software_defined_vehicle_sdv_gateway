// Copyright 2024 Google LLC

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
