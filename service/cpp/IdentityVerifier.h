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
