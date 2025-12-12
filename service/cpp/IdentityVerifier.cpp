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
