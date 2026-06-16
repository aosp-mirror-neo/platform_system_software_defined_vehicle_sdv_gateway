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

import static com.google.common.truth.Truth.assertThat;

import static org.mockito.ArgumentMatchers.any;
import static org.mockito.ArgumentMatchers.anyBoolean;
import static org.mockito.ArgumentMatchers.anyInt;
import static org.mockito.ArgumentMatchers.anyString;
import static org.mockito.ArgumentMatchers.eq;
import static org.mockito.Mockito.mock;
import static org.mockito.Mockito.never;
import static org.mockito.Mockito.times;
import static org.mockito.Mockito.verify;
import static org.mockito.Mockito.when;

import androidx.test.runner.AndroidJUnit4;

import com.android.sdv.sdvgrpclibrary.TirePressure;

import com.google.protobuf.MessageLite;

import org.junit.Test;
import org.junit.runner.RunWith;
import org.mockito.ArgumentCaptor;

import java.io.ByteArrayOutputStream;
import java.io.Closeable;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;
import java.util.concurrent.Executor;

@RunWith(AndroidJUnit4.class)
public class SubscriberTest {
    private final UnitType tirePressureUnitType =
            new UnitType(
                    /* sdvPackageName= */ "com.android.sdv.samples.gateway",
                    /* serviceBundleName= */ "", // unused/deprecated
                    /* typeName= */ "TirePressure");

    @Test
    public void create_addsListenerForServiceUnitChangeByType() throws Exception {
        SdvComms mockComms = mock(SdvComms.class);
        Closeable mockCloseable = mock(Closeable.class);

        ArgumentCaptor<ServiceUnitChangeListener> listenerCaptor =
                ArgumentCaptor.forClass(ServiceUnitChangeListener.class);

        when(mockComms.addListenerForServiceUnitChangeByType(
                        eq(tirePressureUnitType), listenerCaptor.capture()))
                .thenReturn(mockCloseable);

        var mockSubscription = mock(SdvComms.Subscription.class);

        when(mockComms.subscribeToPublicationByName(
                        eq("power"),
                        eq("com.foo"),
                        eq("Hello"),
                        eq("foo"),
                        /* notificationListener= */ any(),
                        eq(true)))
                .thenReturn(mockSubscription);

        SubscriberOptions options =
                new SubscriberOptions.Builder().setReadOnSubscribe(true).build();
        Subscriber<TirePressure> subscriber = createTirePressureSubscriber(mockComms, options);

        assertThat(subscriber).isNotNull();

        // Subscriber should add a listener for the UnitType corresponding to the protobuf Message
        // type
        // of the topic.
        verify(mockComms)
                .addListenerForServiceUnitChangeByType(
                        eq(tirePressureUnitType), any(ServiceUnitChangeListener.class));

        //  Define a "foo" service unit that publishes on the "front-left" topic with
        //  TirePressure type.
        var fooServiceUnitDefinition =
                new ServiceUnitDefinition.Builder()
                        .setServiceUnitIdentifier(
                                new ServiceUnitIdentifier(
                                        new ServiceFqin.Builder()
                                                .setSdvVmName("power")
                                                .setSdvPackageName("com.foo")
                                                .setServiceBundleName("Hello")
                                                .setServiceInstanceName("default")
                                                .build(),
                                        /* serviceUnitName= */ "foo"))
                        .setUnitType(tirePressureUnitType)
                        .setPublisherUnitMetadata(
                                new PublisherUnitMetadata(
                                        /* version= */ 1,
                                        /* messageSizeBytes= */ 12,
                                        /* messageCount= */ 1,
                                        /* valueHolder= */ null,
                                        /* topicName= */ "front-left"))
                        .build();

        // Simulate the foo service unit being registered
        listenerCaptor
                .getValue()
                .onServiceUnitChanged(
                        ServiceUnitChangeEventType.Registered, fooServiceUnitDefinition);

        // Expect that subscriber subscribes to that foo service unit
        // Ie, it calls subscribeToPublicationByName() with matching parameters
        verify(mockComms)
                .subscribeToPublicationByName(
                        eq("power"),
                        eq("com.foo"),
                        eq("Hello"),
                        eq("foo"),
                        /* notificationListener= */ any(),
                        eq(true));
    }

