// Copyright 2025 Google LLC

#pragma once

#include <aidl/google/sdv/privileged/gatewaynetworking/INetworkStateListener.h>
#include <gmock/gmock.h>

namespace android::sdv::gateway {
namespace test {

class MockNetworkStateListener :
      public aidl::google::sdv::privileged::gatewaynetworking::INetworkStateListener {
public:
    MockNetworkStateListener() = default;
    virtual ~MockNetworkStateListener() = default;

    MOCK_METHOD(ndk::ScopedAStatus, onSdvNetworkHandleChanged, (int64_t value), (override));
    MOCK_METHOD(ndk::ScopedAStatus, onCarPowerStateChanged,
                (aidl::google::sdv::privileged::gatewaynetworking::CarPowerState value),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, getInterfaceVersion, (int32_t* _aidl_return), (override));
    MOCK_METHOD(ndk::ScopedAStatus, getInterfaceHash, (std::string * _aidl_return), (override));

protected:
    MOCK_METHOD(ndk::SpAIBinder, asBinder, (), (override));
    MOCK_METHOD(bool, isRemote, (), (override));
};

}  // namespace test
}  // namespace android::sdv::gateway
