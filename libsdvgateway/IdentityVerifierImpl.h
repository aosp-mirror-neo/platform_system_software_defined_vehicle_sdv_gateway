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

#include "SdvGatewayConfig.h"
#include "SdvGatewayResult.h"

#include <aidl/google/sdv/identity/LocalServiceFqin.h>
#include <aidl/google/sdv/identity/ProcessIdentifier.h>
#include <aidl/google/sdv/packagemanagerproxy/IPackageManagerProxy.h>

#include <memory>
#include <string>

namespace android::sdv::gateway {

class IdentityVerifierImpl {
public:
    IdentityVerifierImpl(
            SdvGatewayConfig config,
            std::shared_ptr<aidl::google::sdv::packagemanagerproxy::IPackageManagerProxy>
                    pmProxyService) noexcept :
          mConfig(config), mPmProxyService(pmProxyService) {}

    /**
     * Initializes the IdentityVerifier for handling FQIN verification.
     *
     * This must be called before calling verifyFqinForProcess, and should be called when the
     * service starts.
     */
    void init();

    /**
     * Verifies the FQIN and for the given process identifier.
     *
     * This method is designed to be the implementation of
     * google.sdv.identity.internal.IIdentityVerifier.verifyFqinForProcess.
     */
    SdvGatewayResult verifyFqinForProcess(
            const aidl::google::sdv::identity::LocalServiceFqin& fqin,
            const aidl::google::sdv::identity::ProcessIdentifier& identifier,
            bool* outResult) const;

private:
    bool checkNameInAllowlist(
            const std::string& packageName,
            const aidl::google::sdv::identity::ProcessIdentifier& identifier) const;

    constexpr static std::string kSharedUidPackagePrefix = "shared:";
    constexpr static std::string kWildcardSuffix = ".*";

    SdvGatewayConfig mConfig;
    std::shared_ptr<aidl::google::sdv::packagemanagerproxy::IPackageManagerProxy> mPmProxyService;
};

}  // namespace android::sdv::gateway
