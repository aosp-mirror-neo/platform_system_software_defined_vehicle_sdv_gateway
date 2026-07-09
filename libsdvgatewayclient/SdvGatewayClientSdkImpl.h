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

#include "NotificationExecutor.h"
#include "PublicationManager.h"
#include "RpcCredentialsManager.h"
#include "RpcDiscovery.h"
#include "SubscriptionManager.h"
#include "libsdvgatewayclient.h"

#include <android/binder_auto_utils.h>
#include <android/binder_manager.h>

#include <atomic>
#include <functional>
#include <memory>
#include <string>

#include <sdv/sdv_comms.hpp>
#include <sdv/status.hpp>

// SDK-based implementations of ASDVGateway_Client initialization and self-identity functions.

struct ASDVGateway_Client {
public:
    ASDVGateway_Client() :
          mNotificationExecutor(
                  std::make_shared<android::sdv::gateway::client::NotificationExecutor>()) {}

    ASDVGateway_StatusCode_t init(sdv_comms::SdvComms& sdvComms,
                                  ASDVGateway_Status_t* outStatus = nullptr) const;

    bool isInitialized() const { return mSdvComms != nullptr; }

    sdv_comms::SdvComms* getSdvComms() const { return mSdvComms; }
    android::sdv::gateway::client::PublicationManager* getPubMgr() const { return mPubMgr.get(); }
    android::sdv::gateway::client::SubscriptionManager* getSubMgr() const { return mSubMgr.get(); }
    android::sdv::gateway::client::RpcCredentialsManager* getRpcCredentialsManager() const {
        return mRpcCredentialsManager.get();
    }
    android::sdv::gateway::client::RpcDiscovery* getRpcDiscovery() const {
        return mRpcDiscovery.get();
    }
    std::shared_ptr<android::sdv::gateway::client::NotificationExecutor> getNotificationExecutor()
            const {
        return mNotificationExecutor;
    }

private:
    mutable sdv_comms::SdvComms* mSdvComms = nullptr;
    mutable std::atomic<int32_t> mPublicationIdSeq{0};
    std::shared_ptr<android::sdv::gateway::client::NotificationExecutor> mNotificationExecutor;
    mutable std::unique_ptr<android::sdv::gateway::client::PublicationManager> mPubMgr;
    mutable std::unique_ptr<android::sdv::gateway::client::SubscriptionManager> mSubMgr;
    mutable std::unique_ptr<android::sdv::gateway::client::RpcCredentialsManager>
            mRpcCredentialsManager;
    mutable std::unique_ptr<android::sdv::gateway::client::RpcDiscovery> mRpcDiscovery;
};

namespace android::sdv::gateway::client {

template <typename ServiceType>
::sdv::SdvResult<std::shared_ptr<ServiceType>> waitForService(
        const std::string& instance = "default") {
    std::string serviceName;
    if (instance.find('/') != std::string::npos) {
        serviceName = instance;
    } else {
        serviceName = std::string(ServiceType::descriptor) + "/" + instance;
    }
    if (!AServiceManager_isDeclared(serviceName.c_str())) {
        return android::base::unexpected(::sdv::SdvStatus(::sdv::SdvStatusCode::kFailedPrecondition,
                                                          serviceName + " not declared"));
    }
    ndk::SpAIBinder serviceBinder(AServiceManager_waitForService(serviceName.c_str()));
    if (serviceBinder.get() == nullptr) {
        return android::base::unexpected(::sdv::SdvStatus(::sdv::SdvStatusCode::kUnavailable,
                                                          serviceName + " not available"));
    }
    auto service = ServiceType::fromBinder(serviceBinder);
    if (service == nullptr) {
        return android::base::unexpected(::sdv::SdvStatus(::sdv::SdvStatusCode::kUnavailable,
                                                          serviceName + " not available"));
    }
    return service;
}

// NOTE: This function will eventually move to the Conversion module; putting it there now
// would require adding a new dependency to libsdvgatewayclient (on libsdv_status) that we
// prefer to flag guard along with other changes to how that target builds.
ASDVGateway_StatusCode_t fillStatusIfFirstError(const ::sdv::SdvStatus& sdvStatus,
                                                ASDVGateway_Status_t* outStatus);

::sdv::SdvStatus toSdvStatus(const ndk::ScopedAStatus& binderStatus);

using GetSdvCommsFn = std::function<::sdv::SdvResult<std::reference_wrapper<sdv_comms::SdvComms>>(
        const sdv_comms::id::ServiceFqin&)>;

// Override the SDV Comms retrieval function for use in unit tests.
void OverrideGetSdvCommsFnForTesting(GetSdvCommsFn fn);

ASDVGateway_StatusCode_t InitComms(const ASDVGateway_InitCommsParams_t* initCommsParams,
                                   sdv_comms::SdvComms** outSdvComms,
                                   ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t CreateServiceFqin(const char* serviceFqin, uint32_t serviceFqinSize,
                                           ASDVGateway_ServiceFqin_t* outServiceFqin,
                                           ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t GetOwnServiceFqin(const sdv_comms::SdvComms& sdvComms,
                                           ASDVGateway_ServiceFqin_t* outServiceFqin,
                                           ASDVGateway_Status_t* outStatus);

ASDVGateway_StatusCode_t GetOwnServiceFqinAsString(const sdv_comms::SdvComms& sdvComms,
                                                   uint32_t maxFqinAsStringSizeBytes,
                                                   char* outFqinAsString,
                                                   ASDVGateway_Status_t* outStatus);

}  // namespace android::sdv::gateway::client
