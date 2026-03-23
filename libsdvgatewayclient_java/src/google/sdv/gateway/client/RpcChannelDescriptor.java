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

/** Descriptor for an {@link RpcChannels}. */
public final class RpcChannelDescriptor {
    private final String mChannelName;
    private final String mServiceFullName;

    private RpcChannelDescriptor(Builder builder) {
        this.mChannelName = builder.mChannelName;
        this.mServiceFullName = builder.mServiceFullName;
    }

    public String getChannelName() {
        return mChannelName;
    }

    public String getServiceFullName() {
        return mServiceFullName;
    }

    public static final class Builder {
        private String mChannelName;
        private String mServiceFullName;

        public Builder() {
            // Default constructor
        }

        /**
         * Sets the channel name to connect to.
         *
         * @param channelName The name of the channel.
         * @return The same Builder instance.
         */
        public Builder setChannelName(String channelName) {
            this.mChannelName = channelName;
            return this;
        }

        /**
         * Sets the fully-qualified name of the service.
         *
         * @param serviceFullName The fully-qualified name of the service.
         * @return The same Builder instance.
         */
        public Builder setServiceFullName(String serviceFullName) {
            this.mServiceFullName = serviceFullName;
            return this;
        }

        /**
         * Builds a {@link RpcChannelDescriptor} with the current configurations.
         *
         * @throws IllegalStateException if required fields are missing or invalid.
         */
        public RpcChannelDescriptor build() {
            if (mChannelName == null || mChannelName.isEmpty()) {
                throw new IllegalStateException("channelName cannot be null or empty");
            }
            if (mServiceFullName == null || mServiceFullName.isEmpty()) {
                throw new IllegalStateException("serviceFullName cannot be null");
            }

            return new RpcChannelDescriptor(this);
        }
    }
}
