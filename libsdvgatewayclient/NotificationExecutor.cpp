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

NotificationExecutor::NotificationExecutor() : mWorker(&NotificationExecutor::run, this) {}

NotificationExecutor::~NotificationExecutor() {
    mShouldShutDown = true;
    mCv.notify_all();
    // Implicit join to mWorker on destruction
}

void NotificationExecutor::enqueue(std::function<void()> task) {
    if (!task) {
        LOG(ERROR) << "Attempted to enqueue a null task!";
        return;
    }
    std::unique_lock<std::mutex> guard(mMutex);
    if (mShouldShutDown) {
        guard.unlock();
        LOG(ERROR) << "NotificationExecutor::enqueue called after destructor started!";
        return;
    }
    mTasks.push(std::move(task));
    guard.unlock();
    mCv.notify_one();
}

void NotificationExecutor::run() {
    while (!mShouldShutDown) {
        std::unique_lock<std::mutex> guard(mMutex);
        mCv.wait(guard, [this]() { return mShouldShutDown || !mTasks.empty(); });
        if (mShouldShutDown) {
            break;
        }
        auto task = std::move(mTasks.front());
        mTasks.pop();
        guard.unlock();
        task();
    }
}

}  // namespace android::sdv::gateway::client
