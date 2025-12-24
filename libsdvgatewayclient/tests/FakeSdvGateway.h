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
