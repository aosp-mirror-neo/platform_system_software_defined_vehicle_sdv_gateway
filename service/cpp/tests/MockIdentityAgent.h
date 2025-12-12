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

#include <aidl/google/sdv/identity/BnIdentityAgent.h>
#include <gmock/gmock.h>
#include <utils/RefBase.h>

namespace android::sdv::gateway {
namespace test {

class MockIdentityAgent :
      public aidl::google::sdv::identity::BnIdentityAgent,
      public virtual android::RefBase {
public:
    MockIdentityAgent() = default;
    virtual ~MockIdentityAgent() = default;

    MOCK_METHOD(ndk::ScopedAStatus, createIdentity,
                (const aidl::google::sdv::identity::ServiceIdentity::EcPublicKey& in_publicKey,
                 const aidl::google::sdv::identity::ServiceFqin& in_fqin,
                 const ::ndk::SpAIBinder& in_linkToDeath,
                 aidl::google::sdv::identity::ServiceIdentity* _aidl_return),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, verifyIdentity,
                (const aidl::google::sdv::identity::ServiceIdentity& in_identity,
                 bool* _aidl_return),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, findIdentityByUid,
                (int64_t in_sid,
                 std::optional<aidl::google::sdv::identity::ServiceIdentity>* _aidl_return),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, findIdentityByName,
                (const aidl::google::sdv::identity::ServiceFqin& in_name,
                 std::optional<aidl::google::sdv::identity::ServiceIdentity>* _aidl_return),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, findIdentityByProcess,
                (const aidl::google::sdv::identity::ProcessIdentifier& in_process_identifier,
                 std::optional<aidl::google::sdv::identity::ServiceIdentity>* _aidl_return),
                (override));
};

}  // namespace test
}  // namespace android::sdv::gateway
