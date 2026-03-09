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

import java.util.List;

/**
 * An implementation of {@link SubscriptionInterface} that calls the underlying
 * {@link Subscription}.
 */
class SubscriptionAdapter implements SdvComms.Subscription {
  private final Subscription mImpl;

  SubscriptionAdapter(Subscription subscription) {
    this.mImpl = subscription;
  }

  @Override
  public PublisherUnitMetadata getMetadata() {
    return mImpl.metadata;
  }

  @Override
  public byte[] readMessage() throws SdvGatewayRuntimeException {
    return mImpl.readMessage();
  }

  @Override
  public List<byte[]> readMessageList(int desiredMessageCount) throws SdvGatewayRuntimeException {
    return mImpl.readMessageList(desiredMessageCount);
  }

  @Override
  public List<byte[]> readLatestAvailableMessageList(int desiredMessageCount)
  throws SdvGatewayRuntimeException {
    return mImpl.readLatestAvailableMessageList(desiredMessageCount);
  }

  @Override
  public void close() throws SdvGatewayRuntimeException {
    mImpl.close();
  }
}
