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
 * A subscriber for reading the Data Tunnel messages of a publication.
 *
 * <p>The class acts as the context for a Data Tunnel publication subscription, allow the user to
 * read message(s) or close the subscription.
 */
public final class Subscription {
  private static final String TAG = "SdvGatewayClientSubscription";

  private static final int SUBSCRIPTIONNOTIFICATIONTYPE_DATAAVAILABLE = 1;
  private static final int SUBSCRIPTIONNOTIFICATIONTYPE_PUBLICATIONDESTROYED = 2;

  private final long mPublicationHandle;
  private final SubscriptionNotificationListener mListener;

  /**
   * Metadata for the publisher unit. Informs the subscriber of the publisher version, message size,
   * and maximum message count.
   */
  public final PublisherUnitMetadata metadata;

  // Package private constructor.
  Subscription(
      long publicationHandle,
      PublisherUnitMetadata publisherUnitMetadata,
      SubscriptionNotificationListener listener) {
    mPublicationHandle = publicationHandle;
    mListener = listener;
    this.metadata = publisherUnitMetadata;
  }

  void notify(int notificationType) {
    if (mListener == null) {
      return;
    }
    if (notificationType == SUBSCRIPTIONNOTIFICATIONTYPE_DATAAVAILABLE) {
      mListener.onSubscriptionNotification(this, SubscriptionNotificationType.DataAvailable);
    } else if (notificationType == SUBSCRIPTIONNOTIFICATIONTYPE_PUBLICATIONDESTROYED) {
      mListener.onSubscriptionNotification(this, SubscriptionNotificationType.PublicationDestroyed);
    }
  }

  /**
   * Read one message from the Data Tunnel publication.
   *
   * <p>A SdvGatewayRuntimeException with status DATA_LOSS is thrown when buffer overflow happens
   * and messages have been skipped.
   *
   * @throws SdvGatewayRuntimeException containing an error code and an error message in case of SDV
   *     Gateway specific failure (e.g. publication does not exist anymore).
   * @return the message or null if no message is available for reading.
   */
  public byte[] readMessage() throws SdvGatewayRuntimeException {
    return JniClient.nativeReadMessage(mPublicationHandle, metadata.messageSizeBytes);
  }

  /**
   * Read at most desiredMessageCount messages from the Data Tunnel publication.
   *
   * @param desiredMessageCount the desired message count to read.
   * @throws SdvGatewayRuntimeException containing an error code and an error message in case of SDV
   *     Gateway specific failure (e.g. publication does not exist anymore).
   * @return the messages that have been read (can be less than the desired count) or null if no
   *     message is available for reading.
   */
  public List<byte[]> readMessageList(int desiredMessageCount) throws SdvGatewayRuntimeException {
    return JniClient.nativeReadMessageList(
        mPublicationHandle, metadata.messageSizeBytes, desiredMessageCount);
  }

  /**
   * Read at most desiredMessageCount latest messages from the Data Tunnel publication.
   *
   * <p>SdvGatewayRuntimeException with ASDVGateway_StatusCode_DATA_LOSS is thrown when buffer
   * overflow happens.
   *
   * <p>All available messages from the FMQ are consumed by this call: if the destination buffer can
   * fit more messages than what is available in the FMQ - older messages are skipped.
   *
   * <p>For example if the FMQ has 5 messages available and this API is called with a destination
   * buffer that fits 2 messages: the oldest 3 messages are skipped and the latest 2 messages are
   * filled in the destination buffer, leaving 0 messages available for reading in the FMQ.
   *
   * @param desiredMessageCount the desired message count to read.
   * @throws SdvGatewayRuntimeException containing an error code and an error message in case of SDV
   *     Gateway specific failure (e.g. publication does not exist anymore).
   * @return the messages that have been read (can be less than the desired count) or null if no
   *     message is available for reading.
   */
  public List<byte[]> readLatestAvailableMessageList(int desiredMessageCount)
      throws SdvGatewayRuntimeException {
    return JniClient.nativeReadLatestAvailableMessageList(
        mPublicationHandle, metadata.messageSizeBytes, desiredMessageCount);
  }

  /**
   * Closes the subscription.
   *
   * @throws SdvGatewayRuntimeException containing an error code and an error message in case of SDV
   *     Gateway specific failure.
   */
  public void close() throws SdvGatewayRuntimeException {
    JniClient.nativeCloseSubscription(mPublicationHandle);
  }
}
