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
import java.net.Socket;

import javax.net.SocketFactory;

/**
 * A SocketFactory that produces {@link FdBasedSocket} instances based on a socket file descriptor.
 * This is used to provide support for gRPC channels backed by a bi-directional stream.
 */
final class FdBasedSocketFactory extends SocketFactory {

  private final ParcelFileDescriptor mSocketPFD;

  public FdBasedSocketFactory(ParcelFileDescriptor socketPFD) {
    mSocketPFD = socketPFD;
  }

  @Override
  public Socket createSocket() throws IOException {
    if (mSocketPFD.getFd() < 0) {
      throw new IOException("Invalid file descriptor");
    }
    return new FdBasedSocket(mSocketPFD);
  }

  @Override
  public Socket createSocket(String host, int port) throws IOException {
    return createSocket();
  }

  @Override
  public Socket createSocket(String host, int port, InetAddress localHost, int localPort)
      throws IOException {
    return createSocket();
  }

  @Override
  public Socket createSocket(InetAddress host, int port) throws IOException {
    return createSocket();
  }

  @Override
  public Socket createSocket(InetAddress address, int port, InetAddress localAddress, int localPort)
      throws IOException {
    return createSocket();
  }
}
