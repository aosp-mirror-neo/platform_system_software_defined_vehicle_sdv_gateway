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

#include <aidl/google/sdv/ca/BnCertificateAuthority.h>
#include <gmock/gmock.h>
#include <utils/RefBase.h>

namespace android::sdv::gateway {
namespace test {

class MockCertificateAuthority :
      public aidl::google::sdv::ca::BnCertificateAuthority,
      public virtual android::RefBase {
public:
    MockCertificateAuthority() = default;
    virtual ~MockCertificateAuthority() = default;

    MOCK_METHOD(ndk::ScopedAStatus, requestCertification,
                (const std::string& request, std::string* outResult), (override));

    MOCK_METHOD(ndk::ScopedAStatus, addAuthoritiesListener,
                (const std::shared_ptr<aidl::google::sdv::ca::IAuthoritiesListener>& listener),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, removeAuthoritiesListener,
                (const std::shared_ptr<aidl::google::sdv::ca::IAuthoritiesListener>& listener),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, isEnabled, (bool* _aidl_return), (override));
};

}  // namespace test
}  // namespace android::sdv::gateway
