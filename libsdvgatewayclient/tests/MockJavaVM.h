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

// Note: This file is copied from //packages/modules/Nfc/NfcNci/nci/jni/NfcTagTest.cpp

#pragma once

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <jni.h>

class MockableJavaVM : public JavaVM {
public:
    MockableJavaVM() {
        functions = &functions_;
        functions_.DestroyJavaVM = &CallDestroyJavaVM;
        functions_.AttachCurrentThread = &CallAttachCurrentThread;
        functions_.DetachCurrentThread = &CallDetachCurrentThread;
        functions_.GetEnv = &CallGetEnv;
        functions_.AttachCurrentThreadAsDaemon = &CallAttachCurrentThreadAsDaemon;
    }
    virtual ~MockableJavaVM() = default;

    using AttachCurrentThreadJniEnvStarStarType = JNIEnv**;

    virtual jint DestroyJavaVM() = 0;
    virtual jint AttachCurrentThread(AttachCurrentThreadJniEnvStarStarType penv, void* args) = 0;
    virtual jint DetachCurrentThread() = 0;
    virtual jint GetEnv(void** penv, jint version) = 0;
    virtual jint AttachCurrentThreadAsDaemon(AttachCurrentThreadJniEnvStarStarType penv,
                                             void* args) = 0;

private:
    static jint JNICALL CallDestroyJavaVM(JavaVM* vm) {
        return static_cast<MockableJavaVM*>(vm)->DestroyJavaVM();
    }
    static jint JNICALL CallAttachCurrentThread(JavaVM* vm,
                                                AttachCurrentThreadJniEnvStarStarType penv,
                                                void* args) {
        return static_cast<MockableJavaVM*>(vm)->AttachCurrentThread(penv, args);
    }
    static jint JNICALL CallDetachCurrentThread(JavaVM* vm) {
        return static_cast<MockableJavaVM*>(vm)->DetachCurrentThread();
    }
    static jint JNICALL CallGetEnv(JavaVM* vm, void** penv, jint version) {
        return static_cast<MockableJavaVM*>(vm)->GetEnv(penv, version);
    }
    static jint JNICALL CallAttachCurrentThreadAsDaemon(JavaVM* vm,
                                                        AttachCurrentThreadJniEnvStarStarType penv,
                                                        void* args) {
        return static_cast<MockableJavaVM*>(vm)->AttachCurrentThreadAsDaemon(penv, args);
    }

    JNIInvokeInterface functions_;
};

class MockJavaVM : public MockableJavaVM {
public:
    MOCK_METHOD(jint, DestroyJavaVM, (), (override));
    MOCK_METHOD(jint, AttachCurrentThread, (AttachCurrentThreadJniEnvStarStarType penv, void* args),
                (override));
    MOCK_METHOD(jint, DetachCurrentThread, (), (override));
    MOCK_METHOD(jint, GetEnv, (void** penv, jint version), (override));
    MOCK_METHOD(jint, AttachCurrentThreadAsDaemon,
                (AttachCurrentThreadJniEnvStarStarType penv, void* args), (override));
};
