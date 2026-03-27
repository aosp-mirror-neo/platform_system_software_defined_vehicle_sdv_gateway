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

package google.sdv.gateway.client;

import android.os.RemoteException;

import io.grpc.ManagedChannel;

import java.io.IOException;
import java.util.List;

/**
 * Interface wrapper for {@link SdvGatewayClient} to allow for fake implementations in unit tests.
 */
interface SdvComms {
    Subscription subscribeToPublicationByName(
            String sdvVmName,
            String sdvPackageName,
            String serviceBundleName,
            String serviceUnitName,
            SubscriptionNotificationListener notificationListener,
            boolean fetchLastMessageOnSubscribe)
            throws SdvGatewayRuntimeException;

    AutoCloseable addListenerForServiceUnitChangeByType(
            UnitType unitType, ServiceUnitChangeListener listener)
            throws SdvGatewayRuntimeException;

    interface Subscription {
        public PublisherUnitMetadata getMetadata();

        public byte[] readMessage() throws SdvGatewayRuntimeException;

        public List<byte[]> readMessageList(int desiredMessageCount)
                throws SdvGatewayRuntimeException;

        public List<byte[]> readLatestAvailableMessageList(int desiredMessageCount)
                throws SdvGatewayRuntimeException;

        public void close() throws SdvGatewayRuntimeException;
    }

    interface SubscriptionNotificationListener {
        public void onSubscriptionNotification(
                Subscription subscription, SubscriptionNotificationType notificationType);
    }

    ServiceUnitDefinition[] listServiceUnitsByType(UnitType unitType)
            throws SdvGatewayRuntimeException;

    ManagedChannel connectToRpcServerByName(
            String sdvVmName, String packageName, String serviceBundleName, String serviceUnitName)
            throws SdvGatewayRuntimeException, IOException, RemoteException;

    interface Publisher {
        public void publish(byte[] message) throws SdvGatewayRuntimeException;

        public void destroyPublication() throws SdvGatewayRuntimeException;
    }

    Publisher createPublication(
            String serviceUnitName, UnitType unitType, PublisherUnitMetadata publisherUnitMetadata)
            throws SdvGatewayRuntimeException, RemoteException;
}
