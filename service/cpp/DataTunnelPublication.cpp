// Copyright 2023 Google LLC

#define LOG_TAG "SdvGatewayDataTunnelPublication"

#include "DataTunnelPublication.h"

#include <android-base/logging.h>
#include <android/binder_manager.h>
#include <log/log.h>

namespace google::sdv::gateway {

namespace {

using aidl::google::sdv::gateway::data_tunnel::PublicationDescriptor;
using aidl::google::sdv::gateway::service_discovery::PublisherUnitMetadata;
using android::sdv::gateway::DataTunnelSubscriptionImpl;
using ::ndk::ScopedAStatus;

}  // namespace

DataTunnelPublication::DataTunnelPublication(std::shared_ptr<DataTunnelSubscriptionImpl> impl) :
      mImpl(impl) {}

ScopedAStatus DataTunnelPublication::takeOwnershipOfPublicationDescriptor(
        PublicationDescriptor* outPublicationDescriptor) {
    return mImpl->takeOwnershipOfPublicationDescriptor(outPublicationDescriptor).toScopedAStatus();
}

ScopedAStatus DataTunnelPublication::getMetadata(PublisherUnitMetadata* outMetadata) {
    return mImpl->getMetadata(outMetadata).toScopedAStatus();
}

ScopedAStatus DataTunnelPublication::closeOrDestroy() {
    return mImpl->closeOrDestroy().toScopedAStatus();
}

}  // namespace google::sdv::gateway
