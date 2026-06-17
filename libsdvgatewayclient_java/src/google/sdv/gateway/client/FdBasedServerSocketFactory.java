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

import android.os.ParcelFileDescriptor;

import java.io.IOException;
import java.net.InetAddress;
import java.net.ServerSocket;

import javax.net.ServerSocketFactory;

/**
 * A ServerSocketFactory that produces {@link FdBasedServerSocket} instances. This is used to
 * provide support for gRPC servers with an underlying server socket file descriptor.
 */
final class FdBasedServerSocketFactory extends ServerSocketFactory {

  private final ParcelFileDescriptor mServerSocketPFD;

  public FdBasedServerSocketFactory(ParcelFileDescriptor serverSocketPFD) {
    if (serverSocketPFD == null) {
      throw new IllegalArgumentException("serverSocketPFD is null");
    }
    mServerSocketPFD = serverSocketPFD;
  }

  @Override
  public ServerSocket createServerSocket(int port) throws IOException {
    return createServerSocketInternal();
  }

  @Override
  public ServerSocket createServerSocket() throws IOException {
    return createServerSocketInternal();
  }

  @Override
  public ServerSocket createServerSocket(int port, int backlog, InetAddress ifAddress)
      throws IOException {
    return createServerSocketInternal();
  }

  @Override
  public ServerSocket createServerSocket(int port, int backlog) throws IOException {
    return createServerSocketInternal();
  }

  private ServerSocket createServerSocketInternal() throws IOException {
    if (mServerSocketPFD.getFd() < 0) {
      throw new IOException(
          "Unable to create FdBasedServerSocket because the provided fd is invalid");
    }
    return new FdBasedServerSocket(mServerSocketPFD);
  }
}
