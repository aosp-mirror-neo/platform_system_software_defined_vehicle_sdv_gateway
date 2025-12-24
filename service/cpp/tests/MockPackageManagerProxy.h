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

#include <aidl/google/sdv/packagemanagerproxy/BnPackageManagerProxy.h>
#include <gmock/gmock.h>
#include <utils/RefBase.h>

namespace android::sdv::gateway {
namespace test {

class MockPackageManagerProxy :
      public aidl::google::sdv::packagemanagerproxy::BnPackageManagerProxy,
      public virtual android::RefBase {
public:
    MockPackageManagerProxy() = default;
    virtual ~MockPackageManagerProxy() = default;

    MOCK_METHOD(ndk::ScopedAStatus, getNamesForUids,
                (const std::vector<int32_t>& uids, std::vector<std::string>* _aidl_return),
                (override));
    MOCK_METHOD(ndk::ScopedAStatus, getPackageUid,
                (const std::string& packageName, int64_t flags, int32_t userId,
                 int32_t* _aidl_return),
                (override));
    MOCK_METHOD(ndk::ScopedAStatus, getVersionCodeForPackage,
                (const std::string& packageName, int64_t* _aidl_return), (override));
};

}  // namespace test
}  // namespace android::sdv::gateway
