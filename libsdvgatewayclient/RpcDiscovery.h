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

#include "RpcCredentialsManager.h"
#include "libsdvgatewayclient.h"

#include <aidl/google/sdv/rpc/IRpcAgent.h>
#include <android/binder_auto_utils.h>

#include <atomic>
#include <memory>
#include <vector>

#include <sdv/sdv_comms.hpp>

namespace android::sdv::gateway::client {

class RpcDiscovery {
public:
    /**
     * Creates an instance of RpcDiscovery.
     *
     * \param[in] rpcCredentialsManager Reference to the RpcCredentialsManager used to create RPC
     * credentials for discovered servers.
     * \param[in] sdvComms Reference to the SdvComms instance used for service discovery lookups.
     * \param[in] rpcAgent IRpcAgent AIDL binder interface
     * \return SdvResult containing a unique_ptr to RpcDiscovery on success, or an SdvStatus error.
     */
    static ::sdv::SdvResult<std::unique_ptr<RpcDiscovery>> Create(
            RpcCredentialsManager& rpcCredentialsManager, const sdv_comms::SdvComms& sdvComms,
            std::shared_ptr<aidl::google::sdv::rpc::IRpcAgent> rpcAgent);
    ~RpcDiscovery() = default;

    RpcDiscovery(const RpcDiscovery&) = delete;
    RpcDiscovery& operator=(const RpcDiscovery&) = delete;
    RpcDiscovery(RpcDiscovery&&) = delete;
    RpcDiscovery& operator=(RpcDiscovery&&) = delete;

    /**
     * Implementation of ASDVGateway_Client_findRpcServerByName.
     *
     * Finds an RPC server and returns its socket address and credentials information.
     *
     * \param[in] findRpcServerByNameParams containing the package, service bundle, and service unit
     * name for the RPC server to locate.
     * \param[out] outSocketAddress points to a structure owned by the caller where the socket
     * address should be stored.
     * \param[out] outRpcCredentials points to a pointer where a handle owned by the client with the
     * RPC credentials should be stored or null if an insecure channel should be used. The caller
     * must call 'ASDVGateway_Client_deleteRpcCredentials' to delete the credentials when no longer
     * needed.  Must not be null.
     * \return a success status code or the failure code in case of error.
     */
    ::sdv::SdvStatus findRpcServerByName(
            const ASDVGateway_FindRpcServerByNameParams_t* findRpcServerByNameParams,
            ASDVGateway_SocketAddress_t* outSocketAddress,
            ASDVGateway_RpcCredentials_t** outRpcCredentials);

    /**
     * Implementation of ASDVGateway_Client_findRpcServerByNameWithFd.
     *
     * Finds an RPC server, creates a network connection to it, and returns a file descriptor for
     * the connection and the server's credential information.
     *
     * \param[in] findRpcServerByNameParams containing the package, service bundle, and service unit
     * name for the RPC server to locate.
     * \param[out] outSocketFileDescriptor points to the variable where the client socket fd
     * should be stored. The socket fd is used by the caller to create the client channel to the RPC
     * server. Can't be null.
     * \param[out] outRpcCredentials points to a pointer where a handle owned by the client with the
     * RPC credentials should be stored or null if an insecure channel should be used. The caller
     * must call 'ASDVGateway_Client_deleteRpcCredentials' to delete the credentials when no longer
     * needed. Must not be null.
     * \return a success status code or the failure code in case of error.
     */
    ::sdv::SdvStatus findRpcServerByNameWithFd(
            const ASDVGateway_FindRpcServerByNameParams_t* findRpcServerByNameParams,
            int32_t* outSocketFileDescriptor, ASDVGateway_RpcCredentials_t** outRpcCredentials);

private:
    RpcDiscovery(RpcCredentialsManager& rpcCredentialsManager, const sdv_comms::SdvComms& sdvComms,
                 std::shared_ptr<aidl::google::sdv::rpc::IRpcAgent> rpcAgent);

    ::sdv::SdvResult<sdv_comms::id::UnitIdentifier> findRpcServer(
            const ASDVGateway_FindRpcServerByNameParams_t* findRpcServerByNameParams);

    RpcCredentialsManager& mRpcCredentialsManager;
    const sdv_comms::SdvComms& mSdvComms;

    std::shared_ptr<aidl::google::sdv::rpc::IRpcAgent> mRpcAgent;
};

}  // namespace android::sdv::gateway::client
