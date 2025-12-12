// Copyright 2024 Google LLC

#pragma once

#include "SdvGatewayContextImpl.h"

#include <aidl/google/sdv/gateway/BnSdvGateway.h>
#include <android-base/result.h>

#include <memory>
#include <string>

namespace google::sdv::gateway {

// SDV Gateway on IVI service implementation.
// The SDV Gateway on IVI works with SDV Comms components brought up to run on
// IVI's runtime and enables calling applications and services to communicate with remote
// services using SDV Service Discovery (SDV-SD), SDV RPC and SDV Data Tunnel (SDV-DT),
//
// This class overrides the ISdvGateway.aidl specific methods.
class SdvGateway final : public aidl::google::sdv::gateway::BnSdvGateway {
public:
    static ::android::base::Result<std::shared_ptr<SdvGateway>> startService(
            std::shared_ptr<android::sdv::gateway::SdvGatewayContextImpl> gatewayContext);
    static void terminateService();

    ndk::ScopedAStatus getVersion(std::string* _aidl_return) override;
    ndk::ScopedAStatus createSession(
            std::shared_ptr<aidl::google::sdv::gateway::ISdvGatewaySession>* _aidl_return) override;

private:
    friend class ndk::SharedRefBase;

    SdvGateway(std::shared_ptr<android::sdv::gateway::SdvGatewayContextImpl> gatewayContext);
    ::android::base::Result<void> init();
    void terminate();

    static std::shared_ptr<SdvGateway> sSdvGateway;

    std::shared_ptr<android::sdv::gateway::SdvGatewayContextImpl> mGatewayContext;
};

}  // namespace google::sdv::gateway
