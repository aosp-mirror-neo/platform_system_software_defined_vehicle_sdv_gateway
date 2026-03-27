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

/** An implementation of {@link SdvComms} that calls the underlying {@link SdvGatewayClient}. */
class SdvGatewayClientAdapter implements SdvComms {
    private final SdvGatewayClient mImpl;

    SdvGatewayClientAdapter(SdvGatewayClient client) {
        this.mImpl = client;
    }

    @Override
    public SdvComms.Subscription subscribeToPublicationByName(
            String sdvVmName,
            String sdvPackageName,
            String serviceBundleName,
            String serviceUnitName,
            SdvComms.SubscriptionNotificationListener notificationListener,
            boolean fetchLastMessageOnSubscribe)
            throws SdvGatewayRuntimeException {

        google.sdv.gateway.client.SubscriptionNotificationListener translatedListener = null;
        if (notificationListener != null) {
            translatedListener =
                    (sub, notificationType) ->
                            notificationListener.onSubscriptionNotification(
                                    new SubscriptionAdapter(sub), notificationType);
        }

        var subscription =
                mImpl.subscribeToPublicationByName(
                        sdvVmName,
                        sdvPackageName,
                        serviceBundleName,
                        serviceUnitName,
                        translatedListener,
                        fetchLastMessageOnSubscribe);

        return new SubscriptionAdapter(subscription);
    }

    @Override
    public AutoCloseable addListenerForServiceUnitChangeByType(
            UnitType unitType, ServiceUnitChangeListener listener)
            throws SdvGatewayRuntimeException {
        return mImpl.addListenerForServiceUnitChangeByType(unitType, listener);
    }

    @Override
    public ServiceUnitDefinition[] listServiceUnitsByType(UnitType unitType)
            throws SdvGatewayRuntimeException {
        return mImpl.listServiceUnitsByType(unitType);
    }

    @Override
    public ManagedChannel connectToRpcServerByName(
            String sdvVmName, String packageName, String serviceBundleName, String serviceUnitName)
            throws SdvGatewayRuntimeException, IOException, RemoteException {
        return mImpl.connectToRpcServerByName(
                sdvVmName, packageName, serviceBundleName, serviceUnitName);
    }

    @Override
    public SdvComms.Publisher createPublication(
            String serviceUnitName, UnitType unitType, PublisherUnitMetadata publisherUnitMetadata)
            throws SdvGatewayRuntimeException, RemoteException {
        return new PublisherAdapter(
                mImpl.createPublication(serviceUnitName, unitType, publisherUnitMetadata));
    }
}
