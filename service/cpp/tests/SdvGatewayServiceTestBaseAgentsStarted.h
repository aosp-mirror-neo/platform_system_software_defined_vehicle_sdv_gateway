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
