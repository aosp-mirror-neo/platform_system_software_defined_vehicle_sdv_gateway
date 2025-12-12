// Copyright 2024 Google LLC

#pragma once

#include <aidl/google/sdv/authz/IAuthzService.h>
#include <gmock/gmock.h>

namespace android::sdv::gateway::client {
namespace test {

class MockAuthzService : public aidl::google::sdv::authz::IAuthzService {
public:
    MockAuthzService() = default;
    virtual ~MockAuthzService() = default;

    MOCK_METHOD(ndk::ScopedAStatus, isAuthorized,
                (const aidl::google::sdv::identity::ServiceFqin& subject,
                 const aidl::google::sdv::identity::ServiceFqin& object,
                 const std::string& objectServiceUnitName, bool* _aidl_return),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, isAuthorizedForChannel,
                (const ::aidl::google::sdv::identity::ServiceFqin& in_subject,
                 const std::string& in_channel_name,
                 const ::aidl::google::sdv::service_discovery::common::UnitType& in_unit_type,
                 bool* _aidl_return),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, getInterfaceVersion, (int32_t* _aidl_return), (override));
    MOCK_METHOD(ndk::ScopedAStatus, getInterfaceHash, (std::string * _aidl_return), (override));

protected:
    MOCK_METHOD(ndk::SpAIBinder, asBinder, (), (override));
    MOCK_METHOD(bool, isRemote, (), (override));
};

}  // namespace test
}  // namespace android::sdv::gateway::client
