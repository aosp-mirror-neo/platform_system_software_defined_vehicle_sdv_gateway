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
