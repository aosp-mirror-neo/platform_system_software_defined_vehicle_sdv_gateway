// Copyright 2024 Google LLC

#pragma once

#include <aidl/google/sdv/gateway/BnSdvGateway.h>
#include <aidl/google/sdv/gateway/ISdvGatewaySession.h>
#include <gmock/gmock.h>
#include <utils/RefBase.h>

namespace android::sdv::gateway::client {
namespace test {

// Fake ISdvGateway AIDL service implementation that can be registered with the fake service
// manager.
class FakeSdvGateway :
      public aidl::google::sdv::gateway::BnSdvGateway,
      public virtual android::RefBase {
public:
    FakeSdvGateway() = default;
    virtual ~FakeSdvGateway() = default;

    ndk::ScopedAStatus getVersion(std::string* outResult) override {
        *outResult = "1.0";
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus createSession(
            std::shared_ptr<aidl::google::sdv::gateway::ISdvGatewaySession>* outResult) override {
        *outResult = mSession;
        return ndk::ScopedAStatus::ok();
    }

    std::shared_ptr<aidl::google::sdv::gateway::ISdvGatewaySession> mSession;

private:
    friend class ndk::SharedRefBase;
};

}  // namespace test
}  // namespace android::sdv::gateway::client
