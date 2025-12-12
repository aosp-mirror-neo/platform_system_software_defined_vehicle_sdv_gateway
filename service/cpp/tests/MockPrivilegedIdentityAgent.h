// Copyright 2024 Google LLC

#pragma once

#include <aidl/google/sdv/privileged/identity/BnPrivilegedIdentityAgent.h>
#include <gmock/gmock.h>
#include <utils/RefBase.h>

namespace android::sdv::gateway {
namespace test {

class MockPrivilegedIdentityAgent :
      public aidl::google::sdv::privileged::identity::BnPrivilegedIdentityAgent,
      public virtual android::RefBase {
public:
    MockPrivilegedIdentityAgent() = default;
    virtual ~MockPrivilegedIdentityAgent() = default;

    MOCK_METHOD(ndk::ScopedAStatus, createIdentityForProcess,
                (const aidl::google::sdv::identity::ServiceIdentity::EcPublicKey& in_publicKey,
                 const aidl::google::sdv::identity::ServiceFqin& in_fqin,
                 const ndk::SpAIBinder& in_linkToDeath,
                 const aidl::google::sdv::identity::ProcessIdentifier& in_process_identifier,
                 aidl::google::sdv::identity::ServiceIdentity* _aidl_return),
                (override));
};

}  // namespace test
}  // namespace android::sdv::gateway
