// Copyright 2024 Google LLC
package google.sdv.gateway.client;

/** A publisher for writing Data Tunnel messages to a publication. */
public final class Publisher {
  private static final String TAG = "SdvGatewayClientPublisher";

  private final long mPublicationHandle;
  private final int mMessageSizeBytes;

  // Package private constructor.
  Publisher(long publicationHandle, PublisherUnitMetadata publisherUnitMetadata) {
    mPublicationHandle = publicationHandle;
    mMessageSizeBytes = publisherUnitMetadata.messageSizeBytes;
  }

  /**
   * Publishes the message to a Data Tunnel of the publication. The message is expected to be
   * serialized by SerializeDelimitedToCodedStream. Messages with a size smaller than the
   * messageSizeBytes specified on publisher creation in the @{see PublisherUnitMetadata} are padded
   * with the 0s.
   *
   * <p>For example if messageSizeBytes = 8, the message [1,2,3,4,5] will be published as
   * [1,2,3,4,5,0,0,0], with 3 bytes of padding added at the end to reach the message size.
   *
   * @param message to publish to the SDV Data Tunnel publication.
   * @throws SdvGatewayRuntimeException containing an error code and an error message in case of SDV
   *     Gateway specific failure.
   */
  public void publish(byte[] message) throws SdvGatewayRuntimeException {
    JniClient.nativePublishMessage(mPublicationHandle, message, mMessageSizeBytes);
  }

  /**
   * Destroys the publication. Attempts to publish messages after destroying a publication will
   * fail.
   *
   * @throws SdvGatewayRuntimeException containing an error code and an error message in case of SDV
   *     Gateway specific failure.
   */
  public void destroyPublication() throws SdvGatewayRuntimeException {
    JniClient.nativeDestroyPublication(mPublicationHandle);
  }
}
