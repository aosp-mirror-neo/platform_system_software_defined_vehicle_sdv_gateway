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

import android.util.Log;

import com.google.protobuf.InvalidProtocolBufferException;
import com.google.protobuf.MessageLite;

import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Map;
import java.util.Objects;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.Executor;

/**
 * A Subscriber allows for manually polling for new messages on a topic.
 *
 * @param <T> The type of the protobuf message for this subscriber.
 */
public final class Subscriber<T extends MessageLite> {

    private static final String TAG = "Subscriber";

    private static final class SubscriptionEntry {
        final ServiceUnitIdentifier id;
        final SdvComms.Subscription subscription;
        volatile boolean isUnregistered = false;

        SubscriptionEntry(ServiceUnitIdentifier id, SdvComms.Subscription subscription) {
            this.id = id;
            this.subscription = subscription;
        }
    }

    // A stable-ordered list of active subscriptions for fair round-robin polling
    private final List<SubscriptionEntry> mSubscriptions = new ArrayList<>();

    private final Map<OnMessagesAvailableListener, Executor> mListeners = new ConcurrentHashMap<>();

    private final SdvComms mComms;
    private final SubscriberDescriptor<T> mDescriptor;
    private final SubscriberOptions mOptions;
    private AutoCloseable mServiceUnitListenerHandle;
    private volatile boolean mDisposed = false;

    /**
     * Keeps track of the index of the next subscription to read from. This ensures fair,
     * round-robin polling across multiple publishers, preventing starvation if one publisher is
     * highly active.
     */
    private int mNextReadIndex = 0;

    private Subscriber(
            SdvComms sdvComms,
            SubscriberDescriptor<T> descriptor,
            SubscriberOptions options) {
        mComms = sdvComms;
        mDescriptor = descriptor;
        mOptions = options;
    }

    /**
     * Creates a new polling-based {@link Subscriber} for a given topic with default options.
     *
     * @param client The {@link SdvGatewayClient} instance. It must have already been initialized
     *     (i.e., its {@link SdvGatewayClient#initComms} method must have been called).
     * @param descriptor The {@link SubscriberDescriptor} with topic and message details.
     * @return A new {@link Subscriber} instance.
     * @throws NullPointerException if {@code client} or {@code descriptor} is null.
     */
    public static <T extends MessageLite> Subscriber<T> create(
            SdvGatewayClient client, SubscriberDescriptor<T> descriptor) {
        return create(client, descriptor, new SubscriberOptions.Builder().build());
    }

    /**
     * Creates a new polling-based {@link Subscriber} for a given topic with custom options.
     *
     * @param client The {@link SdvGatewayClient} instance. It must have already been initialized
     *     (i.e., its {@link SdvGatewayClient#initComms} method must have been called).
     * @param descriptor The {@link SubscriberDescriptor} with topic and message details.
     * @param options The {@link SubscriberOptions} for subscription behavior.
     * @return A new {@link Subscriber} instance.
     * @throws NullPointerException if {@code client}, {@code descriptor}, or {@code options} is
     *     null.
     */
    public static <T extends MessageLite> Subscriber<T> create(
            SdvGatewayClient client, SubscriberDescriptor<T> descriptor,
            SubscriberOptions options) {
        Objects.requireNonNull(client, "client cannot be null");
        Objects.requireNonNull(descriptor, "descriptor cannot be null");
        Objects.requireNonNull(options, "options cannot be null");
        return create(new SdvGatewayClientAdapter(client), descriptor, options);
    }

    /**
     * Creates a new {@link Subscriber} for a given topic.
     *
     * <p>This method is not public to allow for unit testing with a fake {@link
     * SdvComms}.
     *
     * @param sdvComms The {@link SdvComms} instance.
     * @param descriptor The {@link SubscriberDescriptor} with topic and message details.
     * @param options The {@link SubscriberOptions} for subscription behavior.
     * @return A new {@link Subscriber} instance.
     */
    static <T extends MessageLite> Subscriber<T> create(
            SdvComms sdvComms,
            SubscriberDescriptor<T> descriptor,
            SubscriberOptions options) {
        final Subscriber<T> subscriber = new Subscriber<>(sdvComms, descriptor, options);
        UnitType unitType = createUnitTypeFromMessage(descriptor.getMessageClass());
        subscriber.mServiceUnitListenerHandle = sdvComms.addListenerForServiceUnitChangeByType(
                unitType, subscriber.new SubscriberServiceUnitChangeListener());
        return subscriber;
    }

