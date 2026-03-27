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

/** An implementation of {@link SdvComms.Publisher} that calls the underlying {@link Publisher}. */
class PublisherAdapter implements SdvComms.Publisher {
    private final Publisher mImpl;

    PublisherAdapter(Publisher publisher) {
        this.mImpl = publisher;
    }

    @Override
    public void publish(byte[] message) throws SdvGatewayRuntimeException {
        mImpl.publish(message);
    }

    @Override
    public void destroyPublication() throws SdvGatewayRuntimeException {
        mImpl.destroyPublication();
    }
}
