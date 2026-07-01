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

use async_trait::async_trait;
use binder::{BinderFeatures, DeathRecipient, IBinder, Strong};
use binder_tokio::{Tokio, TokioRuntime};
use android_frameworks_automotive_power::aidl::android::frameworks::automotive::power::ICarPowerServer::{
    BpCarPowerServer, ICarPowerServer, ICarPowerServerAsync,
};
use android_frameworks_automotive_power::aidl::android::frameworks::automotive::power::ICarPowerStateChangeListener::{
    BnCarPowerStateChangeListener, ICarPowerStateChangeListenerAsyncServer,
};
use android_frameworks_automotive_power::aidl::android::frameworks::automotive::power::CarPowerState::CarPowerState;
use log::{debug, error, info, warn};
use std::sync::Arc;
use tokio::{
    sync::{broadcast, Notify},
    time::{sleep, Duration},
};

#[derive(Clone)]
struct CarPowerStateListener {
    power_state_tx: broadcast::Sender<CarPowerState>,
}

impl binder::Interface for CarPowerStateListener {}

#[allow(non_snake_case)] // generated AIDL interface
#[async_trait]
impl ICarPowerStateChangeListenerAsyncServer for CarPowerStateListener {
    async fn onStateChanged(&self, car_power_state: CarPowerState) -> binder::Result<()> {
        debug!("Received car power state: {car_power_state:?}");
        if let Err(e) = self.power_state_tx.send(car_power_state) {
            error!("Failed to propagate car power state: {e}");
            return Ok(());
        }

        Ok(())
    }
}

const WAIT_FOR_INTERFACE_RETRY_DELAY: Duration = Duration::from_secs(5);
const REGISTER_LISTENER_RETRY_DELAY: Duration = Duration::from_secs(3);

fn get_power_state_service_name() -> String {
    <BpCarPowerServer as ICarPowerServer>::get_descriptor().to_owned() + "/default"
}

/// Waits indefinitely for the PowerState service.
async fn wait_for_power_state_service() -> Strong<dyn ICarPowerServerAsync<Tokio>> {
    let power_state_service_name = get_power_state_service_name();
    loop {
        debug!("Waiting for {power_state_service_name}...");
        let result = binder_tokio::wait_for_interface::<dyn ICarPowerServerAsync<Tokio>>(
            &power_state_service_name,
        )
        .await;
        match result {
            Ok(binder_service) => {
                debug!("Successfully connected to {power_state_service_name}");
                return binder_service;
            }
            Err(status_code) => {
                error!(
                    "Failed to connect to {power_state_service_name}: {status_code:?}. Retrying in {WAIT_FOR_INTERFACE_RETRY_DELAY:?}..."
                );
            }
        }
        sleep(WAIT_FOR_INTERFACE_RETRY_DELAY).await;
    }
}

async fn register_power_state_listener(
    tokio_runtime: Arc<tokio::runtime::Runtime>,
    sender: broadcast::Sender<CarPowerState>,
    service: Strong<dyn ICarPowerServerAsync<Tokio>>,
) {
    let listener = CarPowerStateListener { power_state_tx: sender.clone() };
    let listener_binder = BnCarPowerStateChangeListener::new_async_binder(
        listener,
        TokioRuntime(tokio_runtime.clone()),
        BinderFeatures::default(),
    );

    let service_died_notify = Arc::new(Notify::new());
    let service_died_notifier = service_died_notify.clone();
    let mut death_recipient = DeathRecipient::new(move || {
        service_died_notifier.notify_one();
    });
    if let Err(e) = service.as_binder().link_to_death(&mut death_recipient) {
        error!("Failed to link_to_death for ICarPowerServer: {e:?}.");
        return;
    }

    match service.registerPowerStateListener(&listener_binder).await {
        Ok(()) => {
            debug!("Power state listener registered to ICarPowerServer");
            service_died_notify.notified().await;
            warn!("ICarPowerServer died.");
        }
        Err(e) => error!("Failed to register a power state listener to ICarPowerServer: {e:?}."),
    }

    // It will fail if the service is already dead. But do it anyway just in case. Just don't
    // bother reporting the probable error.
    let _ = service.as_binder().unlink_to_death(&mut death_recipient);
}

/// Listens to power state reports received from the ICarPowerServer AIDL service
/// and forwards them through the given channel sender. This function will continuously
/// try to connect to the ICarPowerServer AIDL service if the connection drops.
pub async fn run_power_state_reporter(
    tokio_runtime: Arc<tokio::runtime::Runtime>,
    sender: broadcast::Sender<CarPowerState>,
) {
    info!("Starting power state listener and reporter...");
    loop {
        let service = wait_for_power_state_service().await;
        register_power_state_listener(tokio_runtime.clone(), sender.clone(), service).await;
        debug!(
            "Retrying connection to ICarPowerServer after a {REGISTER_LISTENER_RETRY_DELAY:?} delay..."
        );
        sleep(REGISTER_LISTENER_RETRY_DELAY).await;
    }
}