    @Test
    public void readNextMessages_withMultiplePublishers_returnsDataFromAll_whenLessThanMax()
            throws Exception {
        SdvComms mockComms = mock(SdvComms.class);
        Closeable mockCloseable = mock(Closeable.class);

        ArgumentCaptor<ServiceUnitChangeListener> listenerCaptor =
                ArgumentCaptor.forClass(ServiceUnitChangeListener.class);

        when(mockComms.addListenerForServiceUnitChangeByType(
                        eq(tirePressureUnitType), listenerCaptor.capture()))
                .thenReturn(mockCloseable);

        Subscriber<TirePressure> subscriber = createTirePressureSubscriber(mockComms);

        SdvComms.Subscription sub1 = mock(SdvComms.Subscription.class);
        SdvComms.Subscription sub2 = mock(SdvComms.Subscription.class);
        SdvComms.Subscription sub3 = mock(SdvComms.Subscription.class);

        when(mockComms.subscribeToPublicationByName(
                        eq("power"), eq("com.foo"), eq("Hello"), eq("pub1"), any(), anyBoolean()))
                .thenReturn(sub1);
        when(mockComms.subscribeToPublicationByName(
                        eq("power"), eq("com.foo"), eq("Hello"), eq("pub2"), any(), anyBoolean()))
                .thenReturn(sub2);
        when(mockComms.subscribeToPublicationByName(
                        eq("power"), eq("com.foo"), eq("Hello"), eq("pub3"), any(), anyBoolean()))
                .thenReturn(sub3);

        ServiceUnitChangeListener listener = listenerCaptor.getValue();

        // Register 3 publishers
        listener.onServiceUnitChanged(
                ServiceUnitChangeEventType.Registered,
                createPublisherDefinition("pub1", tirePressureUnitType));
        listener.onServiceUnitChanged(
                ServiceUnitChangeEventType.Registered,
                createPublisherDefinition("pub2", tirePressureUnitType));
        listener.onServiceUnitChanged(
                ServiceUnitChangeEventType.Registered,
                createPublisherDefinition("pub3", tirePressureUnitType));

        byte[] rawMessage = createPaddedDelimitedMessageBytes(TirePressure.getDefaultInstance());

        // Mock the subscriptions to return a total of 5 messages (2 + 1 + 2)
        when(sub1.readMessageList(anyInt())).thenReturn(Arrays.asList(rawMessage, rawMessage));
        when(sub2.readMessageList(anyInt())).thenReturn(Collections.singletonList(rawMessage));
        when(sub3.readMessageList(anyInt())).thenReturn(Arrays.asList(rawMessage, rawMessage));

        int maxMessageCount = 10;
        List<TirePressure> messages = subscriber.readNextMessages(maxMessageCount);

        assertThat(messages).hasSize(5);
        verify(sub1).readMessageList(anyInt());
        verify(sub2).readMessageList(anyInt());
        verify(sub3).readMessageList(anyInt());
    }

    @Test
    public void
            readNextMessages_unregisteredPublisherWithPendingMessages_doesNotRemoveSubscription()
                    throws Exception {
        SdvComms mockComms = mock(SdvComms.class);
        Closeable mockCloseable = mock(Closeable.class);

        ArgumentCaptor<ServiceUnitChangeListener> listenerCaptor =
                ArgumentCaptor.forClass(ServiceUnitChangeListener.class);

        when(mockComms.addListenerForServiceUnitChangeByType(
                        eq(tirePressureUnitType), listenerCaptor.capture()))
                .thenReturn(mockCloseable);

        SdvComms.Subscription sub = mock(SdvComms.Subscription.class);
        when(mockComms.subscribeToPublicationByName(
                        eq("power"), eq("com.foo"), eq("Hello"), eq("pub1"), any(), anyBoolean()))
                .thenReturn(sub);

        Subscriber<TirePressure> subscriber = createTirePressureSubscriber(mockComms);

        ServiceUnitChangeListener listener = listenerCaptor.getValue();
        ServiceUnitDefinition pubDef = createPublisherDefinition("pub1", tirePressureUnitType);

        // Register and then unregister the publisher
        listener.onServiceUnitChanged(ServiceUnitChangeEventType.Registered, pubDef);
        listener.onServiceUnitChanged(ServiceUnitChangeEventType.Unregistered, pubDef);

        byte[] rawMessage = createPaddedDelimitedMessageBytes(TirePressure.getDefaultInstance());

        // Mock the subscription to return exactly the requested number of messages
        when(sub.readMessageList(2)).thenReturn(Arrays.asList(rawMessage, rawMessage));

        List<TirePressure> messages = subscriber.readNextMessages(2);

        assertThat(messages).hasSize(2);
        // Subscription should not be closed because it returned all requested messages
        verify(sub, never()).close();
    }

