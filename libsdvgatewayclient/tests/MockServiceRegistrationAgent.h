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

#include <aidl/google/sdv/service_discovery/discovery/BnServiceRegistrationAgent.h>
#include <gmock/gmock.h>
#include <utils/RefBase.h>

namespace android::sdv::gateway {
namespace test {

class MockServiceRegistrationAgent :
      public aidl::google::sdv::service_discovery::discovery::BnServiceRegistrationAgent,
      public virtual android::RefBase {
public:
    MockServiceRegistrationAgent() = default;
    virtual ~MockServiceRegistrationAgent() = default;

    MOCK_METHOD(ndk::ScopedAStatus, registerServiceUnit,
                (const std::string& in_serviceUnitName,
                 const aidl::google::sdv::service_discovery::common::UnitType& in_unitType,
                 const aidl::google::sdv::service_discovery::common::AccessControl& in_acls,
                 const aidl::google::sdv::service_discovery::common::metadata::ApplicationMetadata&
                         in_appMetadata,
                 aidl::google::sdv::service_discovery::common::RegistrationToken* _aidl_return),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, unregisterServiceUnit, (const std::string& in_serviceUnitName),
                (override));
};

}  // namespace test
}  // namespace android::sdv::gateway
