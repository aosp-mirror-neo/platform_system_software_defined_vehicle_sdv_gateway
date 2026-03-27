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
import android.util.Log;

import com.google.protobuf.MessageLite;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.util.Objects;

/**
 * A TopicPublisher allows for publishing messages to a topic.
 *
 * @param <T> The type of the protobuf message for this publisher.
 */
public final class TopicPublisher<T extends MessageLite> {

    private static final String TAG = "TopicPublisher";

    private final TopicPublisherDescriptor<T> mDescriptor;
    private final SdvComms.Publisher mPublisher;
    private volatile boolean mDisposed = false;

    private TopicPublisher(TopicPublisherDescriptor<T> descriptor, SdvComms.Publisher publisher) {
        mDescriptor = descriptor;
        mPublisher = publisher;
    }

    /**
     * Creates a new {@link TopicPublisher} for a given topic.
     *
     * @param client The {@link SdvGatewayClient} instance. It must have already been initialized
     *     (i.e., its {@link SdvGatewayClient#initComms} method must have been called).
     * @param descriptor The {@link TopicPublisherDescriptor} with topic and message details.
     * @return A new {@link TopicPublisher} instance.
     * @throws NullPointerException if {@code client} or {@code descriptor} is null.
     * @throws SdvGatewayRuntimeException if there is an error creating the publisher.
     */
    public static <T extends MessageLite> TopicPublisher<T> create(
            SdvGatewayClient client, TopicPublisherDescriptor<T> descriptor) {
        Objects.requireNonNull(client, "client cannot be null");
        Objects.requireNonNull(descriptor, "descriptor cannot be null");
        return create(new SdvGatewayClientAdapter(client), descriptor);
    }

    /**
     * Creates a new {@link TopicPublisher} for a given topic.
     *
     * <p>This method is not public to allow for unit testing with a fake {@link SdvComms}.
     */
    static <T extends MessageLite> TopicPublisher<T> create(
            SdvComms sdvComms, TopicPublisherDescriptor<T> descriptor) {
        PublisherUnitMetadata metadata =
                new PublisherUnitMetadata(
                        /* version= */ 1,
                        descriptor.getMaxMessageSizeBytes(),
                        descriptor.getCapacity(),
                        /* valueHolder= */ new byte[0],
                        descriptor.getTopicName());

        String serviceUnitName = descriptor.getServiceUnitName();
        if (serviceUnitName == null || serviceUnitName.isEmpty()) {
            // Use the topic name as the service unit name if not explicitly set.
            // TODO: b/496043530 - Do the same as the Rust clientlib:
            //                     format_to_kebab_case(fq_message + topic)
            serviceUnitName = descriptor.getTopicName();
        }
        UnitType unitType = descriptor.getMessageUnitType();

        try {
            SdvComms.Publisher publisher =
                    sdvComms.createPublication(serviceUnitName, unitType, metadata);
            return new TopicPublisher<>(descriptor, publisher);
        } catch (SdvGatewayRuntimeException | RemoteException e) {
            Log.e(TAG, "Failed to create publication for topic " + descriptor.getTopicName(), e);
            if (e instanceof SdvGatewayRuntimeException) {
                throw (SdvGatewayRuntimeException) e;
            } else {
                throw new SdvGatewayRuntimeException(
                        SdvGatewayStatusCode.INTERNAL, "Failed to create publication", e);
            }
        }
    }

    /**
     * Publishes a message to the topic.
     *
     * @param message The message to publish.
     * @throws SdvGatewayRuntimeException if there is an error publishing the message.
     * @throws IllegalStateException if {@link #dispose} was called for this publisher.
     */
    public void publish(T message) {
        checkNotDisposed();
        Objects.requireNonNull(message, "message cannot be null");

        try (ByteArrayOutputStream outputStream = new ByteArrayOutputStream()) {
            message.writeDelimitedTo(outputStream);
            mPublisher.publish(outputStream.toByteArray());
        } catch (IOException e) {
            // ByteArrayOutputStream.close() and writeDelimitedTo to ByteArrayOutputStream
            // shouldn't really throw IOException, but we handle it just in case.
            throw new SdvGatewayRuntimeException(
                    SdvGatewayStatusCode.INTERNAL, "Failed to serialize message", e);
        }
    }

    /**
     * Disposes the publisher.
     *
     * <p>No other methods should be called after that.
     *
     * @throws IllegalStateException if {@link #dispose} was already called for this publisher.
     */
    public void dispose() {
        checkNotDisposed();
        mDisposed = true;

        try {
            mPublisher.destroyPublication();
        } catch (SdvGatewayRuntimeException e) {
            Log.e(TAG, "Failed to destroy publication for " + mDescriptor.getTopicName(), e);
        }
    }

    private void checkNotDisposed() {
        if (mDisposed) {
            throw new IllegalStateException("TopicPublisher is disposed");
        }
    }
}