    /**
     * Tests that a subscription is only removed after the publisher unregisters AND its message
     * queue is fully drained (exhausted).
     *
     * <p>A publisher's subscription is considered "exhausted" when a read operation returns fewer
     * messages than requested, indicating that there are no more pending messages in the buffer.
     *
     * <p>When a publisher unregisters, its subscription is not immediately closed because there
     * might still be unread messages in the queue. To prevent data loss, the subscriber keeps
     * reading from it until it is exhausted, and only then removes and closes the subscription.
     */
    @Test
    public void readNextMessages_unregisteredPublisherExhausted_removesSubscription()
            throws Exception {
        SdvComms mockComms = mock(SdvComms.class);
        Closeable mockCloseable = mock(Closeable.class);

        ArgumentCaptor<ServiceUnitChangeListener> listenerCaptor =
                ArgumentCaptor.forClass(ServiceUnitChangeListener.class);

        when(mockComms.addListenerForServiceUnitChangeByType(
                        eq(tirePressureUnitType), listenerCaptor.capture()))
                .thenReturn(mockCloseable);

        SdvComms.Subscription sub = mock(SdvComms.Subscription.class);
        when(mockComms.subscribeToPublicationByName(
                        eq("power"), eq("com.foo"), eq("Hello"), eq("pub1"), any(), anyBoolean()))
                .thenReturn(sub);

        Subscriber<TirePressure> subscriber = createTirePressureSubscriber(mockComms);

        ServiceUnitChangeListener listener = listenerCaptor.getValue();
        ServiceUnitDefinition pubDef = createPublisherDefinition("pub1", tirePressureUnitType);

        // Register and then unregister the publisher
        listener.onServiceUnitChanged(ServiceUnitChangeEventType.Registered, pubDef);
        listener.onServiceUnitChanged(ServiceUnitChangeEventType.Unregistered, pubDef);

        byte[] rawMessage = createPaddedDelimitedMessageBytes(TirePressure.getDefaultInstance());

        // Mock the subscription to return fewer messages than requested
        when(sub.readMessageList(10)).thenReturn(Arrays.asList(rawMessage, rawMessage));

        List<TirePressure> messages = subscriber.readNextMessages(10);

        assertThat(messages).hasSize(2);
        // Subscription should be closed because it was exhausted
        verify(sub).close();

        // Subsequent reads should return empty and not interact with the subscription
        List<TirePressure> messages2 = subscriber.readNextMessages(10);
        assertThat(messages2).isEmpty();
        verify(sub, times(1)).readMessageList(anyInt());
    }

    @Test
    public void onMessagesAvailable_notifiesRegisteredListeners() throws Exception {
        SdvComms mockComms = mock(SdvComms.class);
        Closeable mockCloseable = mock(Closeable.class);

        ArgumentCaptor<ServiceUnitChangeListener> unitListenerCaptor =
                ArgumentCaptor.forClass(ServiceUnitChangeListener.class);
        when(mockComms.addListenerForServiceUnitChangeByType(
                        eq(tirePressureUnitType), unitListenerCaptor.capture()))
                .thenReturn(mockCloseable);

        Subscriber<TirePressure> subscriber = createTirePressureSubscriber(mockComms);

        ArgumentCaptor<SdvComms.SubscriptionNotificationListener> notificationListenerCaptor =
                ArgumentCaptor.forClass(SdvComms.SubscriptionNotificationListener.class);
        SdvComms.Subscription mockSubscription = mock(SdvComms.Subscription.class);
        when(mockComms.subscribeToPublicationByName(
                        anyString(),
                        anyString(),
                        anyString(),
                        anyString(),
                        notificationListenerCaptor.capture(),
                        anyBoolean()))
                .thenReturn(mockSubscription);

        // Register publisher to trigger the subscription
        ServiceUnitChangeListener unitListener = unitListenerCaptor.getValue();
        ServiceUnitDefinition pubDef = createPublisherDefinition("pub1", tirePressureUnitType);
        unitListener.onServiceUnitChanged(ServiceUnitChangeEventType.Registered, pubDef);

        SdvComms.SubscriptionNotificationListener notificationListener =
                notificationListenerCaptor.getValue();
        assertThat(notificationListener).isNotNull();

        OnMessagesAvailableListener mockMessagesListener = mock(OnMessagesAvailableListener.class);
        Executor directExecutor = Runnable::run;

        subscriber.registerOnMessagesAvailableListener(directExecutor, mockMessagesListener);

        // Simulate data arriving from the gateway
        notificationListener.onSubscriptionNotification(
                mockSubscription, SubscriptionNotificationType.DataAvailable);

        verify(mockMessagesListener).onMessagesAvailable();
    }

