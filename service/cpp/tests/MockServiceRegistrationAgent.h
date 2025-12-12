// Copyright 2024 Google LLC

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
