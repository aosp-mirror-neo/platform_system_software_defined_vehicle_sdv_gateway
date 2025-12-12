// Copyright 2024 Google LLC

#pragma once

#include <aidl/google/sdv/gateway/ca/BnAuthoritiesListener.h>

#include <condition_variable>
#include <functional>
#include <mutex>
#include <string>

namespace android::sdv::gateway::client {

class AuthoritiesListenerImpl : public aidl::google::sdv::gateway::ca::BnAuthoritiesListener {
public:
    AuthoritiesListenerImpl(std::function<void(const std::string&)> onAuthoritiesChangedCallback);
    ~AuthoritiesListenerImpl() = default;

    ndk::ScopedAStatus onAuthoritiesChanged(const std::string& in_authoritiesListPem) override;
    bool waitForFirstNotificationOrTimeout();

private:
    std::function<void(const std::string&)> mOnAuthoritiesChangedCallback;
    std::mutex mMutex;
    std::condition_variable mConditionVariable;
    bool mIsNotifiedOnce;
};

}  // namespace android::sdv::gateway::client
