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

/**
 * SdvGatewayRuntimeException exposes SDV Gateway specific errors to a client. The SDV Gateway error
 * code and a string error message are exposed by the {@link #getSdvGatewayStatusCode()} and by the
 * {@link #getMessage()} methods.
 */
public final class SdvGatewayRuntimeException extends RuntimeException {
  private final int statusCode;

  public SdvGatewayRuntimeException(
      SdvGatewayStatusCode statusCode, String errorMessage, Throwable cause) {
    super(errorMessage, cause);
    this.statusCode = statusCode.ordinal();
  }

  public SdvGatewayRuntimeException(SdvGatewayStatusCode statusCode, String errorMessage) {
    super(errorMessage);
    this.statusCode = statusCode.ordinal();
  }

  public SdvGatewayRuntimeException(int statusCode, String errorMessage) {
    super(errorMessage);
    this.statusCode = statusCode;
  }

  /**
   * @return SDV Gateway specific error code. The error code is useful in conjuncture with the error
   *     message retrieved by calling {@link #getMessage()}.
   */
  public SdvGatewayStatusCode getSdvGatewayStatusCode() {
    SdvGatewayStatusCode[] values = SdvGatewayStatusCode.values();
    if (statusCode >= 0 && statusCode < values.length) {
      return values[statusCode];
    }
    return SdvGatewayStatusCode.UNKNOWN;
  }

  @Override
  public String getMessage() {
    return super.getMessage()
        + " (statusCode "
        + statusCode
        + ": "
        + getSdvGatewayStatusCode()
        + ")";
  }
}
