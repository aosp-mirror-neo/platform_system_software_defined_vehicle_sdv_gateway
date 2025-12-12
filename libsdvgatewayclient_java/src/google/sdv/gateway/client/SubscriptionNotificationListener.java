// Copyright 2024 Google LLC
package google.sdv.gateway.client;

/** Listener for receiving Data Tunnel updates for a publication. */
public interface SubscriptionNotificationListener {
  /**
   * Notifies of an event type for the subscription
   *
   * @param subscription the Data Tunnel publication affected by the notification. Can be used to
   *     read messages.
   * @param notificationType the type of Data Tunnel notification (e.g. data available)
   */
  public void onSubscriptionNotification(
      Subscription subscription, SubscriptionNotificationType notificationType);
}
