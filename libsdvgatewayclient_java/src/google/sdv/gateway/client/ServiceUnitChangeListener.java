// Copyright 2025 Google LLC
package google.sdv.gateway.client;

/** Listener for receiving notification for service unit changes. */
public interface ServiceUnitChangeListener {
  /**
   * Called when a service unit has been registered on unregistered.
   *
   * @param eventType the change type to the service unit (registered or unregistered).
   * @param serviceUnitDefinition describes the changed service unit.
   */
  public void onServiceUnitChanged(
      ServiceUnitChangeEventType eventType, ServiceUnitDefinition serviceUnitDefinition);
}
