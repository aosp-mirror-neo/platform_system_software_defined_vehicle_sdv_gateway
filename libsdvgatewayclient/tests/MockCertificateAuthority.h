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

namespace android::sdv::gateway::client {
namespace test {

class CertificateAuthority : public aidl::google::sdv::ca::BnCertificateAuthority {
public:
    CertificateAuthority() = default;
    virtual ~CertificateAuthority() = default;

    MOCK_METHOD(ndk::ScopedAStatus, requestCertification,
                (const std::string& in_request, std::string* _aidl_return), (override));
    MOCK_METHOD(ndk::ScopedAStatus, addAuthoritiesListener,
                (const std::shared_ptr<::aidl::google::sdv::ca::IAuthoritiesListener>& in_listener),
                (override));
    MOCK_METHOD(ndk::ScopedAStatus, removeAuthoritiesListener,
                (const std::shared_ptr<::aidl::google::sdv::ca::IAuthoritiesListener>& in_listener),
                (override));
    MOCK_METHOD(ndk::ScopedAStatus, isEnabled, (bool* _aidl_return), (override));
};

}  // namespace test
}  // namespace android::sdv::gateway::client