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

//! AAOS SDV supporting runtime for running SDV services on IVI system.

use anyhow::Result;
use log::{error, info};

static LOG_TAG: &str = "SdvIviRt";

fn main() {
    if let Err(e) = run() {
        // Use the alternate form (#) to ensure anyhow errors are printed with their cause in
        // the same line, making both context and cause visible in logcat.
        error!("{e:#}")
    }
}

fn run() -> Result<()> {
    sdv_log::init_logger(LOG_TAG)?;

    info!("Starting SDV Runtime Service for IVI");

    Ok(())
}
