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
