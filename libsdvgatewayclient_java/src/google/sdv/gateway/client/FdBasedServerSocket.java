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
import android.util.Log;

import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.InetAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.net.SocketAddress;
import java.net.SocketException;
import java.nio.channels.ServerSocketChannel;

/**
 * A {@link ServerSocket} implementation based on a pair of {@link InputStream} and {@link
 * OutputStream}.
 *
 * <p>Most of the APIs here throw UnsupportedOperationException or have a stubbed out
 * implementation. This is because gRPC takes a ServerSocket so that it is able to read and write
 * from the input and output streams and a lot of the APIs can be treated as no-ops.
 *
 * <p>This ServerSocket#accept method will only return a single server socket. Clients are expected
 * to close this ServerSocket after receiving a {@link FdBasedSocket}. Any additional calls on
 * accept will wait indefinitely.
 */
final class FdBasedServerSocket extends ServerSocket {
  private static final String TAG = "SdvGatewayClient";

  private final ParcelFileDescriptor mServerSocketPFD;
  private final FdBasedSocket mServerSocket;

  public FdBasedServerSocket(ParcelFileDescriptor serverSocketPFD) throws IOException {
    if (serverSocketPFD == null) {
      throw new IllegalArgumentException("serverSocketPFD is null");
    }
    this.mServerSocketPFD = serverSocketPFD;
    this.mServerSocket = new FdBasedSocket(serverSocketPFD);
  }

  @Override
  public void bind(SocketAddress endpoint) throws IOException {
    // No-op, bind was called on the socket fd in native code.
  }

  @Override
  public void bind(SocketAddress endpoint, int backlog) throws IOException {
    // No-op, bind was called on the socket fd in native code.
  }

  @Override
  public InetAddress getInetAddress() {
    // Required by the TLS implementation to not throw.
    return mServerSocket.getInetAddress();
  }

  @Override
  public int getLocalPort() {
    // Logs and error and throws when called. Not supported and not called.
    return mServerSocket.getLocalPort();
  }

  @Override
  public SocketAddress getLocalSocketAddress() {
    // Requires stable value for OkHttp internal logging.
    return mServerSocket.getLocalSocketAddress();
  }

  @Override
  public Socket accept() throws IOException {
    try {
      ParcelFileDescriptor clientSocketFd =
          SdvGatewayClientWithOpaqueRpc.socketAccept(mServerSocketPFD);
      return new FdBasedSocket(clientSocketFd);
    } catch (SdvGatewayRuntimeException e) {
      SocketException se =
          new SocketException("FdBasedServerSocket.accept() failed during native call");
      se.initCause(e);
      throw se;
    }
  }

  @Override
  public void close() throws IOException {
    mServerSocket.close();
  }

  @Override
  public ServerSocketChannel getChannel() {
    Log.w(TAG, "getChannel() not supported on FdBasedServerSocket");
    throw new UnsupportedOperationException("FdBasedServerSocket.getChannel() not supported");
  }

  @Override
  public boolean isBound() {
    return mServerSocket.isBound();
  }

  @Override
  public boolean isClosed() {
    return mServerSocket.isClosed();
  }

  @Override
  public void setSoTimeout(int timeout) throws SocketException {
    mServerSocket.setSoTimeout(timeout);
  }

  @Override
  public int getSoTimeout() throws IOException {
    return mServerSocket.getSoTimeout();
  }

  @Override
  public void setReuseAddress(boolean on) {
    mServerSocket.setReuseAddress(on);
  }

  @Override
  public boolean getReuseAddress() {
    return mServerSocket.getReuseAddress();
  }

  @Override
  public void setReceiveBufferSize(int size) {
    mServerSocket.setReceiveBufferSize(size);
  }

  @Override
  public int getReceiveBufferSize() {
    return mServerSocket.getReceiveBufferSize();
  }

  @Override
  public void setPerformancePreferences(int connectionTime, int latency, int bandwidth) {
    mServerSocket.setPerformancePreferences(connectionTime, latency, bandwidth);
  }
}
