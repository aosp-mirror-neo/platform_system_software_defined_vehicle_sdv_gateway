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

mod identity_verifier;
mod power;
mod power_state_dispatcher;
mod privileged_gateway_networking;

use anyhow::{Context, Result};
use binder::{BinderFeatures, Strong};
use binder_tokio::{Tokio, TokioRuntime};
use log::{debug, error, info};
use privileged_gateway_networking::{
    register_privileged_gateway_networking, PrivilegedGatewayNetworking,
};
use std::sync::Arc;
use tokio::runtime::Runtime;
use tokio::sync::broadcast;

use crate::identity_verifier::IdentityVerifier;
use crate::power::run_power_state_reporter;
use crate::power_state_dispatcher::run_power_state_dispatcher;

use google_sdv_identity_internal::aidl::google::sdv::identity::internal::IIdentityVerifier::{IIdentityVerifier, BpIdentityVerifier, BnIdentityVerifier};
use google_sdv_packagemanagerproxy::aidl::google::sdv::packagemanagerproxy::IPackageManagerProxy::{IPackageManagerProxy, IPackageManagerProxyAsync, BpPackageManagerProxy};

static LOG_TAG: &str = "SdvIviRt";

fn main() -> Result<()> {
    run().inspect_err(|e| {
        // Use the alternate form (#) to ensure anyhow errors are printed with their cause in
        // the same line, making both context and cause visible in logcat.
        error!("{e:#}")
    })
}

fn wait_for_package_manager_service() -> Strong<dyn IPackageManagerProxyAsync<Tokio>> {
    let package_manager_proxy_name =
        <BpPackageManagerProxy as IPackageManagerProxy>::get_descriptor().to_owned() + "/default";
    debug!("Waiting for PackageManagerProxy service...");
    binder::wait_for_interface::<dyn IPackageManagerProxyAsync<Tokio>>(&package_manager_proxy_name)
        .unwrap()
}

fn register_identity_verifier(
    tokio_runtime: &Runtime,
    package_manager_proxy: Strong<dyn IPackageManagerProxyAsync<Tokio>>,
) -> Result<()> {
    let descriptor =
        <BpIdentityVerifier as IIdentityVerifier>::get_descriptor().to_owned() + "/default";
    let service = BnIdentityVerifier::new_async_binder(
        IdentityVerifier::new(package_manager_proxy),
        binder_rt(tokio_runtime),
        binder_features(),
    );
    binder::add_service(&descriptor, service.as_binder())
        .with_context(|| "Couldn't register Binder Server for IIdentityVerifier".to_string())?;
    Ok(())
}

fn run() -> Result<()> {
    sdv_log::init_logger(LOG_TAG)?;

    info!("Starting SDV Runtime Service for IVI");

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

    let package_manager_proxy = wait_for_package_manager_service();
    info!("Connected to PackageManagerProxy");
    register_identity_verifier(&tokio_runtime, package_manager_proxy)?;
    info!("IIdentityVerifier running...");

    register_privileged_gateway_networking(&tokio_runtime, networking_impl)?;
    info!("IPrivilegedGatewayNetworking running...");

    // Avoid the process from exiting by having the main thread also running binder tasks.
    binder::ProcessState::join_thread_pool();

    Ok(())
}

#[inline]
fn binder_rt(tokio_runtime: &Runtime) -> TokioRuntime<tokio::runtime::Handle> {
    // Note: tokio::runtime::Handle is ref counted internally.
    TokioRuntime(tokio_runtime.handle().clone())
}

#[inline]
fn binder_features() -> binder::BinderFeatures {
    BinderFeatures::default()
}
