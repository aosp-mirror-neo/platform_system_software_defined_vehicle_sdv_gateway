// Copyright 2025 Google LLC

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