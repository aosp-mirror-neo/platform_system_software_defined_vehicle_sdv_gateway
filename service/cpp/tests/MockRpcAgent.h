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
