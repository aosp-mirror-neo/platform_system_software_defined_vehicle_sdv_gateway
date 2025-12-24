/*
 * Copyright (C) 2026 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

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
