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

#include <aidl/google/sdv/privileged/identity/BnPrivilegedIdentityAgent.h>
#include <gmock/gmock.h>
#include <utils/RefBase.h>

namespace android::sdv::gateway {
namespace test {

class MockPrivilegedIdentityAgent :
      public aidl::google::sdv::privileged::identity::BnPrivilegedIdentityAgent,
      public virtual android::RefBase {
public:
    MockPrivilegedIdentityAgent() = default;
    virtual ~MockPrivilegedIdentityAgent() = default;

    MOCK_METHOD(ndk::ScopedAStatus, createIdentityForProcess,
                (const aidl::google::sdv::identity::ServiceIdentity::EcPublicKey& in_publicKey,
                 const aidl::google::sdv::identity::ServiceFqin& in_fqin,
                 const ndk::SpAIBinder& in_linkToDeath,
                 const aidl::google::sdv::identity::ProcessIdentifier& in_process_identifier,
                 aidl::google::sdv::identity::ServiceIdentity* _aidl_return),
                (override));
};

}  // namespace test
}  // namespace android::sdv::gateway
