// Copyright 2024 Google LLC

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
