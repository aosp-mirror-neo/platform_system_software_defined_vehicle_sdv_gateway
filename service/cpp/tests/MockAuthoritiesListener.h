// Copyright 2025 Google LLC

#pragma once

#include <aidl/google/sdv/gateway/ca/BnAuthoritiesListener.h>
#include <gmock/gmock.h>
#include <utils/RefBase.h>

namespace android::sdv::gateway {
namespace test {
class MockAuthoritiesListener :
      public aidl::google::sdv::gateway::ca::BnAuthoritiesListener,
      public virtual android::RefBase {
public:
    MockAuthoritiesListener() = default;
    virtual ~MockAuthoritiesListener() = default;

    MOCK_METHOD(ndk::ScopedAStatus, onAuthoritiesChanged, (const std::string& authoritiesListPem),
                (override));
};
}  // namespace test
}  // namespace android::sdv::gateway