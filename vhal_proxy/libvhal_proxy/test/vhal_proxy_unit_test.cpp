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

#include "vhal_proxy_unit_test.h"

#include "MockLibsdvgatewayclient.h"
#include "libsdvgatewayclient.h"

#include <string>

namespace {
using ::android::sdv::gateway::client::test::MockLibSdvgatewayClient;
using ::testing::_;
using ::testing::DoAll;
using ::testing::Eq;
using ::testing::Return;
using ::testing::SetArgPointee;
using ::testing::StrEq;
}  // namespace

namespace android::sdv::gateway {
namespace test {
void VhalProxyUnitTest::SetUp() {
    MockLibSdvgatewayClient::instance =
            std::make_unique<testing::StrictMock<MockLibSdvgatewayClient>>();
    client = reinterpret_cast<ASDVGateway_Client*>(0x4242);
}

void VhalProxyUnitTest::TearDown() {
    MockLibSdvgatewayClient::reset();
}

void VhalProxyUnitTest::setupSuccessfulCallForCreatePublication(const std::string& unit_name,
                                                                const int publicationId,
                                                                const uint32_t messageSize,
                                                                const uint32_t messageCount) {
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_createPublication(
                        client,
                        testing::Pointee(
                                AllOf(Field(&ASDVGateway_CreatePublicationParams_t::serviceUnitName,
                                            StrEq(unit_name)))),
                        _,  // outPublicationMetadata
                        _   // outStatus
                        ))
            .WillOnce(
                    DoAll(SetArgPointee<2>(
                                  ASDVGateway_PublicationMetadata_t{.publicationId = publicationId,
                                                                    .messageSizeBytes = messageSize,
                                                                    .messageCount = messageCount}),
                          SetArgPointee<3>(ASDVGateway_Status_t{ASDVGateway_StatusCode_OK}),
                          Return(ASDVGateway_StatusCode_OK)));
}

void VhalProxyUnitTest::setupFailedCallsForCreatePublication(const std::string& unit_name) {
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_createPublication(
                        client,
                        testing::Pointee(
                                AllOf(Field(&ASDVGateway_CreatePublicationParams_t::serviceUnitName,
                                            StrEq(unit_name)))),
                        _,  // outPublicationMetadata
                        _   // outStatus
                        ))
            .WillOnce(DoAll(
                    // Use Invoke + lambda to modify the outStatus's statusCode member (avoids
                    // copy issues with the StatusWithErrorMsg that VHAL uses to wrap the
                    // responses from the SDV Gateway client)
                    testing::Invoke([](const ASDVGateway_Client*,
                                       const ASDVGateway_CreatePublicationParams_t*,
                                       const ASDVGateway_PublicationMetadata_t*,
                                       ASDVGateway_Status_t* outStatusPtr  // Capture the
                                                                           // outStatus pointer
                                    ) {
                        // Set the outStatus to an error for each call
                        if (outStatusPtr) {
                            outStatusPtr->statusCode = ASDVGateway_StatusCode_INTERNAL;
                            const std::string errorMessage =
                                    "ASDVGateway_Client_createPublication failed with INTERNAL "
                                    "error";
                            SetField(outStatusPtr->errorMessage, errorMessage, errorMessage.size());
                        }
                    }),
                    Return(ASDVGateway_StatusCode_INTERNAL)));
}

void VhalProxyUnitTest::setupSuccessfulCallForSubscribeToPublication(
        std::string sdv_vm_name, std::string package_name, std::string service_bundle_name,
        std::string service_unit_name) {
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_subscribeToPublicationByName(
                        client,
                        testing::Pointee(
                                AllOf(Field(&ASDVGateway_SubscribeToPublicationByNameParams_t::
                                                    sdvVmName,
                                            StrEq(sdv_vm_name)),
                                      Field(&ASDVGateway_SubscribeToPublicationByNameParams_t::
                                                    packageName,
                                            StrEq(package_name)),
                                      Field(&ASDVGateway_SubscribeToPublicationByNameParams_t::
                                                    serviceBundleName,
                                            StrEq(service_bundle_name)),
                                      Field(&ASDVGateway_SubscribeToPublicationByNameParams_t::
                                                    serviceUnitName,
                                            StrEq(service_unit_name)))),
                        _,  // options
                        _,  // notificationCallback
                        _,  // notificationCallbackUserData
                        _,  // outPublicationMetadata
                        _   // outStatus
                        ))
            .WillOnce(DoAll(Return(ASDVGateway_StatusCode_OK)));
}

