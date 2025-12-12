// Copyright 2025 Google LLC

#include "IdentityVerifier.h"

namespace google::sdv::gateway {

using ::android::base::Error;
using ::android::base::Result;
using ::ndk::ScopedAStatus;

using aidl::google::sdv::identity::LocalServiceFqin;
using aidl::google::sdv::identity::ProcessIdentifier;

std::shared_ptr<IdentityVerifier> IdentityVerifier::sIdentityVerifier;

Result<std::shared_ptr<IdentityVerifier>> IdentityVerifier::startService(
        std::shared_ptr<android::sdv::gateway::IdentityVerifierImpl> impl) {
    if (sIdentityVerifier != nullptr) {
        return Error(::android::INVALID_OPERATION) << "Cannot start service more than once";
    }
    std::shared_ptr<IdentityVerifier> service = SharedRefBase::make<IdentityVerifier>(impl);
    sIdentityVerifier = service;

    return sIdentityVerifier;
}

void IdentityVerifier::terminateService() {
    if (sIdentityVerifier != nullptr) {
        sIdentityVerifier->terminate();
        sIdentityVerifier = nullptr;
    }
}

void IdentityVerifier::terminate() {}

ScopedAStatus IdentityVerifier::verifyFqinForProcess(const LocalServiceFqin& fqin,
                                                     const ProcessIdentifier& identifier,
                                                     bool* outResult) {
    return mIdentityVerifierImpl->verifyFqinForProcess(fqin, identifier, outResult)
            .toScopedAStatus();
}

}  // namespace google::sdv::gateway
