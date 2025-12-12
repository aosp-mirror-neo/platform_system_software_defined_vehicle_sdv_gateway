// Copyright 2024 Google LLC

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
