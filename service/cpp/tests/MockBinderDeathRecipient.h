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

#include <android/binder_manager.h>
#include <gmock/gmock.h>

namespace android::sdv::gateway {
namespace test {

class MockBinderDeathRecipient {
public:
    MockBinderDeathRecipient() = default;
    virtual ~MockBinderDeathRecipient() = default;
    MOCK_METHOD(AIBinder_DeathRecipient*, AIBinder_DeathRecipient_new,
                (AIBinder_DeathRecipient_onBinderDied));
    MOCK_METHOD(void, AIBinder_DeathRecipient_setOnUnlinked,
                (AIBinder_DeathRecipient*, AIBinder_DeathRecipient_onBinderUnlinked));
    MOCK_METHOD(void, AIBinder_DeathRecipient_delete, (AIBinder_DeathRecipient*));

    MOCK_METHOD(int, AIBinder_linkToDeath, (AIBinder*, AIBinder_DeathRecipient*, void*));
    MOCK_METHOD(int, AIBinder_unlinkToDeath, (AIBinder*, AIBinder_DeathRecipient*, void*));

    // Set a weak reference to the mocked Binder NDK functions used by for the linkToDeath
    // functionality. The real implementation is used once the instance is deleted.
    static void setWeakInstance(std::weak_ptr<MockBinderDeathRecipient> instance);
};

}  // namespace test
}  // namespace android::sdv::gateway
