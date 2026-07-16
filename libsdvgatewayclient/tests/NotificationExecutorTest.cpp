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

#include <gtest/gtest.h>

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <vector>

namespace android::sdv::gateway::client::test {

TEST(NotificationExecutorTest, ExecutesTasksAsynchronously) {
    NotificationExecutor executor;
    std::mutex mutex;
    std::condition_variable cv;
    bool executed = false;
    std::thread::id taskThreadId;

    executor.enqueue([&]() {
        std::lock_guard<std::mutex> lock(mutex);
        executed = true;
        taskThreadId = std::this_thread::get_id();
        cv.notify_one();
    });

    std::unique_lock<std::mutex> lock(mutex);
    cv.wait(lock, [&]() { return executed; });

    EXPECT_TRUE(executed);
    EXPECT_NE(taskThreadId, std::this_thread::get_id());
}

TEST(NotificationExecutorTest, ExecutesTasksInOrder) {
    NotificationExecutor executor;
    std::mutex mutex;
    std::condition_variable cv;
    std::vector<int> results;

    const int kNumTasks = 5;

    for (int i = 0; i < kNumTasks; ++i) {
        executor.enqueue([&results, &mutex, &cv, i]() {
            std::lock_guard<std::mutex> lock(mutex);
            results.push_back(i);
            cv.notify_one();
        });
    }

    std::unique_lock<std::mutex> lock(mutex);
    cv.wait(lock, [&results]() { return results.size() == kNumTasks; });

    ASSERT_EQ(results.size(), kNumTasks);
    for (int i = 0; i < kNumTasks; ++i) {
        EXPECT_EQ(results[i], i);
    }
}

TEST(NotificationExecutorTest, DoesNotStarPendingTasksOnDestruction) {
    std::mutex mutex;
    std::condition_variable cv;
    bool firstTaskStarted = false;
    bool firstTaskCompleted = false;
    bool secondTaskExecuted = false;

    {
        NotificationExecutor executor;
        executor.enqueue([&]() {
            {
                std::lock_guard<std::mutex> lock(mutex);
                firstTaskStarted = true;
            }
            cv.notify_one();
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            {
                std::lock_guard<std::mutex> lock(mutex);
                firstTaskCompleted = true;
            }
        });

        std::unique_lock<std::mutex> lock(mutex);
        cv.wait(lock, [&]() { return firstTaskStarted; });

        executor.enqueue([&]() {
            std::lock_guard<std::mutex> lock(mutex);
            secondTaskExecuted = true;
        });
    }  // executor goes out of scope here

    std::lock_guard<std::mutex> lock(mutex);
    EXPECT_TRUE(firstTaskCompleted);
    EXPECT_FALSE(secondTaskExecuted);
}

}  // namespace android::sdv::gateway::client::test
