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

#define LOG_TAG "libsdvgatewayclient"

#include "AuthoritiesListenerImpl.h"

#include <log/log.h>

#include <chrono>

namespace android::sdv::gateway::client {
namespace {
using ndk::ScopedAStatus;

// The callback should be immediately called after being set. 5 seconds is generous.
constexpr int kFirstNotificationTimeoutSeconds = 5;
}  // namespace

AuthoritiesListenerImpl::AuthoritiesListenerImpl(
        std::function<void(const std::string&)> onAuthoritiesChangedCallback) :
      mOnAuthoritiesChangedCallback(std::move(onAuthoritiesChangedCallback)),
      mIsNotifiedOnce(false) {}

ScopedAStatus AuthoritiesListenerImpl::onAuthoritiesChanged(const std::string& authoritiesListPem) {
    if (mOnAuthoritiesChangedCallback) {
        mOnAuthoritiesChangedCallback(authoritiesListPem);
    }

    std::unique_lock guard(mMutex);
    mIsNotifiedOnce = true;
    guard.unlock();
    mConditionVariable.notify_all();
    return ScopedAStatus::ok();
}

bool AuthoritiesListenerImpl::waitForFirstNotificationOrTimeout() {
    std::unique_lock guard(mMutex);
    mConditionVariable.wait_for(guard, std::chrono::seconds(kFirstNotificationTimeoutSeconds),
                                [this]() { return mIsNotifiedOnce; });
    return mIsNotifiedOnce;
}

}  // namespace android::sdv::gateway::client
