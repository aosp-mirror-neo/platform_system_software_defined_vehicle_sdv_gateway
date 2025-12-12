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

#include "IdentityVerifierImpl.h"

#include "SdvGatewayResult.h"

#include <android-base/logging.h>
#include <android/binder_manager.h>
#include <cutils/multiuser.h>
#include <log/log.h>

#include <string_view>

using aidl::google::sdv::gateway::SdvGatewayStatusCode;
using aidl::google::sdv::identity::LocalServiceFqin;
using aidl::google::sdv::identity::ProcessIdentifier;
using aidl::google::sdv::packagemanagerproxy::IPackageManagerProxy;
using ndk::ScopedAStatus;

namespace android::sdv::gateway {

void IdentityVerifierImpl::init() {
    if (mPmProxyService == nullptr) {
        mPmProxyService =
                IPackageManagerProxy::fromBinder(ndk::SpAIBinder(AServiceManager_waitForService(
                        "google.sdv.packagemanagerproxy.IPackageManagerProxy/default")));
    }
}

bool IdentityVerifierImpl::checkNameInAllowlist(const std::string& packageName,
                                                const ProcessIdentifier& identifier) const {
    if (mConfig.allowedNativePackagename().empty()) {
        ALOGW("Allowed native package name list is empty.");
    }

    const auto packageNamePrefix =
            std::string_view(packageName.begin(), packageName.begin() + packageName.rfind('.'));
    for (const auto& [allowedUid, allowedPackageNames] : mConfig.allowedNativePackagename()) {
        if (allowedUid != -1 && allowedUid != identifier.uid) {
            continue;
        }
        for (const auto& allowedName : allowedPackageNames) {
            if (allowedName.ends_with(kWildcardSuffix)) {
                const auto allowedPrefix =
                        std::string_view(allowedName.begin(),
                                         allowedName.end() - kWildcardSuffix.size());
                if (packageNamePrefix == allowedPrefix) {
                    ALOGI("Package name %s is accepted (has prefix %s).", packageName.c_str(),
                          allowedName.c_str());
                    return true;
                }
            } else {
                if (packageName == allowedName) {
                    ALOGI("Package name %s is accepted (equals to %s)", packageName.c_str(),
                          allowedName.c_str());
                    return true;
                }
            }
        }
    }

    ALOGE("Package name %s is not allowed for native binaries.", packageName.c_str());
    return false;
}

SdvGatewayResult IdentityVerifierImpl::verifyFqinForProcess(const LocalServiceFqin& fqin,
                                                            const ProcessIdentifier& identifier,
                                                            bool* outResult) const {
    if (mPmProxyService == nullptr) {
        return SdvGatewayResult::
                failure(SdvGatewayStatusCode::INTERNAL,
                        "IdentityVerifierImpl has no connection to PackageManager.");
    }
    if (outResult == nullptr) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INVALID_ARGUMENT,
                                         "outResult cannot be null.");
    }
    *outResult = false;
    if (fqin.sdvPackageName.empty()) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INVALID_ARGUMENT,
                                         "SdvPackageName must be provided.");
    }
    if (fqin.sdvPackageName.find('.') == std::string::npos) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INVALID_ARGUMENT,
                                         "SdvPackageName is illegal.");
    }

    std::vector<int32_t> uids = {static_cast<int32_t>(identifier.uid)};
    std::vector<std::string> fetchedNames;
    if (auto status = mPmProxyService->getNamesForUids(uids, &fetchedNames); !status.isOk()) {
        return SdvGatewayResult::failure(SdvGatewayStatusCode::INTERNAL,
                                         "Failed to get the package name with exception " +
                                                 std::to_string(status.getExceptionCode()) +
                                                 ", error " +
                                                 std::to_string(status.getServiceSpecificError()) +
                                                 ", message " + status.getMessage());
    }
    if (fetchedNames.size() != 1) {
        return SdvGatewayResult::
                failure(SdvGatewayStatusCode::INTERNAL,
                        "Package manager fetched incorrect number of package names " +
                                std::to_string(fetchedNames.size()) +
                                " for calling application with uid " + std::to_string(uids[0]) +
                                ", cannot init comms!");
    }
    ALOGI("Package name provided = %s, package name fetched = %s", fqin.sdvPackageName.c_str(),
          fetchedNames[0].c_str());

    if (fetchedNames[0].empty()) {
        ALOGI("PackageManager null string package name indicates a call from a native service with "
              "permissions, using the provided package name");
        *outResult = checkNameInAllowlist(fqin.sdvPackageName, identifier);
    } else if (fetchedNames[0].starts_with(kSharedUidPackagePrefix)) {
        // getNamesForUids returns the shared UID string identifier prefixed by "shared:" when the
        // application uses a shared UID.
        const std::string& sharedUserIdName = fetchedNames[0];

        // The package manager API returns uids composed of a userId and appId:
        // uid=userId|appId. Comparing the uid returned by package manager API and the caller's
        // uid requires the same userId to be set for both uids.
        const userid_t userId = multiuser_get_user_id(identifier.uid);
        int32_t packageUid = 0;
        if (auto status = mPmProxyService->getPackageUid(fqin.sdvPackageName, /*flags=*/0, userId,
                                                         &packageUid);
            !status.isOk()) {
            return SdvGatewayResult::failure(SdvGatewayStatusCode::INTERNAL,
                                             "Failed to get the package UID with exception " +
                                                     std::to_string(status.getExceptionCode()) +
                                                     ", error " +
                                                     std::to_string(
                                                             status.getServiceSpecificError()) +
                                                     ", message " + status.getMessage());
        }
        if (identifier.uid != packageUid) {
            std::stringstream ss;
            ss << "Caller UID: " << identifier.uid << " does not match UID: " << packageUid
               << " of package: " << fqin.sdvPackageName << ", user: " << sharedUserIdName;
            ALOGE("%s", ss.str().c_str());
        }

        *outResult = (identifier.uid == packageUid);
    } else {
        *outResult = (fqin.sdvPackageName == fetchedNames[0]);
    }

    return SdvGatewayResult::ok();
}

}  // namespace android::sdv::gateway
