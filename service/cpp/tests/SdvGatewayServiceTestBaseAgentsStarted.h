// Copyright 2025 Google LLC
#include "SdvGatewayServiceTestBase.h"

#include <aidl/google/sdv/gateway/ISdvGateway.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <memory>

namespace android::sdv::gateway {
namespace test {

class SdvGatewayServiceTestBaseAgentsStarted : public virtual SdvGatewayServiceTestBase {
protected:
    void SetUp() override;
    void TearDown() override;

    std::shared_ptr<aidl::google::sdv::gateway::ISdvGateway> mSdvGateway;
};

}  // namespace test
}  // namespace android::sdv::gateway
