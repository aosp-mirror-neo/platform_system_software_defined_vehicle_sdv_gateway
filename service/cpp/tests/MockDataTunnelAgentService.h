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

#include <aidl/google/sdv/data_tunnel/BnAgentService.h>
#include <aidl/google/sdv/gateway/PublicKey.h>
#include <aidl/google/sdv/gateway/data_tunnel/ClientDescriptor.h>
#include <aidl/google/sdv/gateway/data_tunnel/PublicationDescriptor.h>
#include <aidl/google/sdv/gateway/service_discovery/PublisherUnitMetadata.h>
#include <aidl/google/sdv/gateway/service_discovery/UnitType.h>
#include <gmock/gmock.h>
#include <utils/RefBase.h>

namespace android::sdv::gateway {
namespace test {

class MockDataTunnelAgentService :
      public aidl::google::sdv::data_tunnel::BnAgentService,
      public virtual android::RefBase {
public:
    MockDataTunnelAgentService() = default;
    virtual ~MockDataTunnelAgentService() = default;

    MOCK_METHOD(ndk::ScopedAStatus, Connect,
                (int64_t in_sid, aidl::google::sdv::data_tunnel::ClientDescriptor* out_client_desc),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, RegisterPublication,
                (const aidl::google::sdv::service_discovery::common::RegistrationToken&
                         in_registration_token,
                 (const ::aidl::android::hardware::common::fmq::MQDescriptor<
                         int8_t, ::aidl::android::hardware::common::fmq::UnsynchronizedWrite>&)
                         in_mq_desc,
                 aidl::google::sdv::data_tunnel::PublicationDescriptor* out_publication_descriptor),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, DestroyPublication, (int32_t in_publication_id), (override));

    MOCK_METHOD(ndk::ScopedAStatus, SubscribeToPublication,
                (const aidl::google::sdv::identity::UnitIdentifier& in_unit_identifier,
                 aidl::google::sdv::data_tunnel::PublicationDescriptor* out_publication_descriptor),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, SubscribeToPublicationExtended,
                (const aidl::google::sdv::data_tunnel::SubscriptionParams& in_params,
                 aidl::google::sdv::data_tunnel::SubscriptionResult* out_result),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, UnsubscribeFromPublication, (int32_t in_publication_id),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, GetLastPublicationMessage,
                (const aidl::google::sdv::identity::UnitIdentifier& in_unit_identifier,
                 std::vector<uint8_t>* out_message),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, GetLastChannelMessage,
                (const ::aidl::google::sdv::service_discovery::common::UnitType& in_unitType,
                 const std::string& in_channelName, std::vector<uint8_t>* out_message),
                (override));
};

}  // namespace test
}  // namespace android::sdv::gateway
