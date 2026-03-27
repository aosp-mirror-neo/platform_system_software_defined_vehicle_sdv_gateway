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

import com.google.protobuf.MessageLite;

/** Descriptor for a {@link TopicPublisher}. */
public final class TopicPublisherDescriptor<T extends MessageLite> {
    private final String topicName;
    private final String messageName;
    private final int maxMessageSizeBytes;
    private final int capacity;
    private final UnitType messageUnitType;
    private final String serviceUnitName;

    private TopicPublisherDescriptor(Builder<T> builder, UnitType messageUnitType) {
        this.topicName = builder.topicName;
        this.messageName = builder.messageName;
        this.maxMessageSizeBytes = builder.maxMessageSizeBytes;
        this.capacity = builder.capacity;
        this.messageUnitType = messageUnitType;
        this.serviceUnitName = builder.serviceUnitName;
    }

    public String getTopicName() {
        return topicName;
    }

    public String getMessageName() {
        return messageName;
    }

    public int getMaxMessageSizeBytes() {
        return maxMessageSizeBytes;
    }

    public int getCapacity() {
        return capacity;
    }

    UnitType getMessageUnitType() {
        return messageUnitType;
    }

    public String getServiceUnitName() {
        return serviceUnitName;
    }

    /** Builder for {@link TopicPublisherDescriptor} instances. */
    public static final class Builder<T extends MessageLite> {
        private String topicName;
        private String messageName;
        private int maxMessageSizeBytes = -1;
        private int capacity = 8;
        private String serviceUnitName;

        public Builder() {
            // Default constructor
        }

        /**
         * Sets the topic name to publish to.
         *
         * @param topicName The name of the topic.
         * @return The same Builder instance.
         */
        public Builder<T> setTopicName(String topicName) {
            this.topicName = topicName;
            return this;
        }

        /**
         * Sets the fully-qualified protobuf message name.
         *
         * @param messageName The fully-qualified protobuf message name (e.g.
         *     "com.example.MyMessage").
         * @return The same Builder instance.
         */
        public Builder<T> setMessageName(String messageName) {
            this.messageName = messageName;
            return this;
        }

        /**
         * Sets the maximum message size.
         *
         * @param maxMessageSizeBytes The maximum message size in bytes.
         * @return The same Builder instance.
         */
        public Builder<T> setMaxMessageSizeBytes(int maxMessageSizeBytes) {
            this.maxMessageSizeBytes = maxMessageSizeBytes;
            return this;
        }

        /**
         * Sets the capacity of the internal publisher queue (number of messages).
         *
         * <p>It defaults to 8.
         *
         * @param capacity The capacity of the internal publisher queue (number of messages).
         * @return The same Builder instance.
         */
        public Builder<T> setCapacity(int capacity) {
            this.capacity = capacity;
            return this;
        }

        /**
         * Sets the publisher's service unit name.
         *
         * <p>Setting the service unit name is optional. The only reason to set it is to be
         * compatible with subscribers that are not using topics.
         *
         * @param serviceUnitName The service unit name.
         * @return The same Builder instance.
         */
        public Builder<T> setServiceUnitName(String serviceUnitName) {
            this.serviceUnitName = serviceUnitName;
            return this;
        }

        /**
         * Builds a {@link TopicPublisherDescriptor} with the current configurations.
         *
         * @throws IllegalStateException if required fields are missing or invalid.
         */
        public TopicPublisherDescriptor<T> build() {
            if (topicName == null || topicName.isEmpty()) {
                throw new IllegalStateException("topicName cannot be null or empty");
            }
            if (messageName == null || messageName.isEmpty()) {
                throw new IllegalStateException("messageName cannot be null or empty");
            }
            if (maxMessageSizeBytes <= 0) {
                throw new IllegalStateException("maxMessageSizeBytes must be greater than zero");
            }
            if (capacity <= 0) {
                throw new IllegalStateException("capacity must be greater than zero");
            }
            UnitType messageUnitType;
            try {
                messageUnitType = UnitType.fromFullyQualifiedName(messageName);
            } catch (IllegalArgumentException e) {
                throw new IllegalStateException("Invalid messageName: " + e.getMessage(), e);
            }
            return new TopicPublisherDescriptor<>(this, messageUnitType);
        }
    }
}