    @Test
    public void onMessagesAvailable_doesNotNotifyUnregisteredListeners() throws Exception {
        SdvComms mockComms = mock(SdvComms.class);
        Closeable mockCloseable = mock(Closeable.class);

        ArgumentCaptor<ServiceUnitChangeListener> unitListenerCaptor =
                ArgumentCaptor.forClass(ServiceUnitChangeListener.class);
        when(mockComms.addListenerForServiceUnitChangeByType(
                        eq(tirePressureUnitType), unitListenerCaptor.capture()))
                .thenReturn(mockCloseable);

        Subscriber<TirePressure> subscriber = createTirePressureSubscriber(mockComms);

        ArgumentCaptor<SdvComms.SubscriptionNotificationListener> notificationListenerCaptor =
                ArgumentCaptor.forClass(SdvComms.SubscriptionNotificationListener.class);
        SdvComms.Subscription mockSubscription = mock(SdvComms.Subscription.class);
        when(mockComms.subscribeToPublicationByName(
                        anyString(),
                        anyString(),
                        anyString(),
                        anyString(),
                        notificationListenerCaptor.capture(),
                        anyBoolean()))
                .thenReturn(mockSubscription);

        // Register publisher to trigger the subscription
        ServiceUnitChangeListener unitListener = unitListenerCaptor.getValue();
        ServiceUnitDefinition pubDef = createPublisherDefinition("pub1", tirePressureUnitType);
        unitListener.onServiceUnitChanged(ServiceUnitChangeEventType.Registered, pubDef);

        SdvComms.SubscriptionNotificationListener notificationListener =
                notificationListenerCaptor.getValue();
        assertThat(notificationListener).isNotNull();

        OnMessagesAvailableListener mockMessagesListener = mock(OnMessagesAvailableListener.class);
        Executor directExecutor = Runnable::run;

        subscriber.registerOnMessagesAvailableListener(directExecutor, mockMessagesListener);
        subscriber.unregisterOnMessagesAvailableListener(mockMessagesListener);

        // Simulate data arriving from the gateway
        notificationListener.onSubscriptionNotification(
                mockSubscription, SubscriptionNotificationType.DataAvailable);

        // If the listener was successfully unregistered, it shouldn't be invoked.
        verify(mockMessagesListener, never()).onMessagesAvailable();
    }

