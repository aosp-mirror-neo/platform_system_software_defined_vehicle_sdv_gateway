// Copyright 2024 Google LLC

#include "DataTunnelSubscriptionImpl.h"

#include <android-base/logging.h>
#include <android/binder_manager.h>
#include <log/log.h>

namespace android::sdv::gateway {

namespace {
using aidl::google::sdv::data_tunnel::IAgentService;
using aidl::google::sdv::gateway::data_tunnel::PublicationDescriptor;
using aidl::google::sdv::gateway::service_discovery::PublisherUnitMetadata;
using aidl::google::sdv::identity::ProcessIdentifier;
using aidl::google::sdv::privileged::service_discovery::IPrivilegedServiceRegistrationAgent;
using ::ndk::ScopedAStatus;
}  // namespace

DataTunnelSubscriptionImpl::DataTunnelSubscriptionImpl(
        std::shared_ptr<IAgentService> commsDataTunnelService,
        std::shared_ptr<IPrivilegedServiceRegistrationAgent> privilegedServiceRegistrationAgent,
        const std::string& serviceUnitName, ProcessIdentifier callerProcessIdentifier,
        PublicationDescriptor publicationDescriptor, PublisherUnitMetadata metadata) :
      mCommsDataTunnelService(commsDataTunnelService),
      mPrivilegedServiceRegistrationAgent(privilegedServiceRegistrationAgent),
      mServiceUnitName(serviceUnitName),
      mCallerProcessIdentifier(callerProcessIdentifier),
      mPublicationDescriptor(std::move(publicationDescriptor)),
      mMetadata(metadata) {
    ALOGD("DataTunnelSubscriptionImpl: %d, %d, %d", mPublicationDescriptor.publicationId,
          mPublicationDescriptor.messageSizeBytes, mPublicationDescriptor.messageCount);
}

DataTunnelSubscriptionImpl::~DataTunnelSubscriptionImpl() {
    ALOGD("Deleting subscription");
}

SdvGatewayResult DataTunnelSubscriptionImpl::takeOwnershipOfPublicationDescriptor(
        PublicationDescriptor* outPublicationDescriptor) {
    *outPublicationDescriptor = std::move(mPublicationDescriptor);
    return SdvGatewayResult::ok();
}

SdvGatewayResult DataTunnelSubscriptionImpl::getMetadata(PublisherUnitMetadata* outMetadata) {
    *outMetadata = mMetadata;
    return SdvGatewayResult::ok();
}

SdvGatewayResult DataTunnelSubscriptionImpl::closeOrDestroy() {
    std::lock_guard guard(mMutex);
    if (!mIsActive) {
        return SdvGatewayResult::ok();
    }

    ScopedAStatus status = mCommsDataTunnelService->UnsubscribeFromPublication(
            mPublicationDescriptor.publicationId);
    mIsActive = status.isOk();
    return SdvGatewayResult::fromScopedAStatus(status);
}

}  // namespace android::sdv::gateway
