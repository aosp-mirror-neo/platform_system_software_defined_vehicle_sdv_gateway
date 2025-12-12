// Copyright 2024 Google LLC

#include "CommStackForGateway.h"

#include <android-base/logging.h>
#include <android/binder_manager.h>

namespace android::sdv::gateway {
namespace {
using aidl::google::sdv::authz::IAuthzService;
using aidl::google::sdv::ca::ICertificateAuthority;
using aidl::google::sdv::data_tunnel::IAgentService;
using aidl::google::sdv::identity::IIdentityAgent;
using aidl::google::sdv::privileged::identity::IPrivilegedIdentityAgent;
using aidl::google::sdv::privileged::service_discovery::IPrivilegedServiceDiscoveryAgent;
using aidl::google::sdv::privileged::service_discovery::IPrivilegedServiceRegistrationAgent;
using aidl::google::sdv::rpc::IRpcAgent;
using aidl::google::sdv::service_discovery::discovery::IServiceDiscoveryAgent;
using aidl::google::sdv::service_discovery::discovery::IServiceRegistrationAgent;
using ndk::SpAIBinder;
}  // namespace

template <typename ServiceType>
std::shared_ptr<ServiceType> waitForService() {
    std::string serviceName = ServiceType::descriptor;
    serviceName += "/default";
    SpAIBinder serviceBinder(AServiceManager_waitForService(serviceName.data()));
    auto service = ServiceType::fromBinder(serviceBinder);
    CHECK(service != nullptr) << " Can't fetch service " << serviceName;
    return service;
}

void CommStackForGateway::waitForServices() {
    if (serviceRegistrationAgent == nullptr) {
        serviceRegistrationAgent = waitForService<IServiceRegistrationAgent>();
    }
    if (serviceDiscoveryAgent == nullptr) {
        serviceDiscoveryAgent = waitForService<IServiceDiscoveryAgent>();
    }
    if (privilegedServiceDiscoveryAgent == nullptr) {
        privilegedServiceDiscoveryAgent = waitForService<IPrivilegedServiceDiscoveryAgent>();
    }
    if (identityAgent == nullptr) {
        identityAgent = waitForService<IIdentityAgent>();
    }
    if (rpcAgent == nullptr) {
        rpcAgent = waitForService<IRpcAgent>();
    }
    if (privilegedIdentityAgent == nullptr) {
        privilegedIdentityAgent = waitForService<IPrivilegedIdentityAgent>();
    }
    if (privilegedServiceRegistrationAgent == nullptr) {
        privilegedServiceRegistrationAgent = waitForService<IPrivilegedServiceRegistrationAgent>();
    }
    if (dataTunnelAgent == nullptr) {
        dataTunnelAgent = waitForService<IAgentService>();
    }
    if (certificateAuthority == nullptr) {
        certificateAuthority = waitForService<ICertificateAuthority>();
    }
    if (authzService == nullptr) {
        authzService = waitForService<IAuthzService>();
    }
}

}  // namespace android::sdv::gateway
