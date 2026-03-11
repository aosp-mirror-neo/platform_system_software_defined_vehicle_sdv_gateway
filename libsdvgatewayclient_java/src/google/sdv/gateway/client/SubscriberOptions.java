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

/** Options for a {@link Subscriber}. */
public final class SubscriberOptions {
    private final boolean mReadOnSubscribe;

    private SubscriberOptions(Builder builder) {
        this.mReadOnSubscribe = builder.mReadOnSubscribe;
    }

    /**
     * Returns whether the latest published message is made available to the subscriber upon
     * subscription.
     */
    public boolean getReadOnSubscribe() {
        return mReadOnSubscribe;
    }

    /** Builder for {@link SubscriberOptions} instances. */
    public static final class Builder {
        private boolean mReadOnSubscribe = false;

        public Builder() {
            // Default constructor
        }

        /** Makes the latest published message available to the subscriber upon subscription. */
        public Builder setReadOnSubscribe(boolean readOnSubscribe) {
            this.mReadOnSubscribe = readOnSubscribe;
            return this;
        }

        /** Builds a {@link SubscriberOptions} with the current options. */
        public SubscriberOptions build() {
            return new SubscriberOptions(this);
        }
    }
}