    /**
     * Reads the next messages available in the topic, up to maxMessageCount.
     *
     * @param maxMessageCount The maximum number of messages to read.
     * @return A list of parsed messages.
     * @throws SdvGatewayRuntimeException if there is an error reading messages from the underlying
     *     subscription.
     * @throws IllegalStateException if {@link #dispose} was called for this subscriber.
     */
    public synchronized List<T> readNextMessages(int maxMessageCount) {
        checkNotDisposed();

        if (maxMessageCount <= 0) {
            return Collections.emptyList();
        }

        SubscriptionEntry[] entries;
        synchronized (mSubscriptions) {
            entries = mSubscriptions.toArray(new SubscriptionEntry[0]);
        }
        int subscriptionCount = entries.length;
        if (subscriptionCount == 0) {
            return Collections.emptyList();
        }

        List<T> messages = new ArrayList<>(maxMessageCount);
        int remainingMessagesToRead = maxMessageCount;

        for (int i = 0; i < subscriptionCount; i++) {
            mNextReadIndex %= subscriptionCount;
            SubscriptionEntry entry = entries[mNextReadIndex];
            SdvComms.Subscription subscription = entry.subscription;

            try {
                final int messagesToReadFromSub = remainingMessagesToRead;
                List<byte[]> rawMessages = subscription.readMessageList(messagesToReadFromSub);
                int currentReadCount = 0;
                if (rawMessages != null && !rawMessages.isEmpty()) {
                    currentReadCount = rawMessages.size();
                    for (byte[] rawMessage : rawMessages) {
                        parseAndAddMessage(rawMessage, messages);
                    }
                    remainingMessagesToRead -= currentReadCount;
                }

                if (entry.isUnregistered && currentReadCount < messagesToReadFromSub) {
                    // As the subscription has been exhausted, it may now be removed.
                    removeSubscription(entry);
                }
            } catch (SdvGatewayRuntimeException e) {
                Log.e(TAG, "Failed to read messages from subscription", e);
                // TODO: b/491405123 - Do some error handling. At least don't let one bad publisher
                // affect data fetching from the others. Ie, contain the publisher failure.
                // But right now this mimics the behavior of the multiplexer in Rust, which is
                // also raising the error instead of handling it.
                throw e;
            }

            if (remainingMessagesToRead == 0) {
                break;
            }

            mNextReadIndex++;
        }

        return Collections.unmodifiableList(messages);
    }

    /**
     * Disposes the subscriber.
     *
     * No other methods should be called after that.
     *
     * @throws IllegalStateException if {@link #dispose} was already called for this subscriber.
     */
    public void dispose() {
        checkNotDisposed();
        mDisposed = true;

        if (mServiceUnitListenerHandle != null) {
            try {
                mServiceUnitListenerHandle.close();
            } catch (Exception e) {
                Log.e(TAG, "Failed to close service unit listener handle", e);
            }
            mServiceUnitListenerHandle = null;
        }

        synchronized (mSubscriptions) {
            for (SubscriptionEntry entry : mSubscriptions) {
                try {
                    entry.subscription.close();
                } catch (SdvGatewayRuntimeException e) {
                    Log.e(TAG, "Failed to close subscription for " + entry.id, e);
                }
            }
            mSubscriptions.clear();
        }
    }

    private void parseAndAddMessage(byte[] rawMessage, List<T> messages) {
        try {
            messages.add(mDescriptor.getParser().parseFrom(rawMessage));
        } catch (InvalidProtocolBufferException e) {
            Log.e(TAG, "Failed to parse message", e);
        }
    }

    /**
     * Registers a listener to be notified when new messages are available for reading.
     *
     * <p>If the listener is already registered, its associated executor will be updated to the
     * newly provided executor.
     *
     * @param executor The {@link Executor} on which the listener will be invoked.
     * @param listener The {@link OnMessagesAvailableListener} to register.
     * @throws NullPointerException if either {@code executor} or {@code listener} is null.
     * @throws IllegalStateException if {@link #dispose} was called for this subscriber.
     */
    public void registerOnMessagesAvailableListener(
            Executor executor, OnMessagesAvailableListener listener) {
        checkNotDisposed();
        Objects.requireNonNull(executor, "executor cannot be null");
        Objects.requireNonNull(listener, "listener cannot be null");
        mListeners.put(listener, executor);
    }

