// Copyright 2024 Google LLC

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
