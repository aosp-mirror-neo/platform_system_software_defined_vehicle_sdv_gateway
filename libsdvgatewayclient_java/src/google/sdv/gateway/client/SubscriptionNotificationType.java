// Copyright 2024 Google LLC
package google.sdv.gateway.client;

/** Notification type for Data Tunnel publication subscriptions */
public enum SubscriptionNotificationType {
  /** Message(s) available for reading. */
  DataAvailable,

  /**
   * The publication has been destroyed. Unread messages could still be available in the FMQ, but no
   * new messages will be made available after this point.
   */
  PublicationDestroyed,
}
