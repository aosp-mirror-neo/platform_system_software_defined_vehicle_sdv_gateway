// Copyright 2024 Google LLC

#pragma once

#include <aidl/google/sdv/gateway/ISdvGatewaySessionListener.h>
#include <gmock/gmock.h>

namespace android::sdv::gateway {
namespace test {

class MockSdvGatewaySessionListener :
      public aidl::google::sdv::gateway::ISdvGatewaySessionListener {
public:
    MockSdvGatewaySessionListener() = default;
    virtual ~MockSdvGatewaySessionListener() = default;

    MOCK_METHOD(ndk::ScopedAStatus, onEvent,
                (aidl::google::sdv::gateway::ISdvGatewaySessionListener::EventType eventType),
                (override));

    MOCK_METHOD(ndk::ScopedAStatus, getInterfaceVersion, (int32_t* _aidl_return), (override));
    MOCK_METHOD(ndk::ScopedAStatus, getInterfaceHash, (std::string * _aidl_return), (override));

protected:
    MOCK_METHOD(ndk::SpAIBinder, asBinder, (), (override));
    MOCK_METHOD(bool, isRemote, (), (override));
};

}  // namespace test
}  // namespace android::sdv::gateway
