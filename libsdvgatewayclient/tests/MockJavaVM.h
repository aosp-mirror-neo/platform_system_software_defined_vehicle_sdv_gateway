// Copyright 2025 Google LLC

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
