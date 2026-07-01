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

//! SDV Identity Verifier service for IVI system.

mod identity_verifier;

use anyhow::{Context, Result};
use binder::Strong;
use binder_tokio::Tokio;
use log::{debug, error, info};
use std::sync::Arc;
use tokio::runtime::Runtime;

use crate::identity_verifier::IdentityVerifier;
use sdv_ivi_rt_common::{binder_features, binder_rt};

use google_sdv_identity_internal::aidl::google::sdv::identity::internal::IIdentityVerifier::{
    IIdentityVerifier, BnIdentityVerifier, BpIdentityVerifier,
};
use google_sdv_packagemanagerproxy::aidl::google::sdv::packagemanagerproxy::IPackageManagerProxy::{
    IPackageManagerProxy, IPackageManagerProxyAsync, BpPackageManagerProxy,
};

static LOG_TAG: &str = "SdvIviRt.Identity";

fn main() -> Result<()> {
    run().inspect_err(|e| error!("{e:#}"))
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

    info!("Starting SDV Identity Verifier Service");

    let tokio_runtime = Arc::new(
        tokio::runtime::Builder::new_multi_thread().worker_threads(1).enable_all().build().unwrap(),
    );
    binder::ProcessState::start_thread_pool();

    let package_manager_proxy = wait_for_package_manager_service();
    info!("Connected to PackageManagerProxy");
    register_identity_verifier(&tokio_runtime, package_manager_proxy)?;
    info!("IIdentityVerifier running...");

    binder::ProcessState::join_thread_pool();
    Ok(())
}
