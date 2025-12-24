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

#include "StatusWithErrorMsg.h"
#include "libsdvgatewayclient.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <vector>

namespace android::sdv::gateway::client {
namespace test {

class SdvGatewayNullClientTest : public ::testing::Test {
protected:
    // Dummy callback that does nothing.
    static void noOpClientNotificationCallback(
            ASDVGateway_ClientNotificationType_t /*notificationType*/, void* /*userData*/) {}
    static void noOpSubscriptionNotificationCallback(
            const ASDVGateway_SubscriptionNotificationData_t* /*notification*/,
            void* /*userData*/) {}
    static void noOpServiceUnitChangeListenerCallback(
            ASDVGateway_ServiceUnitChangeEventType /*eventType*/,
            const ASDVGateway_ServiceUnitDefinition* /*serviceUnitDefinition*/,
            void* /*userData*/) {}
    static void noOpFetchServiceUnitsCallback(
            const ASDVGateway_ServiceUnitDefinition* /*serviceUnitDefinition*/,
            void* /*userData*/) {}

    ASDVGateway_Client* mNullClient{nullptr};
};

TEST_F(SdvGatewayNullClientTest, NewFailsWhenClientPointerIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode = ASDVGateway_Client_new(nullptr, &status);

    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "outClient is null");
}

TEST_F(SdvGatewayNullClientTest, DeleteFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode = ASDVGateway_Client_delete(mNullClient, &status);

    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, SetClientNotificationCallbackFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_setClientNotificationCallback(mNullClient,
                                                             /* callback */ nullptr,
                                                             /* userData */ nullptr, &status);

    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, DeleteRpcCredentialsDoesNotCrashWhenClientIsNull) {
    // This function returns void and doesn't take a status object.
    // We call it to ensure it doesn't crash with a null client.
    ASDVGateway_Client_deleteRpcCredentials(mNullClient, /* rpcCredentials */ nullptr);
    // No direct status assertion possible, test passes if it doesn't crash.
}

TEST_F(SdvGatewayNullClientTest, InitCommsFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_initComms(mNullClient, /* initCommsParams */ nullptr, &status);

    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, GetOwnServiceFqinFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_getOwnServiceFqin(mNullClient, /* outServiceFqin */ nullptr,
                                                 &status);

    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, GetOwnServiceFqinAsStringFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_getOwnServiceFqinAsString(mNullClient,
                                                         /* maxFqinAsStringSizeBytes */ 0,
                                                         /* outFqinAsString */ nullptr, &status);

    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, IsRpcAvailableReturnsFalseWhenClientIsNull) {
    EXPECT_FALSE(ASDVGateway_Client_isRpcAvailable(mNullClient));
}

TEST_F(SdvGatewayNullClientTest,
       IsProcessBoundToSdvRpcNetworkInterfaceReturnsFalseWhenClientIsNull) {
    EXPECT_FALSE(ASDVGateway_Client_isProcessBoundToSdvRpcNetworkInterface(mNullClient));
}

TEST_F(SdvGatewayNullClientTest, UnbindProcessFromSdvRpcNetworkInterfaceFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_unbindProcessFromSdvRpcNetworkInterface(mNullClient, &status);

    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, BindProcessToSdvRpcNetworkInterfaceFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_bindProcessToSdvRpcNetworkInterface(mNullClient, &status);

    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, VerifyRpcClientAuthorizationFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_verifyRpcClientAuthorization(mNullClient,
                                                            /* clientSubjectAlternativeName */
                                                            nullptr,
                                                            /* clientSubjectAlternativeNameSize */
                                                            0,
                                                            /* clientFqinHeader */ nullptr,
                                                            /* clientFqinHeaderSize */ 0,
                                                            /* serviceUnitName */ nullptr,
                                                            /* serviceUnitNameSize */ 0, &status);

    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, CreateServiceFqinFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_createServiceFqin(mNullClient,
                                                 /* serviceFqin */ nullptr,
                                                 /* serviceFqinSize */ 0,
                                                 /* outServiceFqin */ nullptr, &status);

    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest,
       ServiceUnitDefinitionGetServiceUnitIdentifierFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(mNullClient,
                                                                       /* serviceUnitDefinition */
                                                                       nullptr,
                                                                       /* outServiceUnitIdentifier
                                                                        */
                                                                       nullptr, &status);
    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, ServiceUnitDefinitionGetUnitTypeFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_ServiceUnitDefinition_getUnitType(mNullClient,
                                                          /* serviceUnitDefinition */ nullptr,
                                                          /* outUnitType */ nullptr, &status);
    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest,
       ServiceUnitDefinitionHasServerUnitMetadataReturnsFalseWhenClientIsNull) {
    EXPECT_FALSE(ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata(mNullClient,
                                                                         /* serviceUnitDefinition */
                                                                         nullptr));
}

TEST_F(SdvGatewayNullClientTest,
       ServiceUnitDefinitionHasPublisherUnitMetadataReturnsFalseWhenClientIsNull) {
    EXPECT_FALSE(
            ASDVGateway_ServiceUnitDefinition_hasPublisherUnitMetadata(mNullClient,
                                                                       /* serviceUnitDefinition */
                                                                       nullptr));
}

TEST_F(SdvGatewayNullClientTest,
       ServiceUnitDefinitionGetValueHolderSizeBytesFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_ServiceUnitDefinition_getValueHolderSizeBytes(mNullClient,
                                                                      /* serviceUnitDefinition */
                                                                      nullptr,
                                                                      /* outValueHolderSize */
                                                                      nullptr, &status);
    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, ServiceUnitDefinitionGetValueHolderBufferFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_ServiceUnitDefinition_getValueHolderBuffer(mNullClient,
                                                                   /* serviceUnitDefinition */
                                                                   nullptr,
                                                                   /* maxValueHolderBufferSize */ 0,
                                                                   /* outValueHolder */ nullptr,
                                                                   &status);
    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, ServiceUnitDefinitionGetServerUnitMetadataFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_ServiceUnitDefinition_getServerUnitMetadata(mNullClient,
                                                                    /* serviceUnitDefinition */
                                                                    nullptr,
                                                                    /* outServerUnitMetadata */
                                                                    nullptr, &status);
    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest,
       ServiceUnitDefinitionGetPublisherUnitMetadataFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadata(
                    mNullClient,
                    /* serviceUnitDefinition */
                    nullptr, /* outPublisherUnitMetadata
                              */
                    nullptr, &status);
    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, RegisterListenerForServiceUnitChangeByTypeFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_registerListenerForServiceUnitChangeByType(mNullClient,
                                                                          /* unitType */ nullptr,
                                                                          /* listenerCallback */
                                                                          nullptr,
                                                                          /* userData */ nullptr,
                                                                          /* outListenerHandle */
                                                                          nullptr, &status);

    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest,
       UnregisterListenerForServiceUnitChangeByTypeFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_unregisterListenerForServiceUnitChangeByType(mNullClient,
                                                                            /* listenerHandle */
                                                                            nullptr, &status);

    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, RegisterListenerForServiceUnitChangeByNameFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_registerListenerForServiceUnitChangeByName(mNullClient,
                                                                          /* unitName */ nullptr,
                                                                          /* listenerCallback */
                                                                          nullptr,
                                                                          /* userData */ nullptr,
                                                                          /* outListenerHandle */
                                                                          nullptr, &status);
    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest,
       UnregisterListenerForServiceUnitChangeByNameFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_unregisterListenerForServiceUnitChangeByName(mNullClient,
                                                                            /* listenerHandle */
                                                                            nullptr, &status);
    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, FetchServiceUnitsByTypeFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_fetchServiceUnitsByType(mNullClient, /* unitType */ nullptr,
                                                       /* callback */ nullptr,
                                                       /* userData */ nullptr, &status);
    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, FetchServiceUnitsByNameFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_fetchServiceUnitsByName(mNullClient, /* unitName */ nullptr,
                                                       /* callback */ nullptr,
                                                       /* userData */ nullptr, &status);
    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, RpcCredentialsFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_rpcCredentials(mNullClient, /* outRpcCredentials */ nullptr,
                                              &status);
    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, RegisterRpcServerFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_registerRpcServer(mNullClient, /* registerRpcServerParams */ nullptr,
                                                 &status);
    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, UnregisterRpcServerFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_unregisterRpcServer(mNullClient,
                                                   /* unregisterRpcServerParams */ nullptr,
                                                   &status);
    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, FindRpcServerByNameFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_findRpcServerByName(mNullClient,
                                                   /* findRpcServerByNameParams */ nullptr,
                                                   /* outSocketAddress */ nullptr,
                                                   /* outRpcCredentials */ nullptr, &status);
    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, CreatePublicationFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_createPublication(mNullClient, /* createPublicationParams */ nullptr,
                                                 /* outPublicationMetadata */ nullptr, &status);
    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, DestroyPublicationFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_destroyPublication(mNullClient, 0, &status);
    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, SubscribeToPublicationByNameFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_subscribeToPublicationByName(mNullClient,
                                                            /* subscribeToPublicationByNameParams */
                                                            nullptr, /* options */ nullptr,
                                                            /* notificationCallback */ nullptr,
                                                            /* notificationCallbackUserData */
                                                            nullptr,
                                                            /* outPublicationMetadata */ nullptr,
                                                            &status);
    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, SetNotificationCallbackForPublicationIdFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_setNotificationCallbackForPublicationId(
                    mNullClient, 0,
                    /* notificationCallback */
                    nullptr,
                    /* notificationCallbackUserData
                     */
                    nullptr, &status);
    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, UnsubscribeFromPublicationFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_unsubscribeFromPublication(mNullClient, 0, &status);
    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, AvailableToReadFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_availableToRead(mNullClient, 0, /* outAvailableToRead */ nullptr,
                                               &status);
    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, ReadAvailableMessagesFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_readAvailableMessages(mNullClient, 0,
                                                     /* destMessagesBuffer */ nullptr,
                                                     /* destMessagesBufferMaxSize */ 0,
                                                     /* outActualMessageCount */ nullptr, &status);
    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, ReadLatestAvailableMessagesFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_readLatestAvailableMessages(mNullClient, 0,
                                                           /* destMessagesBuffer */ nullptr,
                                                           /* destMessagesBufferMaxSize */ 0,
                                                           /* outActualMessageCount */ nullptr,
                                                           &status);
    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

TEST_F(SdvGatewayNullClientTest, PublishMessagesFailsWhenClientIsNull) {
    StatusWithErrorMsg status;
    ASDVGateway_StatusCode_t statusCode =
            ASDVGateway_Client_publishMessages(mNullClient, /* srcMessagesBuffer */ nullptr,
                                               /* srcMessagesBufferSize */ 0,
                                               /* destPublicationId */ 0, &status);
    EXPECT_EQ(statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_EQ(status.statusCode, ASDVGateway_StatusCode_INVALID_ARGUMENT);
    EXPECT_STREQ(status.errorMessage, "client is null");
}

}  // namespace test
}  // namespace android::sdv::gateway::client
