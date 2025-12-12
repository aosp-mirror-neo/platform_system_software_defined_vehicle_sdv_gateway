// Copyright 2024 Google LLC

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
