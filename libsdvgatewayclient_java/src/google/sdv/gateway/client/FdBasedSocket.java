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
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.FilterInputStream;
import java.io.FilterOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.InetAddress;
import java.net.Socket;
import java.net.SocketAddress;
import java.net.SocketException;
import java.net.UnknownHostException;
import java.nio.channels.SocketChannel;
import java.util.concurrent.atomic.AtomicInteger;

/**
 * A {@link Socket} implementation based on a client or server socket file descriptor.
 *
 * <p>Most of the APIs here throw UnsupportedOperationException or have a stubbed out
 * implementation. This is because gRPC takes a socket so that it is able to read and write from the
 * input and output streams and a lot of the APIs can be treated as no-ops.
 */
final class FdBasedSocket extends Socket {
  private static final String TAG = "SdvGatewayClient";

  private static final InetAddress sFakeLocalAddress = InetAddress.getLoopbackAddress();
  private static final InetAddress sFakeRemoteAddress;
  private static final AtomicInteger sCurrentPort = new AtomicInteger(1024);

  static {
    try {
      sFakeRemoteAddress = InetAddress.getByAddress(/* hostname */ null, new byte[] {127, 0, 0, 2});
    } catch (UnknownHostException e) {
      // Cannot happen because the hostname is null.
      throw new RuntimeException(e);
    }
  }

  // The port and address are used for SSL context caching and logging purposes by OkHttp. Avoid
  // repetition of (address, port) between different sockets, and provide constant values for one
  // socket to avoid inconsistent logging and SSL caching issues.
  private final SocketAddress mLocalSocketAddress;
  private final SocketAddress mRemoteSocketAddress;
  private final int mPort;
  private final String mLogPrefix;

  // Sync on internal lock object instead of this object. Avoids locking issues due to callers using
  // the socket object for synchronization.
  private final Object mLock = new Object();
  private final ParcelFileDescriptor mSocketPFD;
  private final FileInputStream mInputStream;
  private final FileOutputStream mOutputStream;

  private boolean mIsClosed = false;
  private boolean mIsInputShutdown = false;
  private boolean mIsOutputShutdown = false;

  public FdBasedSocket(ParcelFileDescriptor socketPFD) throws IOException {
    if (socketPFD == null) {
      throw new IllegalArgumentException("serverSocketPFD is null");
    }
    mLocalSocketAddress = new SocketAddress() {};
    mRemoteSocketAddress = new SocketAddress() {};
    mPort = sCurrentPort.getAndIncrement();
    mSocketPFD = socketPFD;
    final var fileDescriptor = mSocketPFD.getFileDescriptor();
    mInputStream = new FileInputStream(fileDescriptor);
    mOutputStream = new FileOutputStream(fileDescriptor);
    mLogPrefix = "FdBasedSocket(fd=" + mSocketPFD.getFd() + ") ";
    logWithPrefix("constructor");
  }

  @Override
  public void bind(SocketAddress bindpoint) {
    // No-op as bind was called on the socket fd in native code.
  }

  @Override
  public void close() throws IOException {
    logWithPrefix("close");
    synchronized (mLock) {
      if (mIsClosed) {
        return;
      }
      mIsClosed = true;
      mSocketPFD.close();
    }
  }

  @Override
  public void connect(SocketAddress endpoint) {
    // No-op as the streams are already connected.
  }

  @Override
  public void connect(SocketAddress endpoint, int timeout) {
    // No-op as the streams are already connected.
  }

  @Override
  public SocketChannel getChannel() {
    logWithPrefix("getChannel");
    throw new UnsupportedOperationException("Unsupported operation getChannel()");
  }

  @Override
  public InetAddress getInetAddress() {
    // Required by the TLS implementation to not throw.
    return sFakeRemoteAddress;
  }

  @Override
  public InputStream getInputStream() throws IOException {
    if (mInputStream == null) {
      throw new IOException("Invalid InputStream because it was null!");
    }
    return new FilterInputStream(mInputStream) {
      @Override
      public void close() throws IOException {
        FdBasedSocket.this.close();
      }
    };
  }

  @Override
  public boolean getKeepAlive() {
    logWithPrefix("getKeepAlive");
    throw new UnsupportedOperationException("Unsupported operation getKeepAlive()");
  }

  @Override
  public InetAddress getLocalAddress() {
    return sFakeLocalAddress;
  }

  @Override
  public int getLocalPort() {
    logWithPrefix("getLocalPort");
    throw new UnsupportedOperationException("Unsupported operation getLocalPort()");
  }

  @Override
  public SocketAddress getLocalSocketAddress() {
    // Requires stable value for OkHttp internal logging.
    return mLocalSocketAddress;
  }

  @Override
  public boolean getOOBInline() {
    logWithPrefix("getOOBInline");
    throw new UnsupportedOperationException("Unsupported operation getOOBInline()");
  }

  @Override
  public OutputStream getOutputStream() throws IOException {
    if (mOutputStream == null) {
      throw new IOException("Invalid OutputStream because it was null!");
    }
    return new FilterOutputStream(mOutputStream) {
      @Override
      public void close() throws IOException {
        FdBasedSocket.this.close();
      }
    };
  }

