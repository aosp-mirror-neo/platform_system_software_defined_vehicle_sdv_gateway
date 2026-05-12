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

//! PrivilegedGatewayNetworking service implementation.

use anyhow::Context;
use async_trait::async_trait;
use binder::{BinderFeatures, Interface, Result, Strong};
use binder_tokio::TokioRuntime;
use log::{debug, warn};
use std::sync::Arc;
use tokio::runtime::Runtime;
use tokio::sync::Mutex;

use google_sdv_privileged_gatewaynetworking::aidl::google::sdv::privileged::gatewaynetworking::{
    CarPowerState::CarPowerState,
    INetworkStateListener::INetworkStateListener,
    IPrivilegedGatewayNetworking::{
        BnPrivilegedGatewayNetworking, BpPrivilegedGatewayNetworking, IPrivilegedGatewayNetworking,
        IPrivilegedGatewayNetworkingAsyncServer,
    },
};

#[derive(Clone)]
pub(crate) struct PrivilegedGatewayNetworking {
    listeners: Arc<Mutex<Vec<Strong<dyn INetworkStateListener>>>>,
    current_state: Arc<Mutex<Option<CarPowerState>>>,
}

impl PrivilegedGatewayNetworking {
    pub(crate) fn new() -> Self {
        PrivilegedGatewayNetworking {
            listeners: Arc::new(Mutex::new(Vec::new())),
            current_state: Arc::new(Mutex::new(None)),
        }
    }

    pub(crate) async fn notify_listeners(&self, state: CarPowerState) {
        debug!("Notifying listeners of state: {:?}", state);
        let mut listeners = self.listeners.lock().await;
        listeners.retain(|listener| {
            if let Err(e) = listener.onCarPowerStateChanged(state) {
                if e.transaction_error() == binder::StatusCode::DEAD_OBJECT {
                    debug!("Dropping INetworkStateListener that has died.");
                    return false;
                }
                warn!("Failed to notify listener: {:?}", e);
            }
            true
        });
    }

    pub(crate) async fn update_state(&self, state: CarPowerState) {
        {
            let mut current = self.current_state.lock().await;
            *current = Some(state);
        }
        self.notify_listeners(state).await;
    }
}

impl Interface for PrivilegedGatewayNetworking {}

// IPrivilegedGatewayNetworking is a mostly "dead" interface. The only thing in it that works and
// is still used is the notification on power state changes.
#[async_trait]
impl IPrivilegedGatewayNetworkingAsyncServer for PrivilegedGatewayNetworking {
    async fn getRpcNetworkInterfaceName(&self) -> Result<String> {
        // No longer used.
        unimplemented_error()
    }

    async fn setRpcNetworkHandle(&self, _handle: i64) -> Result<()> {
        // No longer used.
        unimplemented_error()
    }

    async fn onCarPowerStateChanged(&self, _state: CarPowerState) -> Result<()> {
        // This method is not needed because sdv_ivi_rt_service obtains the power state
        // directly from ICarPowerServer and dispatches it internally.
        unimplemented_error()
    }

    async fn registerNetworkStateListener(
        &self,
        listener: &Strong<dyn INetworkStateListener>,
    ) -> Result<()> {
        let mut listeners = self.listeners.lock().await;

        let current = self.current_state.lock().await;
        if let Some(state) = *current {
            if let Err(e) = listener.onCarPowerStateChanged(state) {
                warn!("Failed to immediately notify new listener: {:?}", e);
                return Err(e);
            }
        }

        listeners.push(listener.clone());
        Ok(())
    }

    async fn setNetworkServiceWatcher(
        &self,
        _link_to_death: Option<&binder::SpIBinder>,
    ) -> Result<()> {
        // No longer used.
        unimplemented_error()
    }
}

pub(crate) fn register_privileged_gateway_networking(
    tokio_runtime: &Runtime,
    networking_impl: PrivilegedGatewayNetworking,
) -> anyhow::Result<()> {
    let descriptor =
        <BpPrivilegedGatewayNetworking as IPrivilegedGatewayNetworking>::get_descriptor()
            .to_owned()
            + "/default";
    let service = BnPrivilegedGatewayNetworking::new_async_binder(
        networking_impl,
        TokioRuntime(tokio_runtime.handle().clone()),
        BinderFeatures::default(),
    );
    binder::add_service(&descriptor, service.as_binder()).with_context(|| {
        "Couldn't register Binder Server for IPrivilegedGatewayNetworking".to_string()
    })?;
    Ok(())
}

