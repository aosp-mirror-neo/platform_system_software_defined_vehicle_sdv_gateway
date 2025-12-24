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
