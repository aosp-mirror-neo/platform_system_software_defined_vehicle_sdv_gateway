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
    /**
     * Creates an instance of RpcCredentialsManager.
     *
     * \param[in] notificationExecutor Shared pointer to NotificationExecutor used to dispatch
     * notifications.
     * \param[in] sdvComms Reference to the SdvComms instance for this process.
     * \return SdvResult containing a unique_ptr to RpcCredentialsManager on success, or an
     * SdvStatus error.
     */
    static ::sdv::SdvResult<std::unique_ptr<RpcCredentialsManager>> Create(
            std::shared_ptr<NotificationExecutor> notificationExecutor,
            const sdv_comms::SdvComms& sdvComms);
    ~RpcCredentialsManager();

    /**
     * Returns true if RPC connections should use insecure credentials.
     *
     * \return true if CA is disabled and insecure RPC is to be used, false otherwise.
     */
    bool isUseInsecureRpc() const;

    /**
     * Sets (or clears) the callback function for receiving notifications that the root certs have
     * changed.
     *
     * \param[in] callback Function to be called when a client notification is available.  May be
     * null to clear an existing callback.
     * \param[in] userData Optional value that will be passed back as a parameter of the callback
     * function.
     */
    void setClientNotificationCallback(ASDVGateway_ClientNotificationCallback callback,
                                       void* userData);

    /**
     * Creates RPC credentials for a target service identified by its FQIN.
     *
     * \param[in] fqin The fully-qualified instance name of the target service.
     * \return SdvResult containing a pointer to ASDVGateway_RpcCredentials_t (or nullptr if
     * insecure RPC is used) on success, or an SdvStatus error.
     */
    ::sdv::SdvResult<ASDVGateway_RpcCredentials_t*> createRpcCredentials(
            const sdv_comms::id::ServiceFqin& fqin);

    /**
     * Implementation of ASDVGateway_Client_deleteRpcCredentials.
     *
     * Deletes the memory backing the RPC credentials owned by the client. The 'rpcCredentials'
     * pointer becomes invalid after this call.
     *
     * \param[in] rpcCredentials Pointer to object owned by the SDV Gateway client to delete.
     */
    void deleteRpcCredentials(ASDVGateway_RpcCredentials_t* rpcCredentials);

    /**
     * Returns the count of credentials in the internal map.
     *
     * \return Number of credentials entries currently stored.
     */
    size_t getCredentialsCount() const;

private:
    struct RpcCredentialsEntry;
    struct OnAuthoritiesChangedState;

    RpcCredentialsManager();
    ::sdv::SdvStatus init(std::shared_ptr<NotificationExecutor> notificationExecutor,
                          const sdv_comms::SdvComms& sdvComms);

    static void onAuthoritiesChanged(std::weak_ptr<OnAuthoritiesChangedState> cbState,
                                     const std::string& authoritiesListPem);

    bool mUseInsecureRpc = false;
    mutable std::mutex mMutex;
    std::unordered_map<ASDVGateway_RpcCredentials_t*, std::unique_ptr<RpcCredentialsEntry>>
            mRpcCredentials;

    std::shared_ptr<aidl::google::sdv::ca::ICertificateAuthority> mCertificateAuthority;
    std::shared_ptr<AuthoritiesListenerImpl> mAuthoritiesListener;

    std::shared_ptr<OnAuthoritiesChangedState> mOnAuthoritiesChangedState;
};

}  // namespace android::sdv::gateway::client
