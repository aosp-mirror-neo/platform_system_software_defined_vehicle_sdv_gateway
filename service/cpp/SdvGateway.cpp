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

#define LOG_TAG "SdvGateway"

#include "SdvGateway.h"

#include "SdvGatewaySession.h"
#include "SdvGatewaySessionImpl.h"

#include <android-base/logging.h>
#include <android/binder_ibinder.h>
#include <android/binder_manager.h>
#include <android/binder_status.h>
#include <log/log.h>
#include <utils/Errors.h>

namespace google::sdv::gateway {

namespace {

using ::aidl::google::sdv::gateway::ISdvGateway;
using ::aidl::google::sdv::gateway::ISdvGatewaySession;
using ::android::base::Error;
using ::android::base::Result;
using ::android::sdv::gateway::SdvGatewayContextImpl;
using ::android::sdv::gateway::SdvGatewaySessionImpl;
using ::ndk::ScopedAStatus;

}  // namespace

std::shared_ptr<SdvGateway> SdvGateway::sSdvGateway = nullptr;

SdvGateway::SdvGateway(std::shared_ptr<SdvGatewayContextImpl> gatewayContext) :
      mGatewayContext(gatewayContext) {}

Result<std::shared_ptr<SdvGateway>> SdvGateway::startService(
        std::shared_ptr<SdvGatewayContextImpl> gatewayContext) {
    if (sSdvGateway != nullptr) {
        return Error(::android::INVALID_OPERATION) << "Cannot start service more than once";
    }
    std::shared_ptr<SdvGateway> service = SharedRefBase::make<SdvGateway>(gatewayContext);
    const auto ret = service->init();
    if (!ret.ok()) {
        return Error(ret.error().code()) << "Failed to start SdvGateway service: " << ret.error();
    }
    sSdvGateway = service;

    return sSdvGateway;
}

void SdvGateway::terminateService() {
    if (sSdvGateway != nullptr) {
        sSdvGateway->terminate();
        sSdvGateway = nullptr;
    }
}

Result<void> SdvGateway::init() {
    if (mGatewayContext == nullptr) {
        return Error() << "Failed to init ISdvGateway due to missing gateway context";
    }

    const auto instanceName = std::string(ISdvGateway::descriptor) + "/default";
    const binder_exception_t err =
            AServiceManager_addService(this->asBinder().get(), instanceName.data());
    if (err != EX_NONE) {
        return Error(err) << "Failed to add ISdvGateway to ServiceManager";
    }

    return {};
}

void SdvGateway::terminate() {}

ScopedAStatus SdvGateway::getVersion(std::string* _aidl_return) {
    *_aidl_return = SdvGatewaySessionImpl::getVersion();
    return ScopedAStatus::ok();
}

ScopedAStatus SdvGateway::createSession(std::shared_ptr<ISdvGatewaySession>* _aidl_return) {
    auto session = SharedRefBase::make<SdvGatewaySession>(
            std::make_unique<SdvGatewaySessionImpl>(mGatewayContext));
    *_aidl_return = session;
    return ScopedAStatus::ok();
}

}  // namespace google::sdv::gateway
