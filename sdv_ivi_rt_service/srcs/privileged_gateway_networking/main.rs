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

//! SDV Privileged Gateway Networking service for IVI system.

mod power;
mod power_state_dispatcher;
mod privileged_gateway_networking;

use anyhow::Result;
use log::{error, info};
use std::sync::Arc;
use tokio::sync::broadcast;

use crate::power::run_power_state_reporter;
use crate::power_state_dispatcher::run_power_state_dispatcher;
use crate::privileged_gateway_networking::{
    PrivilegedGatewayNetworking, register_privileged_gateway_networking,
};

static LOG_TAG: &str = "SdvIviRt.Networking";

fn main() -> Result<()> {
    run().inspect_err(|e| error!("{e:#}"))
}

fn run() -> Result<()> {
    sdv_log::init_logger(LOG_TAG)?;

    info!("Starting SDV Privileged Gateway Networking Service");

    let tokio_runtime = Arc::new(
        tokio::runtime::Builder::new_multi_thread().worker_threads(1).enable_all().build().unwrap(),
    );
    binder::ProcessState::start_thread_pool();

    // We use a broadcast channel to ensure that no power state changes are missed.
    // Capacity is 16, which should be more than enough to buffer state changes if a
    // consumer is slow.
    let (power_state_tx, power_state_rx) = broadcast::channel(16);
    let networking_impl = PrivilegedGatewayNetworking::new();

    tokio_runtime.spawn(run_power_state_reporter(tokio_runtime.clone(), power_state_tx));
    tokio_runtime.spawn(run_power_state_dispatcher(power_state_rx, networking_impl.clone()));

    register_privileged_gateway_networking(&tokio_runtime, networking_impl)?;
    info!("IPrivilegedGatewayNetworking running...");

    // Avoid the process from exiting by having the main thread also running binder tasks.
    binder::ProcessState::join_thread_pool();

    Ok(())
}
