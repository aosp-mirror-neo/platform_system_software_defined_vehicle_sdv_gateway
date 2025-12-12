// Copyright 2025 Google LLC

#include "SdvGatewayServiceTestBaseAgentsStarted.h"

namespace android::sdv::gateway {
namespace test {

/**
 * Base class for tests that use a new client.
 */
void SdvGatewayServiceTestBaseAgentsStarted::SetUp() {
    SdvGatewayServiceTestBase::SetUp();

    startAgentsAndGateway();
    mSdvGateway = waitForSdvGateway();
}

void SdvGatewayServiceTestBaseAgentsStarted::TearDown() {
    SdvGatewayServiceTestBase::TearDown();
}

}  // namespace test
}  // namespace android::sdv::gateway