fn unimplemented_error<T>() -> Result<T> {
    Err(binder::Status::new_service_specific_error_str(
        binder::StatusCode::INVALID_OPERATION as i32,
        Some("Unimplemented".to_string()),
    ))
}

#[cfg(test)]
mod tests {
    use super::*;
    use android_frameworks_automotive_power::aidl::android::frameworks::automotive::power::CarPowerState::CarPowerState as FrameworkCarPowerState;
    use binder::BinderFeatures;
    use crate::power_state_dispatcher::run_power_state_dispatcher;
    use google_sdv_privileged_gatewaynetworking::aidl::google::sdv::privileged::gatewaynetworking::CarPowerState::CarPowerState as GatewayCarPowerState;
    use google_sdv_privileged_gatewaynetworking::aidl::google::sdv::privileged::gatewaynetworking::INetworkStateListener::BnNetworkStateListener;
    use mockall::predicate::eq;
    use tokio::time::{timeout, Duration};

    // We define a manual mock here because the generated MockINetworkStateListener
    // is not available for the frozen V2 version of the AIDL interface we are using,
    // even if we enable gen_mockall in its Android.bp Soong target definition.
    #[allow(non_snake_case)]
    mod mock_listeners {
        use super::*;
        mockall::mock! {
            pub NetworkStateListener {}
            impl Interface for NetworkStateListener {}
            impl INetworkStateListener for NetworkStateListener {
                fn onSdvNetworkHandleChanged(&self, network_handle: i64) -> binder::Result<()>;
                fn onCarPowerStateChanged(&self, power_state: GatewayCarPowerState) -> binder::Result<()>;
            }
        }
    }
    use mock_listeners::MockNetworkStateListener;

    #[tokio::test(flavor = "multi_thread")]
    async fn test_notification_upon_registration() {
        let networking = PrivilegedGatewayNetworking::new();

        // Set current state first
        networking.update_state(GatewayCarPowerState::ON).await;

        let mut mock_listener = MockNetworkStateListener::new();
        mock_listener
            .expect_onCarPowerStateChanged()
            .with(eq(GatewayCarPowerState::ON))
            .times(1)
            .returning(|_| Ok(()));

        let listener_binder =
            BnNetworkStateListener::new_binder(mock_listener, BinderFeatures::default());

        networking.registerNetworkStateListener(&listener_binder).await.unwrap();
    }

    #[tokio::test(flavor = "multi_thread")]
    async fn test_notification_after_power_state_change() {
        let networking = PrivilegedGatewayNetworking::new();

        let notify = Arc::new(tokio::sync::Notify::new());
        let notify_clone = notify.clone();

        let mut mock_listener = MockNetworkStateListener::new();
        mock_listener
            .expect_onCarPowerStateChanged()
            .with(eq(GatewayCarPowerState::ON))
            .times(1)
            .returning(move |_| {
                notify_clone.notify_one();
                Ok(())
            });

        let listener_binder =
            BnNetworkStateListener::new_binder(mock_listener, BinderFeatures::default());

        // No notification is sent upon registration as PrivilegedGatewayNetworking
        // has received no CarPowerState yet.
        networking.registerNetworkStateListener(&listener_binder).await.unwrap();

        // Wait for 10ms and check that NO notification was sent yet
        let timeout_result = timeout(Duration::from_millis(10), notify.notified()).await;
        assert!(timeout_result.is_err(), "Notification sent prematurely!");

        let (tx, rx) = tokio::sync::broadcast::channel(16);

        // Spawn dispatcher
        tokio::spawn(run_power_state_dispatcher(rx, networking.clone()));

        // Send power state change (Framework CarPowerState)
        tx.send(FrameworkCarPowerState::ON).unwrap();

        // Now the mock listener must receive a corresponding notification on the power state
        // change.
        notify.notified().await;
    }
}