  @Override
  public int getPort() {
    // Required by the TLS implementation to not throw.
    return mPort;
  }

  @Override
  public int getReceiveBufferSize() {
    logWithPrefix("getReceiveBufferSize");
    throw new UnsupportedOperationException("Unsupported operation getReceiveBufferSize()");
  }

  @Override
  public SocketAddress getRemoteSocketAddress() {
    return mRemoteSocketAddress;
  }

  @Override
  public boolean getReuseAddress() {
    logWithPrefix("getReuseAddress");
    throw new UnsupportedOperationException("Unsupported operation getReuseAddress()");
  }

  @Override
  public int getSendBufferSize() throws SocketException {
    logWithPrefix("getSendBufferSize");
    throw toSocketException(
        new UnsupportedOperationException("Unsupported operation getSendBufferSize()"));
  }

  @Override
  public int getSoLinger() {
    logWithPrefix("getSoLinger");
    return -1; // unsupported
  }

  @Override
  public int getSoTimeout() throws SocketException {
    logWithPrefix("getSoTimeout");
    throw toSocketException(
        new UnsupportedOperationException("Unsupported operation getSoTimeout()"));
  }

  @Override
  public boolean getTcpNoDelay() {
    logWithPrefix("getTcpNoDelay");
    return true;
  }

  @Override
  public int getTrafficClass() {
    logWithPrefix("getTrafficClass");
    throw new UnsupportedOperationException("Unsupported operation getTrafficClass()");
  }

  @Override
  public boolean isBound() {
    // Stream is always bound when connected.
    return true;
  }

  @Override
  public boolean isClosed() {
    synchronized (mLock) {
      return mIsClosed;
    }
  }

  @Override
  public boolean isConnected() {
    return !isInputShutdown() && !isOutputShutdown();
  }

  @Override
  public boolean isInputShutdown() {
    synchronized (mLock) {
      return mIsInputShutdown;
    }
  }

  @Override
  public boolean isOutputShutdown() {
    synchronized (mLock) {
      return mIsOutputShutdown;
    }
  }

  @Override
  public void sendUrgentData(int data) {
    logWithPrefix("sendUrgentData");
    throw new UnsupportedOperationException("Unsupported operation sendUrgentData()");
  }

  @Override
  public void setKeepAlive(boolean on) {
    logWithPrefix("setKeepAlive");
    throw new UnsupportedOperationException("Unsupported operation setKeepAlive()");
  }

  @Override
  public void setOOBInline(boolean on) {
    logWithPrefix("setOOBInline");
    throw new UnsupportedOperationException("Unsupported operation setOOBInline()");
  }

  @Override
  public void setPerformancePreferences(int connectionTime, int latency, int bandwidth) {
    logWithPrefix("setPerformancePreferences");
    throw new UnsupportedOperationException("Unsupported operation setPerformancePreferences()");
  }

  @Override
  public void setReceiveBufferSize(int size) {
    logWithPrefix("setReceiveBufferSize");
    throw new UnsupportedOperationException("Unsupported operation setReceiveBufferSize()");
  }

  @Override
  public void setReuseAddress(boolean on) {
    logWithPrefix("setReuseAddress");
    throw new UnsupportedOperationException("Unsupported operation setReuseAddress()");
  }

  @Override
  public void setSendBufferSize(int size) throws SocketException {
    logWithPrefix("setSendBufferSize");
    throw toSocketException(
        new UnsupportedOperationException("Unsupported operation setSendBufferSize()"));
  }

  @Override
  public void setSoLinger(boolean on, int linger) {
    logWithPrefix("setSoLinger");
    throw new UnsupportedOperationException("Unsupported operation setSoLinger()");
  }

  @Override
  public void setSoTimeout(int timeout) throws SocketException {
    logWithPrefix("setSoTimeout");
    throw toSocketException(
        new UnsupportedOperationException("Unsupported operation setSoTimeout()"));
  }

  @Override
  public void setTcpNoDelay(boolean on) {
    logWithPrefix("setTcpNoDelay");
    // no-op
  }

  @Override
  public void setTrafficClass(int tc) {
    logWithPrefix("setTrafficClass");
    throw new UnsupportedOperationException("Unsupported operation setTrafficClass()");
  }

  @Override
  public void shutdownInput() throws IOException {
    synchronized (mLock) {
      if (mIsInputShutdown) {
        return;
      }
      mIsInputShutdown = true;
      if (mInputStream == null) {
        throw new IOException("Invalid InputStream because it was null!");
      } else {
        mInputStream.close();
      }
    }
  }

  @Override
  public void shutdownOutput() throws IOException {
    synchronized (mLock) {
      if (mIsOutputShutdown) {
        return;
      }
      mIsOutputShutdown = true;
      if (mOutputStream == null) {
        throw new IOException("Invalid OutputStream because it was null!");
      } else {
        mOutputStream.close();
      }
    }
  }

  private static SocketException toSocketException(Throwable e) {
    SocketException se = new SocketException();
    se.initCause(e);
    return se;
  }

  // TODO: b/489961782 - Remove the excessive logging.
  private void logWithPrefix(String message) {
    Log.d(TAG, mLogPrefix + message);
  }
}
