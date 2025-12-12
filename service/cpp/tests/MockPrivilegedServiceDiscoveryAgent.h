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

#include <aidl/google/sdv/privileged/service_discovery/BnPrivilegedServiceDiscoveryAgent.h>
#include <gmock/gmock.h>
#include <utils/RefBase.h>

namespace android::sdv::gateway {
namespace test {

class MockPrivilegedServiceDiscoveryAgent :
      public aidl::google::sdv::privileged::service_discovery::BnPrivilegedServiceDiscoveryAgent,
      public virtual android::RefBase {
public:
    MockPrivilegedServiceDiscoveryAgent() = default;
    virtual ~MockPrivilegedServiceDiscoveryAgent() = default;

    MOCK_METHOD(ndk::ScopedAStatus, fetchServiceUnitsByTypeForProcess,
                (const aidl::google::sdv::service_discovery::common::UnitType& in_unitType,
                 const std::shared_ptr<aidl::google::sdv::service_discovery::discovery::
                                               IServiceUnitFetchListener>& in_listener,
                 const aidl::google::sdv::identity::ProcessIdentifier& in_process_identifier));

    MOCK_METHOD(
            ndk::ScopedAStatus, fetchServiceUnitsByNameForProcess,
            (const aidl::google::sdv::service_discovery::discovery::UnitNameParameters& in_query,
             const std::shared_ptr<
                     aidl::google::sdv::service_discovery::discovery::IServiceUnitFetchListener>&
                     in_listener,
             const aidl::google::sdv::identity::ProcessIdentifier& in_process_identifier));

    MOCK_METHOD(
            ndk::ScopedAStatus, getServiceUnitForProcess,
            (const aidl::google::sdv::identity::ServiceFqin& in_fqin,
             const std::string& in_unitName,
             const aidl::google::sdv::identity::ProcessIdentifier& in_process_identifier,
             std::optional<aidl::google::sdv::service_discovery::discovery::ServiceUnitDefinition>*
                     _aidl_return),
            (override));

    MOCK_METHOD(ndk::ScopedAStatus, registerServiceUnitChangeListenerByTypeForProcess,
                (const aidl::google::sdv::service_discovery::common::UnitType& in_unitType,
                 const std::shared_ptr<aidl::google::sdv::service_discovery::discovery::
                                               IServiceUnitChangeListener>& in_listener,
                 const aidl::google::sdv::identity::ProcessIdentifier& in_process_identifier),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, unregisterServiceUnitChangeListenerByTypeForProcess,
                (const aidl::google::sdv::service_discovery::common::UnitType& in_unitType,
                 const std::shared_ptr<aidl::google::sdv::service_discovery::discovery::
                                               IServiceUnitChangeListener>& in_listener,
                 const aidl::google::sdv::identity::ProcessIdentifier& in_process_identifier),
                (override));

    MOCK_METHOD(
            ndk::ScopedAStatus, registerServiceUnitChangeListenerByNameForProcess,
            (const aidl::google::sdv::service_discovery::discovery::UnitNameParameters& in_query,
             const std::shared_ptr<
                     aidl::google::sdv::service_discovery::discovery::IServiceUnitChangeListener>&
                     in_listener,
             const aidl::google::sdv::identity::ProcessIdentifier& in_process_identifier),
            (override));

    MOCK_METHOD(
            ndk::ScopedAStatus, unregisterServiceUnitChangeListenerByNameForProcess,
            (const aidl::google::sdv::service_discovery::discovery::UnitNameParameters& in_query,
             const std::shared_ptr<
                     aidl::google::sdv::service_discovery::discovery::IServiceUnitChangeListener>&
                     in_listener,
             const aidl::google::sdv::identity::ProcessIdentifier& in_process_identifier),
            (override));

    MOCK_METHOD(ndk::ScopedAStatus, unregisterServiceUnitChangeListenerForProcess,
                (const std::shared_ptr<aidl::google::sdv::service_discovery::discovery::
                                               IServiceUnitChangeListener>& in_listener,
                 const aidl::google::sdv::identity::ProcessIdentifier& in_process_identifier),
                (override));
};

}  // namespace test
}  // namespace android::sdv::gateway
