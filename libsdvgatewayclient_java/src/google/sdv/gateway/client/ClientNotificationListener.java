// Copyright 2025 Google LLC
package google.sdv.gateway.client;

/** Listener for client state notifications. */
public interface ClientNotificationListener {
  /**
   * Receive a SDV Gateway client notification.
   *
   * @param notificationType the type of notification
   */
  public void onClientNotification(ClientNotificationType notificationType);
}
