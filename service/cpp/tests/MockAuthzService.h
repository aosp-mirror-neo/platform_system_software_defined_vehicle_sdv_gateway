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

#include <aidl/google/sdv/authz/BnAuthzService.h>
#include <gmock/gmock.h>
#include <utils/RefBase.h>

namespace android::sdv::gateway {
namespace test {

class MockAuthzService :
      public aidl::google::sdv::authz::BnAuthzService,
      public virtual android::RefBase {
public:
    MockAuthzService() = default;
    virtual ~MockAuthzService() = default;

    MOCK_METHOD(ndk::ScopedAStatus, isAuthorized,
                (const aidl::google::sdv::identity::ServiceFqin& subject,
                 const aidl::google::sdv::identity::ServiceFqin& object,
                 const std::string& objectServiceUnitName, bool* _aidl_return),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, isAuthorizedForChannel,
                (const aidl::google::sdv::identity::ServiceFqin& subject,
                 const std::string& channelName,
                 const aidl::google::sdv::service_discovery::common::UnitType& unitType,
                 bool* _aidl_return),
                (override));
};

}  // namespace test
}  // namespace android::sdv::gateway
