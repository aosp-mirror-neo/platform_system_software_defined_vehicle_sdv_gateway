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
    private final String messageName;
    private final UnitType messageUnitType;
    private final Parser<T> parser;

    private SubscriberDescriptor(Builder<T> builder, UnitType messageUnitType) {
        this.topicName = builder.topicName;
        this.messageName = builder.messageName;
        this.messageUnitType = messageUnitType;
        this.parser = builder.parser;
    }

    public String getTopicName() {
        return topicName;
    }

    public String getMessageName() {
        return messageName;
    }

    UnitType getMessageUnitType() {
        return messageUnitType;
    }

    public Parser<T> getParser() {
        return parser;
    }

    /**
     * Creates a {@link UnitType} from the fully-qualified protobuf message name.
     *
     * <p>The package name is extracted from the message name and used as the
     * {@code sdvPackageName}.
     *
     * <p>The simple name is extracted from the message name and used as the {@code typeName}.
     */
    private static UnitType createUnitTypeFromMessage(String messageName) {
        if (messageName == null || messageName.isEmpty()) {
            throw new IllegalArgumentException("messageName cannot be null or empty");
        }
        int lastDotIndex = messageName.lastIndexOf('.');
        if (lastDotIndex <= 0 || lastDotIndex == messageName.length() - 1) {
            throw new IllegalArgumentException(
                "messageName must be a fully-qualified protobuf message name");
        }
        String packageName = messageName.substring(0, lastDotIndex);
        String typeName = messageName.substring(lastDotIndex + 1);
        return new UnitType(
                packageName,
                /* serviceBundleName= */ "", // this field is deprecated/unused
                typeName);
    }

    /** Builder for {@link SubscriberDescriptor} instances. */
    public static final class Builder<T extends MessageLite> {
        private String topicName;
        private String messageName;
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
         * Sets the expected Protobuf message name.
         *
         * @param messageName The fully-qualified protobuf message name
         * (e.g. "com.example.MyMessage").
         * @return The same Builder instance.
         */
        public Builder<T> setMessageName(String messageName) {
            this.messageName = messageName;
            return this;
        }

        /**
         * Sets the parser for the expected Protobuf message.
         *
         * @param parser The parser from the generated class (e.g., MyMessage.parser()).
         * @return The same Builder instance.
         */
        public Builder<T> setParser(Parser<T> parser) {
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
            if (parser == null) {
                throw new IllegalArgumentException("parser must be provided");
            }
            UnitType messageUnitType = createUnitTypeFromMessage(messageName);
            return new SubscriberDescriptor<>(this, messageUnitType);
        }
    }
}
