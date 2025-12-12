// Copyright 2024 Google LLC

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
