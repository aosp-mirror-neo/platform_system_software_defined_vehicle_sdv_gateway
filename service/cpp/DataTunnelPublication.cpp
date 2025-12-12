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
