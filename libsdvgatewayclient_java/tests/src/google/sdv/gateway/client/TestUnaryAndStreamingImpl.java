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

import com.android.sdv.test.grpclibrary.TestRequest;
import com.android.sdv.test.grpclibrary.TestResponse;
import com.android.sdv.test.grpclibrary.TestUnaryAndStreamingServiceGrpc;

import io.grpc.stub.StreamObserver;

class TestUnaryAndStreamingServiceImpl
    extends TestUnaryAndStreamingServiceGrpc.TestUnaryAndStreamingServiceImplBase {
  @Override
  public void doUnaryCall(TestRequest request, StreamObserver<TestResponse> responseObserver) {
    TestResponse reply =
        TestResponse.newBuilder().setResponse("Unary response for " + request.getRequest()).build();
    responseObserver.onNext(reply);
    responseObserver.onCompleted();
  }

  @Override
  public StreamObserver<TestRequest> doStreamingCall(
      StreamObserver<TestResponse> responseObserver) {
    // Responds to each streaming message with a response.
    return new StreamObserver<TestRequest>() {
      @Override
      public void onNext(TestRequest request) {
        TestResponse reply =
            TestResponse.newBuilder()
                .setResponse("Streaming response for " + request.getRequest())
                .build();
        responseObserver.onNext(reply);
      }

      @Override
      public void onError(Throwable t) {
        responseObserver.onError(t);
      }

      @Override
      public void onCompleted() {
        responseObserver.onCompleted();
      }
    };
  }

  @Override
  public StreamObserver<TestRequest> doClientStreamingCall(
      StreamObserver<TestResponse> responseObserver) {
    // Concatenates all the request messages in the single response.
    return new StreamObserver<TestRequest>() {
      String msg = "";
      int count = 0;

      @Override
      public void onNext(TestRequest request) {
        count++;
        msg += " " + request.getRequest();
      }

      @Override
      public void onError(Throwable t) {
        responseObserver.onError(t);
      }

      @Override
      public void onCompleted() {
        TestResponse reply =
            TestResponse.newBuilder()
                .setResponse("Client streaming response for " + count + " messages:" + msg)
                .build();
        responseObserver.onNext(reply);
        responseObserver.onCompleted();
      }
    };
  }

  @Override
  public void doServerStreamingCall(
      TestRequest request, StreamObserver<TestResponse> responseObserver) {
    for (int i = 0; i < 3; i++) {
      TestResponse reply =
          TestResponse.newBuilder()
              .setResponse("Server streaming response #" + (i + 1) + " for " + request.getRequest())
              .build();
      responseObserver.onNext(reply);
    }
    responseObserver.onCompleted();
  }
}
