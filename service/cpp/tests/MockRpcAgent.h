// Copyright 2024 Google LLC

#pragma once

#include <aidl/google/sdv/rpc/BnRpcAgent.h>
#include <aidl/google/sdv/service_discovery/common/RegistrationToken.h>
#include <gmock/gmock.h>
#include <utils/RefBase.h>

namespace android::sdv::gateway {
namespace test {

class MockRpcAgent : public aidl::google::sdv::rpc::BnRpcAgent, public virtual android::RefBase {
public:
    MockRpcAgent() = default;
    virtual ~MockRpcAgent() = default;

    MOCK_METHOD(ndk::ScopedAStatus, registerServer,
                (const aidl::google::sdv::service_discovery::common::RegistrationToken&,
                 ndk::ScopedFileDescriptor*),
                (override));
    MOCK_METHOD(ndk::ScopedAStatus, registerServerPort,
                (const aidl::google::sdv::service_discovery::common::RegistrationToken&, int),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, getFdConnection,
                (int64_t, const std::string&, ndk::ScopedFileDescriptor*), (override));
    MOCK_METHOD(ndk::ScopedAStatus, getAddressConnection,
                (int64_t, const std::string&, std::string*), (override));
    MOCK_METHOD(ndk::ScopedAStatus, getNetworkInterfaceName, (std::string*), (override));
};

}  // namespace test
}  // namespace android::sdv::gateway
