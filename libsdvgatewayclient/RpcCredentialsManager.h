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

#include "AuthoritiesListenerImpl.h"
#include "Conversion.h"
#include "NotificationExecutor.h"
#include "libsdvgatewayclient.h"

#include <aidl/google/sdv/ca/ICertificateAuthority.h>
#include <aidl/google/sdv/identity/ServiceFqin.h>
#include <android/binder_auto_utils.h>
#include <android/binder_manager.h>

#include <atomic>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

#include <sdv/sdv_comms.hpp>
#include <sdv/status.hpp>

namespace android::sdv::gateway::client {

class RpcCredentialsManager final {
public:
    static ::sdv::SdvResult<std::unique_ptr<RpcCredentialsManager>> Create(
            std::shared_ptr<NotificationExecutor> notificationExecutor,
            const sdv_comms::SdvComms& sdvComms);
    ~RpcCredentialsManager();

    bool isUseInsecureRpc() const;

    void setClientNotificationCallback(ASDVGateway_ClientNotificationCallback callback,
                                       void* userData);

    ::sdv::SdvStatus createRpcCredentials(std::optional<std::string> subjectAlternativeName,
                                          std::optional<std::string> vmName,
                                          ASDVGateway_RpcCredentials_t** outRpcCredentialsConfig);

    void deleteRpcCredentials(ASDVGateway_RpcCredentials_t* rpcCredentials);

private:
    struct RpcCredentialsEntry;
    struct OnAuthoritiesChangedState;

    RpcCredentialsManager();
    ::sdv::SdvStatus init(std::shared_ptr<NotificationExecutor> notificationExecutor,
                          const sdv_comms::SdvComms& sdvComms);

    static void onAuthoritiesChanged(std::weak_ptr<OnAuthoritiesChangedState> cbState,
                                     const std::string& authoritiesListPem);

    std::mutex mMutex;
    std::unordered_map<ASDVGateway_RpcCredentials_t*, std::unique_ptr<RpcCredentialsEntry>>
            mRpcCredentials;

    std::shared_ptr<aidl::google::sdv::ca::ICertificateAuthority> mCertificateAuthority;
    std::shared_ptr<AuthoritiesListenerImpl> mAuthoritiesListener;

    std::shared_ptr<OnAuthoritiesChangedState> mOnAuthoritiesChangedState;
};

}  // namespace android::sdv::gateway::client
