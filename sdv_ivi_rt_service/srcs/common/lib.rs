// Copyright (C) 2026 The Android Open Source Project
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

//! Common utilities for SDV IVI RT microservices.

/// Helper to get a `TokioRuntime` from a Tokio `Runtime` reference,
/// which can be used to construct async binder services.
#[inline]
pub fn binder_rt(
    tokio_runtime: &tokio::runtime::Runtime,
) -> binder_tokio::TokioRuntime<tokio::runtime::Handle> {
    // Note: tokio::runtime::Handle is ref counted internally.
    binder_tokio::TokioRuntime(tokio_runtime.handle().clone())
}

/// Returns the default `BinderFeatures` configuration for registering binder services.
#[inline]
pub fn binder_features() -> binder::BinderFeatures {
    binder::BinderFeatures::default()
}
