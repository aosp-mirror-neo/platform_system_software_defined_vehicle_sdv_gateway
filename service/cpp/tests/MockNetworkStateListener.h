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