    /**
     * Unregisters a previously registered listener.
     *
     * @param listener The {@link OnMessagesAvailableListener} to unregister.
     * @throws NullPointerException if {@code listener} is null.
     * @throws IllegalStateException if {@link #dispose} was called for this subscriber.
     */
    public void unregisterOnMessagesAvailableListener(OnMessagesAvailableListener listener) {
        checkNotDisposed();
        Objects.requireNonNull(listener, "listener cannot be null");
        mListeners.remove(listener);
    }

    private void checkNotDisposed() {
        if (mDisposed) {
            throw new IllegalStateException("Subscriber is disposed");
        }
    }

    /**
     * Creates a {@link UnitType} from a given protobuf {@link MessageLite}.
     *
     * <p>The package name of the {@code messageClass} is used as the {@code sdvPackageName}.
     *
     * <p>The simple name of the {@code messageClass} is used as the {@code typeName}.
     */
    static <T extends MessageLite> UnitType createUnitTypeFromMessage(Class<T> messageClass) {
        return new UnitType(
                messageClass.getPackage().getName(),
                /* serviceBundleName= */ "", // this field is deprecated/unused
                messageClass.getSimpleName());
    }

    private void addSubscription(ServiceUnitIdentifier id, SdvComms.Subscription subscription) {
        synchronized (mSubscriptions) {
            removeSubscriptionById(id);
            mSubscriptions.add(new SubscriptionEntry(id, subscription));
        }
    }

    private void removeSubscription(SubscriptionEntry entryToRemove) {
        boolean removed;
        synchronized (mSubscriptions) {
            removed = mSubscriptions.remove(entryToRemove);
        }
        if (removed) {
            try {
                entryToRemove.subscription.close();
            } catch (SdvGatewayRuntimeException e) {
                Log.e(TAG, "Failed to close subscription for " + entryToRemove.id, e);
            }
        }
    }

    private void removeSubscriptionById(ServiceUnitIdentifier id) {
        SubscriptionEntry removedEntry = null;
        synchronized (mSubscriptions) {
            for (int i = 0; i < mSubscriptions.size(); i++) {
                SubscriptionEntry entry = mSubscriptions.get(i);
                if (entry.id.equals(id)) {
                    removedEntry = entry;
                    mSubscriptions.remove(i);
                    break;
                }
            }
        }
        if (removedEntry != null) {
            try {
                removedEntry.subscription.close();
            } catch (SdvGatewayRuntimeException e) {
                Log.e(TAG, "Failed to close subscription for " + removedEntry.id, e);
            }
        }
    }

    private void markSubscriptionUnregistered(ServiceUnitIdentifier id) {
        synchronized (mSubscriptions) {
            for (SubscriptionEntry entry : mSubscriptions) {
                if (entry.id.equals(id)) {
                    entry.isUnregistered = true;
                    break;
                }
            }
        }
    }

    private class SubscriberServiceUnitChangeListener implements ServiceUnitChangeListener {

        @Override
        public void onServiceUnitChanged(
                ServiceUnitChangeEventType eventType, ServiceUnitDefinition serviceUnitDefinition) {
            if (serviceUnitDefinition.publisherUnitMetadata == null
                    || !mDescriptor.getTopicName()
                            .equals(serviceUnitDefinition.publisherUnitMetadata.topicName)) {
                return;
            }

            ServiceUnitIdentifier id = serviceUnitDefinition.serviceUnitIdentifier;

            if (eventType == ServiceUnitChangeEventType.Registered) {
                try {
                    var subscription =
                            mComms.subscribeToPublicationByName(
                                    id.fqin.sdvVmName,
                                    id.fqin.sdvPackageName,
                                    id.fqin.serviceBundleName,
                                    id.serviceUnitName,
                                    this::handleSubscriptionNotification,
                                    mOptions.getReadOnSubscribe());
                    addSubscription(id, subscription);
                } catch (SdvGatewayRuntimeException e) {
                    Log.e(TAG, "Failed to subscribe to " + id, e);
                }
            } else if (eventType == ServiceUnitChangeEventType.Unregistered) {
                markSubscriptionUnregistered(id);
            }
        }

        private void handleSubscriptionNotification(
                SdvComms.Subscription sub, SubscriptionNotificationType type) {
            if (type == SubscriptionNotificationType.DataAvailable) {
                for (Map.Entry<OnMessagesAvailableListener, Executor> entry :
                        mListeners.entrySet()) {
                    entry.getValue().execute(() -> entry.getKey().onMessagesAvailable());
                }
            }
        }
    }
}