void VhalProxyUnitTest::setupFailedCallsForSubscribeToPublication(std::string sdv_vm_name,
                                                                  std::string package_name,
                                                                  std::string service_bundle_name,
                                                                  std::string service_unit_name) {
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_subscribeToPublicationByName(
                        client,
                        testing::Pointee(
                                AllOf(Field(&ASDVGateway_SubscribeToPublicationByNameParams_t::
                                                    sdvVmName,
                                            StrEq(sdv_vm_name)),
                                      Field(&ASDVGateway_SubscribeToPublicationByNameParams_t::
                                                    packageName,
                                            StrEq(package_name)),
                                      Field(&ASDVGateway_SubscribeToPublicationByNameParams_t::
                                                    serviceBundleName,
                                            StrEq(service_bundle_name)),
                                      Field(&ASDVGateway_SubscribeToPublicationByNameParams_t::
                                                    serviceUnitName,
                                            StrEq(service_unit_name)))),
                        _,  // options
                        _,  // notificationCallback
                        _,  // notificationCallbackUserData
                        _,  // outPublicationMetadata
                        _   // outStatus
                        ))
            .WillOnce(DoAll(
                    // Use Invoke + lambda to modify the outStatus's statusCode member (avoids
                    // copy issues with the StatusWithErrorMsg that VHAL uses to wrap the
                    // responses from the SDV Gateway client)
                    testing::Invoke([](const ASDVGateway_Client*,
                                       const ASDVGateway_SubscribeToPublicationByNameParams_t*,
                                       const ASDVGateway_Subscriber_Options_t*,
                                       ASDVGateway_SubscriptionNotificationCallback, void*,
                                       ASDVGateway_PublicationMetadata_t*,
                                       ASDVGateway_Status_t* outStatusPtr  // Capture the
                                                                           // outStatuspointer
                                    ) {
                        // Set the outStatus to an error for each call
                        if (outStatusPtr) {
                            outStatusPtr->statusCode = ASDVGateway_StatusCode_INTERNAL;
                            const std::string errorMessage = "ASDVGateway_Client_"
                                                             "subscribeToPublicationByName "
                                                             "failed with INTERNAL error";
                            SetField(outStatusPtr->errorMessage, errorMessage, errorMessage.size());
                        }
                    }),
                    Return(ASDVGateway_StatusCode_INTERNAL)));
}

void VhalProxyUnitTest::setupSuccessfulCallForPublishMessages(const int publicationId) {
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_publishMessages(client,             // client
                                                   _,                  // srcMessagesBuffer
                                                   _,                  // srcMessagesBufferSize
                                                   Eq(publicationId),  // destPublicationId
                                                   _                   // out status
                                                   ))
            .WillOnce(DoAll(Return(ASDVGateway_StatusCode_OK)));
}

void VhalProxyUnitTest::setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName(
        std::string sdv_vm_name, std::string package_name, std::string service_bundle_name,
        std::string service_unit_name) {
    EXPECT_CALL(*MockLibSdvgatewayClient::instance,
                ASDVGateway_Client_registerListenerForServiceUnitChangeByName(
                        client,
                        testing::Pointee(
                                AllOf(Field(&ASDVGateway_UnitNameDiscoveryArgs_t::sdvVmName,
                                            StrEq(sdv_vm_name)),
                                      Field(&ASDVGateway_UnitNameDiscoveryArgs_t::packageName,
                                            StrEq(package_name)),
                                      Field(&ASDVGateway_UnitNameDiscoveryArgs_t::serviceBundleName,
                                            StrEq(service_bundle_name)),
                                      Field(&ASDVGateway_UnitNameDiscoveryArgs_t::serviceUnitName,
                                            StrEq(service_unit_name)))),
                        _,                   // ASDVGateway_ServiceUnitChangeListenerCallback
                        _,                   // userData
                        testing::NotNull(),  // outListenerHandle
                        _                    // outStatus
                        ))
            .WillOnce(DoAll(Return(ASDVGateway_StatusCode_OK)));
}

void VhalProxyUnitTest::SetField(char* dest_field, const std::string& value, size_t N) {
    strncpy(dest_field, value.data(), N - 1);
    dest_field[N - 1] = '\0';
}

const std::string VhalProxyUnitTest::kDefaultConfigDir = android::base::GetExecutableDirectory();

const std::string VhalProxyUnitTest::kSdvVmName = "";
const std::string VhalProxyUnitTest::kPackageName = "com.android.sdv.sample.vhal_tests";
const std::string VhalProxyUnitTest::kServiceBundleName = "VHALUnitTest";
const std::string VhalProxyUnitTest::kServiceUnitName =
        "sdv-sample-vhal-proxy-proxy-range-remaining";
const std::string VhalProxyUnitTest::kServiceInstanceName = "instance1";

const ASDVGateway_ServiceUnitIdentifier_t VhalProxyUnitTest::kServiceUnitIdentifier = [] {
    ASDVGateway_ServiceUnitIdentifier_t id;
    strcpy(id.serviceFqin.packageName, kPackageName.c_str());
    strcpy(id.serviceFqin.serviceBundleName, kServiceBundleName.c_str());
    strcpy(id.serviceFqin.serviceInstanceName, kServiceInstanceName.c_str());
    strcpy(id.serviceUnitName, kServiceUnitName.c_str());
    return id;
}();

}  // namespace test
}  // namespace android::sdv::gateway