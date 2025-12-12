// Copyright 2025 Google LLC
#include "MockBinderDeathRecipient.h"

#include <dlfcn.h>

namespace android::sdv::gateway {
namespace test {

namespace {
std::weak_ptr<MockBinderDeathRecipient> gInstance;

}

void MockBinderDeathRecipient::setWeakInstance(std::weak_ptr<MockBinderDeathRecipient> instance) {
    gInstance = instance;
}

// Define new implementations for the binder methods that we want to mock. This forces the linker to
// use this implementation of the binder NDK functions.
//
// The mocked implementation is used only when gInstance holds a value to a valid shared
// reference. The real implementation is used when gInstance does not hold a value to a valid mocked
// implementation via dlsym loading the real NDK implementation.
extern "C" {
AIBinder_DeathRecipient* AIBinder_DeathRecipient_new(void (*onDeathCallback)(void*)) {
    auto instance = gInstance.lock();
    if (instance) {
        return instance->AIBinder_DeathRecipient_new(onDeathCallback);
    }
    using FuncType = AIBinder_DeathRecipient* (*)(void (*)(void*));
    static auto real_func = (FuncType)dlsym(RTLD_NEXT, "AIBinder_DeathRecipient_new");
    return real_func(onDeathCallback);
}

void AIBinder_DeathRecipient_delete(AIBinder_DeathRecipient* deathRecipient) {
    auto instance = gInstance.lock();
    if (instance) {
        instance->AIBinder_DeathRecipient_delete(deathRecipient);
        return;
    }
    using FuncType = void (*)(AIBinder_DeathRecipient*);
    static auto real_func = (FuncType)dlsym(RTLD_NEXT, "AIBinder_DeathRecipient_delete");
    real_func(deathRecipient);
}

void AIBinder_DeathRecipient_setOnUnlinked(AIBinder_DeathRecipient* deathRecipient,
                                           AIBinder_DeathRecipient_onBinderUnlinked onUnlinked) {
    auto instance = gInstance.lock();
    if (instance) {
        instance->AIBinder_DeathRecipient_setOnUnlinked(deathRecipient, onUnlinked);
        return;
    }
    using FuncType = void (*)(AIBinder_DeathRecipient*, AIBinder_DeathRecipient_onBinderUnlinked);
    static auto real_func = (FuncType)dlsym(RTLD_NEXT, "AIBinder_DeathRecipient_setOnUnlinked");
    real_func(deathRecipient, onUnlinked);
}

int AIBinder_linkToDeath(AIBinder* binder, AIBinder_DeathRecipient* deathRecipient, void* cookie) {
    auto instance = gInstance.lock();
    if (instance) {
        return instance->AIBinder_linkToDeath(binder, deathRecipient, cookie);
    }
    using FuncType = int (*)(AIBinder*, AIBinder_DeathRecipient*, void*);
    static auto real_func = (FuncType)dlsym(RTLD_NEXT, "AIBinder_linkToDeath");
    return real_func(binder, deathRecipient, cookie);
}

int AIBinder_unlinkToDeath(AIBinder* binder, AIBinder_DeathRecipient* deathRecipient,
                           void* cookie) {
    auto instance = gInstance.lock();
    if (instance) {
        return instance->AIBinder_unlinkToDeath(binder, deathRecipient, cookie);
    }
    using FuncType = int (*)(AIBinder*, AIBinder_DeathRecipient*, void*);
    static auto real_func = (FuncType)dlsym(RTLD_NEXT, "AIBinder_unlinkToDeath");
    return real_func(binder, deathRecipient, cookie);
}
}  // extern "C"

}  // namespace test
}  // namespace android::sdv::gateway
