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

use android_frameworks_automotive_power::aidl::android::frameworks::automotive::power::CarPowerState::CarPowerState;
use google_sdv_privileged_gatewaynetworking::aidl::google::sdv::privileged::gatewaynetworking::CarPowerState::CarPowerState as GatewayCarPowerState;
use log::{debug, error, info, warn};
use tokio::sync::broadcast::{Receiver, error::RecvError};

fn convert_to_gateway_car_power_state(
    car_power_state: CarPowerState,
) -> Option<GatewayCarPowerState> {
    match car_power_state {
        CarPowerState::INVALID => Some(GatewayCarPowerState::INVALID),
        CarPowerState::WAIT_FOR_VHAL => Some(GatewayCarPowerState::WAIT_FOR_VHAL),
        CarPowerState::SUSPEND_ENTER => Some(GatewayCarPowerState::SUSPEND_ENTER),
        CarPowerState::SUSPEND_EXIT => Some(GatewayCarPowerState::SUSPEND_EXIT),
        CarPowerState::SHUTDOWN_ENTER => Some(GatewayCarPowerState::SHUTDOWN_ENTER),
        CarPowerState::ON => Some(GatewayCarPowerState::ON),
        CarPowerState::SHUTDOWN_PREPARE => Some(GatewayCarPowerState::SHUTDOWN_PREPARE),
        CarPowerState::SHUTDOWN_CANCELLED => Some(GatewayCarPowerState::SHUTDOWN_CANCELLED),
        CarPowerState::HIBERNATION_ENTER => Some(GatewayCarPowerState::HIBERNATION_ENTER),
        CarPowerState::HIBERNATION_EXIT => Some(GatewayCarPowerState::HIBERNATION_EXIT),
        CarPowerState::PRE_SHUTDOWN_PREPARE => Some(GatewayCarPowerState::PRE_SHUTDOWN_PREPARE),
        CarPowerState::POST_SUSPEND_ENTER => Some(GatewayCarPowerState::POST_SUSPEND_ENTER),
        CarPowerState::POST_SHUTDOWN_ENTER => Some(GatewayCarPowerState::POST_SHUTDOWN_ENTER),
        CarPowerState::POST_HIBERNATION_ENTER => Some(GatewayCarPowerState::POST_HIBERNATION_ENTER),
        CarPowerState(4) => None,     /* not used */
        CarPowerState(..=-1) => None, /* not used */
        CarPowerState(15..) => None,  /* not used */
    }
}

use crate::privileged_gateway_networking::PrivilegedGatewayNetworking;

async fn receive_and_dispatch_power_state_changes(
    receiver: &mut Receiver<CarPowerState>,
    networking_impl: PrivilegedGatewayNetworking,
) {
    loop {
        match receiver.recv().await {
            Ok(car_power_state) => {
                debug!("Received car power state: {car_power_state:?}");
                let gateway_car_power_state_or_none =
                    convert_to_gateway_car_power_state(car_power_state);
                if gateway_car_power_state_or_none.is_none() {
                    warn!("Failed to convert {car_power_state:?}");
                    continue;
                }
                let gateway_car_power_state = gateway_car_power_state_or_none.unwrap();
                networking_impl.update_state(gateway_car_power_state).await;
                debug!("Updated state to {gateway_car_power_state:?}");
            }
            Err(RecvError::Closed) => {
                error!("Failed to receive from closed car power state channel");
            }
            Err(RecvError::Lagged(skip_count)) => {
                warn!("Skipped {skip_count} car power state notifications");
            }
        }
    }
}

/// Listens to power state reports received from the given channel and forwards them to the
/// local IPrivilegedGatewayNetworking implementation.
pub async fn run_power_state_dispatcher(
    mut receiver: Receiver<CarPowerState>,
    networking_impl: PrivilegedGatewayNetworking,
) {
    info!("Starting power state dispatcher to local implementation...");
    receive_and_dispatch_power_state_changes(&mut receiver, networking_impl).await;
}
