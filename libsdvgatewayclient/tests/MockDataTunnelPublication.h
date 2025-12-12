// Copyright 2024 Google LLC

#pragma once

#include <aidl/google/sdv/gateway/IDataTunnelPublication.h>
#include <aidl/google/sdv/gateway/data_tunnel/PublicationDescriptor.h>
#include <aidl/google/sdv/gateway/service_discovery/PublisherUnitMetadata.h>
#include <gmock/gmock.h>

#include <memory>

namespace android::sdv::gateway::client {
namespace test {

class MockDataTunnelPublication : public aidl::google::sdv::gateway::IDataTunnelPublication {
public:
    MockDataTunnelPublication() = default;
    virtual ~MockDataTunnelPublication() = default;

    MOCK_METHOD(ndk::ScopedAStatus, takeOwnershipOfPublicationDescriptor,
                (aidl::google::sdv::gateway::data_tunnel::PublicationDescriptor *
                 outPublicationDescriptor),
                (override));
    MOCK_METHOD(ndk::ScopedAStatus, getMetadata,
                (aidl::google::sdv::gateway::service_discovery::PublisherUnitMetadata *
                 outPublisherUnitMetadata),
                (override));
    MOCK_METHOD(ndk::ScopedAStatus, closeOrDestroy, (), (override));

    MOCK_METHOD(ndk::ScopedAStatus, getInterfaceVersion, (int32_t* _aidl_return), (override));
    MOCK_METHOD(ndk::ScopedAStatus, getInterfaceHash, (std::string * _aidl_return), (override));

protected:
    MOCK_METHOD(ndk::SpAIBinder, asBinder, (), (override));
    MOCK_METHOD(bool, isRemote, (), (override));
};

}  // namespace test
}  // namespace android::sdv::gateway::client
