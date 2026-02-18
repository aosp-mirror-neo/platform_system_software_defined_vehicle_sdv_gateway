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

/** Metadata about a Publisher Unit registered with Service Discovery */
public final class PublisherUnitMetadata {
  public final int version;

  /** The number of bytes contained in each Data Tunnel message of the publication */
  public final int messageSizeBytes;

  /** The maximum message count for the Data Tunnel publication */
  public final int messageCount;

  /** The value holder property for the Data Tunnel publication */
  public final byte[] valueHolder;

  /** The name of the topic this publisher will send messages to. */
  public final String topicName;

  /**
   * Creates the publisher unit metadata used by Data Tunnel publications.
   *
   * @param version of the publisher service unit.
   * @param messageSizeBytes the number of bytes contained in each Data Tunnel message.
   * @param messageCount the maximum number of messages of the Data Tunnel publication.
   * @param valueHolder a metadata byte array for the Data Tunnel publication service that can be
   *     read by subscribers.
   */
  public PublisherUnitMetadata(
      int version, int messageSizeBytes, int messageCount, byte[] valueHolder) {
    this(version, messageSizeBytes, messageCount, valueHolder, /* topicName = */ "");
  }

  /**
   * Creates the publisher unit metadata used by Data Tunnel publications.
   *
   * @param version of the publisher service unit.
   * @param messageSizeBytes the number of bytes contained in each Data Tunnel message.
   * @param messageCount the maximum number of messages of the Data Tunnel publication.
   * @param valueHolder a metadata byte array for the Data Tunnel publication service that can be
   *     read by subscribers.
   * @param topicName The name of the topic this publisher will send messages to.
   */
  public PublisherUnitMetadata(
      int version, int messageSizeBytes, int messageCount, byte[] valueHolder, String topicName) {
    this.version = version;
    this.messageSizeBytes = messageSizeBytes;
    this.messageCount = messageCount;
    this.valueHolder = valueHolder;
    this.topicName = topicName;
  }

  @Override
  public String toString() {
    StringBuilder sb = new StringBuilder();
    sb.append("version: ");
    sb.append(version);
    sb.append(", messageSizeBytes: ");
    sb.append(messageSizeBytes);
    sb.append(", messageCount: ");
    sb.append(messageCount);
    sb.append(", valueHolder: ");
    if (valueHolder == null) {
      sb.append("null");
    } else {
      for (byte b : valueHolder) {
        sb.append(String.format("%02X ", b));
      }
    }
    sb.append(", topicName: \"");
    sb.append(topicName);
    sb.append("\"");
    return sb.toString();
  }
}
