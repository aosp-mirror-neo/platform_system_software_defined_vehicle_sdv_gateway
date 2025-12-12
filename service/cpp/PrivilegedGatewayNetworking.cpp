// Copyright 2023 Google LLC

#define LOG_TAG "SdvGateway"

#include "PrivilegedGatewayNetworking.h"

#include <android-base/logging.h>
#include <android/binder_ibinder.h>
#include <android/binder_manager.h>
#include <android/binder_status.h>
#include <log/log.h>
#include <utils/Errors.h>

namespace google::sdv::gateway {

namespace {

using ::aidl::google::sdv::privileged::gatewaynetworking::BnPrivilegedGatewayNetworking;
using ::aidl::google::sdv::privileged::gatewaynetworking::CarPowerState;
using ::aidl::google::sdv::privileged::gatewaynetworking::INetworkStateListener;
using ::android::base::Error;
using ::android::base::Result;
using ::android::sdv::gateway::SdvGatewayContextImpl;
using ::ndk::ScopedAStatus;

}  // namespace

std::shared_ptr<PrivilegedGatewayNetworking>
        PrivilegedGatewayNetworking::sPrivilegedGatewayNetworking = nullptr;

PrivilegedGatewayNetworking::PrivilegedGatewayNetworking(
        std::shared_ptr<SdvGatewayContextImpl> gatewayContext) :
      mGatewayContext(gatewayContext) {}

Result<std::shared_ptr<PrivilegedGatewayNetworking>> PrivilegedGatewayNetworking::startService(
        std::shared_ptr<SdvGatewayContextImpl> gatewayContext) {
    if (sPrivilegedGatewayNetworking != nullptr) {
        return Error(::android::INVALID_OPERATION) << "Cannot start service more than once";
    }
    std::shared_ptr<PrivilegedGatewayNetworking> service =
            SharedRefBase::make<PrivilegedGatewayNetworking>(gatewayContext);
    const auto ret = service->init();
    if (!ret.ok()) {
        return Error(ret.error().code())
                << "Failed to start PrivilegedGatewayNetworking service: " << ret.error();
    }
    sPrivilegedGatewayNetworking = service;

    return sPrivilegedGatewayNetworking;
}

void PrivilegedGatewayNetworking::terminateService() {
    if (sPrivilegedGatewayNetworking != nullptr) {
        sPrivilegedGatewayNetworking->terminate();
        sPrivilegedGatewayNetworking = nullptr;
    }
}

Result<void> PrivilegedGatewayNetworking::init() {
    if (mGatewayContext == nullptr) {
        return Error()
                << "Failed to init PrivilegedGatewayNetworking due to missing gateway context";
    }

    const auto instanceName = std::string(IPrivilegedGatewayNetworking::descriptor) + "/default";
    const binder_exception_t err =
            AServiceManager_addService(this->asBinder().get(), instanceName.data());
    if (err != EX_NONE) {
        return Error(err) << "Failed to add IPrivilegedGatewayNetworking to ServiceManager";
    }

    return {};
}

void PrivilegedGatewayNetworking::terminate() {}

ScopedAStatus PrivilegedGatewayNetworking::getRpcNetworkInterfaceName(std::string* outValue) {
    return mGatewayContext->getRpcNetworkInterfaceName(outValue).toScopedAStatus();
}

ScopedAStatus PrivilegedGatewayNetworking::setRpcNetworkHandle(int64_t networkHandle) {
    auto setHandleResult = mGatewayContext->setRpcNetworkHandle(networkHandle);
    return setHandleResult.toScopedAStatus();
}

ScopedAStatus PrivilegedGatewayNetworking::onCarPowerStateChanged(CarPowerState newState) {
    return mGatewayContext->onCarPowerStateChanged(newState).toScopedAStatus();
};

ScopedAStatus PrivilegedGatewayNetworking::registerNetworkStateListener(
        const std::shared_ptr<INetworkStateListener>& listener) {
    return mGatewayContext->registerNetworkStateListener(listener).toScopedAStatus();
};

ScopedAStatus PrivilegedGatewayNetworking::setNetworkServiceWatcher(
        const ndk::SpAIBinder& linkToDeath) {
    return mGatewayContext->setNetworkServiceWatcher(linkToDeath).toScopedAStatus();
};

}  // namespace google::sdv::gateway
