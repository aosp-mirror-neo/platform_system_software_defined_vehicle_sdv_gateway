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

#include "NotificationExecutor.h"

#include <android-base/logging.h>

namespace android::sdv::gateway::client {

NotificationExecutor::NotificationExecutor() : mWorker([this](std::stop_token st) { run(st); }) {}

NotificationExecutor::~NotificationExecutor() {
    if (mWorker.joinable()) {
        mWorker.request_stop();
        mWorker.join();
    }
}

void NotificationExecutor::enqueue(std::function<void()> task) {
    if (!task) {
        LOG(ERROR) << "Attempted to enqueue a null task!";
        return;
    }
    std::unique_lock<std::mutex> guard(mMutex);
    if (mWorker.get_stop_token().stop_requested()) {
        guard.unlock();
        LOG(ERROR) << "NotificationExecutor::enqueue called after destructor started!";
        return;
    }
    mTasks.push(std::move(task));
    guard.unlock();
    mCv.notify_one();
}

void NotificationExecutor::run(std::stop_token stoken) {
    while (!stoken.stop_requested()) {
        std::unique_lock<std::mutex> guard(mMutex);
        mCv.wait(guard, stoken,
                 [this, &stoken]() { return stoken.stop_requested() || !mTasks.empty(); });
        if (stoken.stop_requested()) {
            break;
        }
        auto task = std::move(mTasks.front());
        mTasks.pop();
        guard.unlock();
        task();
    }
}

}  // namespace android::sdv::gateway::client
