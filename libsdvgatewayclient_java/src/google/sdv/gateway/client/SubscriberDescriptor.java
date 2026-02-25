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
import com.google.protobuf.Parser;

/** Descriptor for a {@link Subscriber}. */
public final class SubscriberDescriptor<T extends MessageLite> {
    private final String topicName;
    private final Class<T> messageClass;
    private final Parser<T> parser;

    private SubscriberDescriptor(Builder<T> builder) {
        this.topicName = builder.topicName;
        this.messageClass = builder.messageClass;
        this.parser = builder.parser;
    }

    public String getTopicName() {
        return topicName;
    }

    public Class<T> getMessageClass() {
        return messageClass;
    }

    public Parser<T> getParser() {
        return parser;
    }

    /** Builder for {@link SubscriberDescriptor} instances. */
    public static final class Builder<T extends MessageLite> {
        private String topicName;
        private Class<T> messageClass;
        private Parser<T> parser;

        public Builder() {
            // Default constructor
        }

        /**
         * Sets the topic name to subscribe to.
         *
         * @param topicName The name of the topic.
         * @return The same Builder instance.
         */
        public Builder<T> setTopicName(String topicName) {
            this.topicName = topicName;
            return this;
        }

        /**
         * Sets the expected Protobuf message class and its parser.
         *
         * @param messageClass The generated Protobuf class.
         * @param parser The parser from the generated class (e.g., MyMessage.parser()).
         * @return The same Builder instance.
         */
        public Builder<T> setMessageContext(Class<T> messageClass, Parser<T> parser) {
            this.messageClass = messageClass;
            this.parser = parser;
            return this;
        }

        /**
         * Builds a {@link SubscriberDescriptor} with the current configurations.
         *
         * @throws IllegalArgumentException if required fields are missing.
         */
        public SubscriberDescriptor<T> build() {
            if (topicName == null || topicName.isEmpty()) {
                throw new IllegalArgumentException("topicName cannot be null or empty");
            }
            if (messageClass == null || parser == null) {
                throw new IllegalArgumentException("messageClass and parser must be provided");
            }
            return new SubscriberDescriptor<>(this);
        }
    }
}
