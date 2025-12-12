// Copyright 2024 Google LLC

#pragma once

#include <android-base/macros.h>
#include <android-base/stringify.h>

#define MY_STR_TO_CSTR(src, dest, outStatus)                                \
    do {                                                                    \
        auto status = copyStrToCStr(src, dest, arraysize(dest), outStatus); \
        if (status != ASDVGateway_StatusCode_OK) {                          \
            return status;                                                  \
        }                                                                   \
    } while (false)

#define MY_CSTR_TO_STR(src, dest, outStatus)                                       \
    do {                                                                           \
        if (!copyCStrToStr(src, arraysize(src), dest)) {                           \
            return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, \
                                          QUOTE(src) " too long", outStatus);      \
        }                                                                          \
    } while (false)

#define MY_CARR_TO_ARR(src, dest, size, outStatus)                                 \
    do {                                                                           \
        dest.resize(size);                                                         \
        auto it = std::copy_n(src, size, dest.begin());                            \
        if (it != dest.end()) {                                                    \
            return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, \
                                          QUOTE(src) " too long", outStatus);      \
        }                                                                          \
    } while (false)
