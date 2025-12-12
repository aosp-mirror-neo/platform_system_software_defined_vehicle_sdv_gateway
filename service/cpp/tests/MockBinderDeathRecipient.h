// Copyright 2025 Google LLC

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
