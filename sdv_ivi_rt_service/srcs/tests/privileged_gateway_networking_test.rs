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

//! Integration test for IPrivilegedGatewayNetworking.

use anyhow::anyhow;
use anyhow::ensure;
use binder::{Interface, BinderFeatures, Strong};
use google_sdv_privileged_gatewaynetworking::aidl::google::sdv::privileged::gatewaynetworking::CarPowerState::CarPowerState;
use google_sdv_privileged_gatewaynetworking::aidl::google::sdv::privileged::gatewaynetworking::INetworkStateListener::{INetworkStateListener, BnNetworkStateListener};
use google_sdv_privileged_gatewaynetworking::aidl::google::sdv::privileged::gatewaynetworking::IPrivilegedGatewayNetworking::IPrivilegedGatewayNetworking;
use std::process::Command;
use std::sync::Arc;
use std::sync::Mutex;
use log::info;
use tokio::sync::Notify;
use tokio::time::Duration;
use tokio::time::timeout;

struct Listener {
    events: Arc<Mutex<Vec<CarPowerState>>>,
    notify: Arc<Notify>,
}

impl Interface for Listener {}

impl INetworkStateListener for Listener {
    fn onSdvNetworkHandleChanged(&self, _network_handle: i64) -> binder::Result<()> {
        Ok(())
    }

    fn onCarPowerStateChanged(&self, power_state: CarPowerState) -> binder::Result<()> {
        info!("Received power state: {:?}", power_state);
        let mut events = self.events.lock().unwrap();
        events.push(power_state);
        self.notify.notify_one();
        Ok(())
    }
}

static INIT: std::sync::Once = std::sync::Once::new();

fn setup() {
    INIT.call_once(|| {
        logger::init(logger::Config::default());
        binder::ProcessState::start_thread_pool();
    });
}

fn get_service() -> anyhow::Result<Strong<dyn IPrivilegedGatewayNetworking>> {
    use google_sdv_privileged_gatewaynetworking::aidl::google::sdv::privileged::gatewaynetworking::IPrivilegedGatewayNetworking::BpPrivilegedGatewayNetworking;

    let service_name =
        <BpPrivilegedGatewayNetworking as IPrivilegedGatewayNetworking>::get_descriptor()
            .to_owned()
            + "/default";
    let service = binder::get_interface(&service_name)?;
    Ok(service)
}

fn trigger_suspend() -> anyhow::Result<()> {
    info!("Triggering suspend...");
    let status = Command::new("cmd").args(["car_service", "suspend", "--simulate"]).status()?;

    ensure!(status.success(), "Failed to trigger suspend simulation via cmd car_service");
    Ok(())
}

fn trigger_wakeup() -> anyhow::Result<()> {
    info!("Triggering wakeup...");
    let status = Command::new("cmd").args(["car_service", "resume"]).status()?;

    ensure!(status.success(), "Failed to trigger resume via cmd car_service");
    Ok(())
}

async fn wait_for_state(
    events: &Arc<Mutex<Vec<CarPowerState>>>,
    notify: &Arc<Notify>,
    expected_state: CarPowerState,
) -> anyhow::Result<()> {
    let timeout_dur = Duration::from_secs(20);

    timeout(timeout_dur, async {
        loop {
            let has_state = {
                let events_locked = events.lock().unwrap();
                events_locked.contains(&expected_state)
            };

            if has_state {
                info!("Received {:?}", expected_state);
                break;
            }
            // Wait for a notification before checking again.
            notify.notified().await;
        }
    })
    .await
    .map_err(|_| anyhow!("Timeout waiting for {:?}", expected_state))?;

    Ok(())
}

#[tokio::test(flavor = "multi_thread")]
async fn test_power_state_change_notifications() -> anyhow::Result<()> {
    setup();

    let service = get_service()?;

    let events = Arc::new(Mutex::new(Vec::new()));
    let notify = Arc::new(Notify::new());
    let listener = Listener { events: events.clone(), notify: notify.clone() };

    let listener_binder = BnNetworkStateListener::new_binder(listener, BinderFeatures::default());

    service.registerNetworkStateListener(&listener_binder)?;
    info!("Registered listener.");

    trigger_suspend()?;

    wait_for_state(&events, &notify, CarPowerState::SUSPEND_ENTER).await?;

    // Clear events vector to ensure we see the NEW 'ON' state
    {
        let mut events_locked = events.lock().unwrap();
        events_locked.clear();
        info!("Cleared events vector.");
    }

    trigger_wakeup()?;

    wait_for_state(&events, &notify, CarPowerState::ON).await?;
    Ok(())
}

#[tokio::test]
async fn test_sdv_gateway_service_check() -> anyhow::Result<()> {
    setup();
    let service = get_service();
    assert!(service.is_ok(), "Could not find privileged gateway networking as a running service");
    Ok(())
}
