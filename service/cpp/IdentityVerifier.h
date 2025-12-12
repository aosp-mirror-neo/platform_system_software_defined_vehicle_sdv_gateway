// Copyright 2025 Google LLC

#pragma once

#include "IdentityVerifierImpl.h"
#include "SdvGatewaySessionImpl.h"

#include <aidl/google/sdv/identity/LocalServiceFqin.h>
#include <aidl/google/sdv/identity/ProcessIdentifier.h>
#include <aidl/google/sdv/identity/internal/BnIdentityVerifier.h>
#include <android-base/result.h>

#include <memory>

namespace google::sdv::gateway {

class IdentityVerifier : public aidl::google::sdv::identity::internal::BnIdentityVerifier {
public:
    static ::android::base::Result<std::shared_ptr<IdentityVerifier>> startService(
            std::shared_ptr<android::sdv::gateway::IdentityVerifierImpl> impl);
    static void terminateService();

    ~IdentityVerifier() override = default;

    ndk::ScopedAStatus verifyFqinForProcess(
            const aidl::google::sdv::identity::LocalServiceFqin& fqin,
            const aidl::google::sdv::identity::ProcessIdentifier& identifier,
            bool* outResult) override;

private:
    friend class ndk::SharedRefBase;
    IdentityVerifier(std::shared_ptr<android::sdv::gateway::IdentityVerifierImpl> impl) :
          mIdentityVerifierImpl(impl) {}
    void terminate();

    static std::shared_ptr<IdentityVerifier> sIdentityVerifier;

    std::shared_ptr<android::sdv::gateway::IdentityVerifierImpl> mIdentityVerifierImpl;
};

}  // namespace google::sdv::gateway
