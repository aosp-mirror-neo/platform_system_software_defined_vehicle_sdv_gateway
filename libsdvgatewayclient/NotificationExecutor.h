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

#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>

namespace android::sdv::gateway::client {

/**
 * NotificationExecutor
 * Executes asynchronous notification tasks on a separate worker thread.
 *
 * Note: All enqueued tasks are executed sequentially on this single worker thread.
 * Blocking or long-running tasks should be avoided as they will block other notifications.
 *
 * Upon destruction, pending enqueued tasks are not executed before joining the worker thread.
 */
class NotificationExecutor final {
public:
    NotificationExecutor();
    ~NotificationExecutor();

    // Prevent copying and moving
    NotificationExecutor(const NotificationExecutor&) = delete;
    NotificationExecutor& operator=(const NotificationExecutor&) = delete;
    NotificationExecutor(NotificationExecutor&&) = delete;
    NotificationExecutor& operator=(NotificationExecutor&&) = delete;

    void enqueue(std::function<void()> task);

private:
    void run();

    std::mutex mMutex;
    std::condition_variable mCv;
    std::queue<std::function<void()>> mTasks;
    std::atomic<bool> mShouldShutDown = false;
    std::jthread mWorker;
};

}  // namespace android::sdv::gateway::client