    @Test
    public void onMessagesAvailable_multiplePublishersAndListeners_notifiesAllListeners()
            throws Exception {
        SdvComms mockComms = mock(SdvComms.class);
        Closeable mockCloseable = mock(Closeable.class);

        ArgumentCaptor<ServiceUnitChangeListener> unitListenerCaptor =
                ArgumentCaptor.forClass(ServiceUnitChangeListener.class);
        when(mockComms.addListenerForServiceUnitChangeByType(
                        eq(tirePressureUnitType), unitListenerCaptor.capture()))
                .thenReturn(mockCloseable);

        Subscriber<TirePressure> subscriber = createTirePressureSubscriber(mockComms);

        ArgumentCaptor<SdvComms.SubscriptionNotificationListener> notificationListenerCaptor1 =
                ArgumentCaptor.forClass(SdvComms.SubscriptionNotificationListener.class);
        SdvComms.Subscription mockSubscription1 = mock(SdvComms.Subscription.class);
        when(mockComms.subscribeToPublicationByName(
                        anyString(),
                        anyString(),
                        anyString(),
                        eq("pub1"),
                        notificationListenerCaptor1.capture(),
                        anyBoolean()))
                .thenReturn(mockSubscription1);

        ArgumentCaptor<SdvComms.SubscriptionNotificationListener> notificationListenerCaptor2 =
                ArgumentCaptor.forClass(SdvComms.SubscriptionNotificationListener.class);
        SdvComms.Subscription mockSubscription2 = mock(SdvComms.Subscription.class);
        when(mockComms.subscribeToPublicationByName(
                        anyString(),
                        anyString(),
                        anyString(),
                        eq("pub2"),
                        notificationListenerCaptor2.capture(),
                        anyBoolean()))
                .thenReturn(mockSubscription2);

        // Register publishers to trigger the subscriptions
        ServiceUnitChangeListener unitListener = unitListenerCaptor.getValue();
        unitListener.onServiceUnitChanged(
                ServiceUnitChangeEventType.Registered,
                createPublisherDefinition("pub1", tirePressureUnitType));
        unitListener.onServiceUnitChanged(
                ServiceUnitChangeEventType.Registered,
                createPublisherDefinition("pub2", tirePressureUnitType));

        SdvComms.SubscriptionNotificationListener notificationListener1 =
                notificationListenerCaptor1.getValue();
        SdvComms.SubscriptionNotificationListener notificationListener2 =
                notificationListenerCaptor2.getValue();
        assertThat(notificationListener1).isNotNull();
        assertThat(notificationListener2).isNotNull();

        OnMessagesAvailableListener mockMessagesListener1 = mock(OnMessagesAvailableListener.class);
        OnMessagesAvailableListener mockMessagesListener2 = mock(OnMessagesAvailableListener.class);
        Executor directExecutor = Runnable::run;

        subscriber.registerOnMessagesAvailableListener(directExecutor, mockMessagesListener1);
        subscriber.registerOnMessagesAvailableListener(directExecutor, mockMessagesListener2);

        // Simulate data arriving from the first publisher
        notificationListener1.onSubscriptionNotification(
                mockSubscription1, SubscriptionNotificationType.DataAvailable);

        verify(mockMessagesListener1, times(1)).onMessagesAvailable();
        verify(mockMessagesListener2, times(1)).onMessagesAvailable();

        // Simulate data arriving from the second publisher
        notificationListener2.onSubscriptionNotification(
                mockSubscription2, SubscriptionNotificationType.DataAvailable);

        verify(mockMessagesListener1, times(2)).onMessagesAvailable();
        verify(mockMessagesListener2, times(2)).onMessagesAvailable();
    }

    private ServiceUnitDefinition createPublisherDefinition(String unitName, UnitType unitType) {
        return new ServiceUnitDefinition.Builder()
                .setServiceUnitIdentifier(
                        new ServiceUnitIdentifier(
                                new ServiceFqin.Builder()
                                        .setSdvVmName("power")
                                        .setSdvPackageName("com.foo")
                                        .setServiceBundleName("Hello")
                                        .setServiceInstanceName("default")
                                        .build(),
                                unitName))
                .setUnitType(unitType)
                .setPublisherUnitMetadata(
                        new PublisherUnitMetadata(
                                /* version= */ 1,
                                /* messageSizeBytes= */ 12,
                                /* messageCount= */ 1,
                                /* valueHolder= */ null,
                                /* topicName= */ "front-left"))
                .build();
    }

    private Subscriber<TirePressure> createTirePressureSubscriber(SdvComms mockComms) {
        return createTirePressureSubscriber(mockComms, new SubscriberOptions.Builder().build());
    }

    private Subscriber<TirePressure> createTirePressureSubscriber(
            SdvComms mockComms, SubscriberOptions options) {
        SubscriberDescriptor<TirePressure> descriptor =
                new SubscriberDescriptor.Builder<TirePressure>()
                        .setTopicName("front-left")
                        .setMessageName("com.android.sdv.samples.gateway.TirePressure")
                        .setParser(TirePressure.parser())
                        .build();
        return Subscriber.create(mockComms, descriptor, options);
    }

    private byte[] createPaddedDelimitedMessageBytes(MessageLite message) throws Exception {
        ByteArrayOutputStream outputStream = new ByteArrayOutputStream();
        message.writeDelimitedTo(outputStream);
        byte[] delimitedMessage = outputStream.toByteArray();
        // Add some trailing zeroes for padding.
        return Arrays.copyOf(delimitedMessage, delimitedMessage.length + 5);
    }
}
