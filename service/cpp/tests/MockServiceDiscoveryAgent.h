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

#include <aidl/google/sdv/service_discovery/discovery/BnServiceDiscoveryAgent.h>
#include <gmock/gmock.h>
#include <utils/RefBase.h>

namespace android::sdv::gateway {
namespace test {

namespace {

using aidl::google::sdv::identity::ServiceFqin;
using aidl::google::sdv::service_discovery::common::UnitType;
using aidl::google::sdv::service_discovery::discovery::BnServiceDiscoveryAgent;
using aidl::google::sdv::service_discovery::discovery::IServiceUnitChangeListener;
using aidl::google::sdv::service_discovery::discovery::IServiceUnitFetchListener;
using aidl::google::sdv::service_discovery::discovery::ServiceUnitDefinition;
using aidl::google::sdv::service_discovery::discovery::UnitNameParameters;

}  // namespace

class MockServiceDiscoveryAgent : public BnServiceDiscoveryAgent, public virtual android::RefBase {
public:
    MockServiceDiscoveryAgent() = default;
    virtual ~MockServiceDiscoveryAgent() = default;

    MOCK_METHOD(ndk::ScopedAStatus, listServiceUnitsByType,
                (const UnitType& in_unitType, std::vector<ServiceUnitDefinition>* _aidl_return),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, listServiceUnitsByName,
                (const UnitNameParameters& in_query,
                 std::vector<ServiceUnitDefinition>* _aidl_return),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, fetchServiceUnitsByType,
                (const UnitType& in_unitType,
                 const std::shared_ptr<IServiceUnitFetchListener>& in_listener));

    MOCK_METHOD(ndk::ScopedAStatus, fetchServiceUnitsByName,
                (const UnitNameParameters& in_query,
                 const std::shared_ptr<IServiceUnitFetchListener>& in_listener));

    MOCK_METHOD(ndk::ScopedAStatus, getServiceUnit,
                (const ServiceFqin& in_fqin, const std::string& in_unitName,
                 std::optional<ServiceUnitDefinition>* _aidl_return),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, registerServiceUnitChangeListenerByType,
                (const UnitType& in_unitType,
                 const std::shared_ptr<IServiceUnitChangeListener>& in_listener),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, unregisterServiceUnitChangeListenerByType,
                (const UnitType& in_unitType,
                 const std::shared_ptr<IServiceUnitChangeListener>& in_listener),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, registerServiceUnitChangeListenerByName,
                (const UnitNameParameters& in_query,
                 const std::shared_ptr<IServiceUnitChangeListener>& in_listener),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, unregisterServiceUnitChangeListenerByName,
                (const UnitNameParameters& in_query,
                 const std::shared_ptr<IServiceUnitChangeListener>& in_listener),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, unregisterServiceUnitChangeListener,
                (const std::shared_ptr<IServiceUnitChangeListener>& in_listener), (override));

    MOCK_METHOD(ndk::ScopedAStatus, registerServiceUnitChangeListenerByChannel,
                (const ::aidl::google::sdv::service_discovery::common::UnitType& in_unitType,
                 const std::string& in_channelName,
                 const std::shared_ptr<::aidl::google::sdv::service_discovery::discovery::
                                               IServiceUnitChangeListener>& in_listener),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, unregisterServiceUnitChangeListenerByChannel,
                (const ::aidl::google::sdv::service_discovery::common::UnitType& in_unitType,
                 const std::string& in_channelName,
                 const std::shared_ptr<::aidl::google::sdv::service_discovery::discovery::
                                               IServiceUnitChangeListener>& in_listener),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, fetchPublishersByChannelName,
                (const std::string& in_channelName,
                 const std::shared_ptr<aidl::google::sdv::service_discovery::discovery::
                                               IServiceUnitFetchListener>& in_listener),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, listChannels,
                (const std::shared_ptr<
                        ::aidl::google::sdv::service_discovery::discovery::IChannelFetchListener>&
                         in_listener),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, listChannelsByType,
                (const aidl::google::sdv::service_discovery::common::UnitType& in_unitType,
                 const std::shared_ptr<
                         ::aidl::google::sdv::service_discovery::discovery::IChannelFetchListener>&
                         in_listener),
                (override));
};

}  // namespace test
}  // namespace android::sdv::gateway
