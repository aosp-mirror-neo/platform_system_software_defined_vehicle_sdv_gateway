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

//! IdentityVerification service implementation.

use async_trait::async_trait;
use binder::{Interface, Strong};
use binder_tokio::Tokio;
use log::{error, info, warn};

use google_sdv_identity::aidl::google::sdv::identity::{
    LocalServiceFqin::LocalServiceFqin, ProcessIdentifier::ProcessIdentifier,
};
use google_sdv_identity_internal::aidl::google::sdv::identity::internal::IIdentityVerifier::IIdentityVerifierAsyncServer;
use google_sdv_packagemanagerproxy::aidl::google::sdv::packagemanagerproxy::IPackageManagerProxy::IPackageManagerProxyAsync;

use rustutils::android;
use sdv_status_rs::{SdvResult, SdvStatus, SdvStatusCode};

pub(crate) struct IdentityVerifier {
    package_manager_proxy: Strong<dyn IPackageManagerProxyAsync<Tokio>>,
}

impl IdentityVerifier {
    const SHARED_UID_PACKAGE_PREFIX: &str = "shared:";

    pub(crate) fn new(package_manager_proxy: Strong<dyn IPackageManagerProxyAsync<Tokio>>) -> Self {
        IdentityVerifier { package_manager_proxy }
    }

    /// Fetches the package name for the given UID via PackageManagerProxy.getNamesForUids
    /// - For native apps (not managed by package manager), it returns an empty string.
    /// - For Java apps using sharedUid, it returns the shared uid token with `shared:` prefix.
    /// - For other apps, it returns the package name.
    async fn fetch_name_for_uid(&self, uid: i32) -> SdvResult<String> {
        let mut fetched_names =
            self.package_manager_proxy.getNamesForUids(&[uid]).await.map_err(|e| {
                SdvStatus::with_cause_and_message(
                    SdvStatusCode::Internal,
                    e,
                    "Failed to get the package name.".to_string(),
                )
            })?;
        if fetched_names.len() != 1 {
            return Err(SdvStatus::with_message(
                SdvStatusCode::Internal,
                format!(
                    "Package manager fetched incorrect number of package \
             names for application with uid {}",
                    uid
                ),
            ));
        }

        Ok(fetched_names.pop().unwrap())
    }

    async fn verify_fqin_for_process(
        &self,
        local_service_fqin: &LocalServiceFqin,
        process_identifier: &ProcessIdentifier,
    ) -> SdvResult<bool> {
        let process_uid: i32 = process_identifier.uid.try_into().map_err(|_e| {
            SdvStatus::with_message(SdvStatusCode::InvalidArgument, "Process UID exceeds i32")
        })?;

        let fetched_name = self.fetch_name_for_uid(process_uid).await?;
        info!(
            "Package name provided = {}, package name fetched = {}",
            local_service_fqin.sdvPackageName, fetched_name
        );

        if fetched_name.is_empty() {
            warn!("Native services should be allowlisted by service discovery.");

            Ok(false)
        } else if fetched_name.starts_with(Self::SHARED_UID_PACKAGE_PREFIX) {
            // TODO: b/481305569 - This logic can be removed if we treat shared uid the same way
            // as native apps.
            let user_id = android::users::multiuser_get_user_id(process_uid as u32);
            let package_uid = self
                .package_manager_proxy
                .getPackageUid(&local_service_fqin.sdvPackageName, 0, user_id as i32)
                .await
                .map_err(|e| {
                    SdvStatus::with_cause_and_message(
                        SdvStatusCode::Internal,
                        e,
                        "Failed to get the package UID",
                    )
                })?;

            let uid_match = process_uid == package_uid;
            if !uid_match {
                error!(
                    "Process UID: {}, does not match UID: {} \
                of package {}, sharedUserId: {}",
                    process_identifier.uid,
                    package_uid,
                    local_service_fqin.sdvPackageName,
                    fetched_name
                );
            }

            Ok(uid_match)
        } else {
            let package_name_match = fetched_name == local_service_fqin.sdvPackageName;
            if !package_name_match {
                error!(
                    "Package name provided {} does not match package name fetched {}",
                    local_service_fqin.sdvPackageName, fetched_name
                );
            }
            Ok(package_name_match)
        }
    }
}

impl Interface for IdentityVerifier {}

#[allow(non_snake_case)] // generated AIDL interface
#[async_trait]
impl IIdentityVerifierAsyncServer for IdentityVerifier {
    async fn verifyFqinForProcess(
        &self,
        local_service_fqin: &LocalServiceFqin,
        process_identifier: &ProcessIdentifier,
    ) -> binder::Result<bool> {
        self.verify_fqin_for_process(local_service_fqin, process_identifier).await.map_err(|e| {
            binder::Status::new_service_specific_error_str(
                e.status_code() as i32,
                Some(e.to_string()),
            )
        })
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    use binder::BinderFeatures;

    use google_sdv_packagemanagerproxy::aidl::google::sdv::packagemanagerproxy::IPackageManagerProxy::{BnPackageManagerProxy, MockIPackageManagerProxy};

    fn create_mock_package_manager_proxy<T: FnOnce(&mut MockIPackageManagerProxy)>(
        mock_modifier: T,
    ) -> binder::Strong<dyn IPackageManagerProxyAsync<Tokio>> {
        let mut mock_package_manager_proxy = MockIPackageManagerProxy::new();
        mock_modifier(&mut mock_package_manager_proxy);
        BnPackageManagerProxy::new_binder(mock_package_manager_proxy, BinderFeatures::default())
            .into_async()
    }

    #[tokio::test]
    async fn test_returns_error_on_package_manager_get_name_for_uids_error() {
        const MOCK_UID: i32 = 111222333;

        let mock_package_manager_proxy = create_mock_package_manager_proxy(|mock| {
            mock.expect_getNamesForUids().return_once(move |_uid| {
                Err(binder::Status::new_service_specific_error_str(
                    123,
                    Some(String::from("Mock Error!")),
                ))
            });
        });

        let verifier = IdentityVerifier::new(mock_package_manager_proxy);

        let result = verifier
            .verifyFqinForProcess(
                &LocalServiceFqin {
                    sdvPackageName: "com.sdv.sample".into(),
                    serviceBundleName: "sample".into(),
                    serviceInstanceName: "instance".into(),
                },
                &ProcessIdentifier { pid: 123, uid: MOCK_UID as i64 },
            )
            .await;

        assert!(result.is_err());
        assert!(result.unwrap_err().to_string().contains("Failed to get the package name"));
    }

    #[tokio::test]
    async fn test_returns_error_on_package_manager_returns_unexpected_number_of_names() {
        const MOCK_UID: i32 = 111222333;

        let mock_package_manager_proxy = create_mock_package_manager_proxy(|mock| {
            mock.expect_getNamesForUids()
                .return_once(move |_uid| Ok(vec!["a.b.c".into(), "d.e.f".into()]));
        });

        let verifier = IdentityVerifier::new(mock_package_manager_proxy);

        let result = verifier
            .verifyFqinForProcess(
                &LocalServiceFqin {
                    sdvPackageName: "com.sdv.sample".into(),
                    serviceBundleName: "sample".into(),
                    serviceInstanceName: "instance".into(),
                },
                &ProcessIdentifier { pid: 123, uid: MOCK_UID as i64 },
            )
            .await;

        assert!(result.is_err());
        assert!(
            result
                .unwrap_err()
                .to_string()
                .contains("Package manager fetched incorrect number of package names")
        );
    }

    #[tokio::test]
    async fn test_returns_error_on_package_manager_returns_no_names() {
        const MOCK_UID: i32 = 111222333;

        let mock_package_manager_proxy = create_mock_package_manager_proxy(|mock| {
            mock.expect_getNamesForUids().return_once(move |_uid| Ok(vec![]));
        });

        let verifier = IdentityVerifier::new(mock_package_manager_proxy);

        let result = verifier
            .verifyFqinForProcess(
                &LocalServiceFqin {
                    sdvPackageName: "com.sdv.sample".into(),
                    serviceBundleName: "sample".into(),
                    serviceInstanceName: "instance".into(),
                },
                &ProcessIdentifier { pid: 123, uid: MOCK_UID as i64 },
            )
            .await;

        assert!(result.is_err());
        assert!(
            result
                .unwrap_err()
                .to_string()
                .contains("Package manager fetched incorrect number of package names")
        );
    }

    #[tokio::test]
    async fn test_reject_native_app() {
        const MOCK_UID: i32 = 111222333;

        let mock_package_manager_proxy = create_mock_package_manager_proxy(|mock| {
            mock.expect_getNamesForUids().return_once(move |_uid| Ok(vec!["".into()]));
        });

        let verifier = IdentityVerifier::new(mock_package_manager_proxy);

        let result = verifier
            .verifyFqinForProcess(
                &LocalServiceFqin {
                    sdvPackageName: "com.sdv.sample".into(),
                    serviceBundleName: "sample".into(),
                    serviceInstanceName: "instance".into(),
                },
                &ProcessIdentifier { pid: 123, uid: MOCK_UID as i64 },
            )
            .await;

        assert!(result.is_ok());
        assert!(!result.unwrap());
    }

    #[tokio::test]
    async fn test_accept_java_apps() {
        const MOCK_UID: i32 = 111222333;

        let mock_package_manager_proxy = create_mock_package_manager_proxy(|mock| {
            mock.expect_getNamesForUids()
                .return_once(move |_uid| Ok(vec!["com.sdv.sample".into()]));
        });

        let verifier = IdentityVerifier::new(mock_package_manager_proxy);

        let result = verifier
            .verifyFqinForProcess(
                &LocalServiceFqin {
                    sdvPackageName: "com.sdv.sample".into(),
                    serviceBundleName: "sample".into(),
                    serviceInstanceName: "instance".into(),
                },
                &ProcessIdentifier { pid: 123, uid: MOCK_UID as i64 },
            )
            .await;

        assert!(result.is_ok());
        assert!(result.unwrap());
    }

    #[tokio::test]
    async fn test_reject_java_apps_with_mismatch_package_name() {
        const MOCK_UID: i32 = 111222333;

        let mock_package_manager_proxy = create_mock_package_manager_proxy(|mock| {
            mock.expect_getNamesForUids().return_once(move |_uid| Ok(vec!["x.y.z".into()]));
        });

        let verifier = IdentityVerifier::new(mock_package_manager_proxy);

        let result = verifier
            .verifyFqinForProcess(
                &LocalServiceFqin {
                    sdvPackageName: "com.sdv.sample".into(),
                    serviceBundleName: "sample".into(),
                    serviceInstanceName: "instance".into(),
                },
                &ProcessIdentifier { pid: 123, uid: MOCK_UID as i64 },
            )
            .await;

        assert!(result.is_ok());
        assert!(!result.unwrap());
    }

    #[tokio::test]
    async fn test_accept_java_apps_with_shared_package_name() {
        const MOCK_UID: i32 = 111222333;

        let mock_package_manager_proxy = create_mock_package_manager_proxy(|mock| {
            mock.expect_getNamesForUids()
                .return_once(move |_uid| Ok(vec!["shared:sdv.shared".into()]));
            mock.expect_getPackageUid()
                .return_once(move |_package_name, _flags, _user_id| Ok(MOCK_UID));
        });

        let verifier = IdentityVerifier::new(mock_package_manager_proxy);

        let result = verifier
            .verifyFqinForProcess(
                &LocalServiceFqin {
                    sdvPackageName: "com.sdv.sample".into(),
                    serviceBundleName: "sample".into(),
                    serviceInstanceName: "instance".into(),
                },
                &ProcessIdentifier { pid: 123, uid: MOCK_UID as i64 },
            )
            .await;

        assert!(result.is_ok());
        assert!(result.unwrap());
    }

    #[tokio::test]
    async fn test_reject_java_apps_with_mismatch_shared_package_name() {
        const MOCK_UID: i32 = 111222333;

        let mock_package_manager_proxy = create_mock_package_manager_proxy(|mock| {
            mock.expect_getNamesForUids()
                .return_once(move |_uid| Ok(vec!["shared:sdv.shared".into()]));
            mock.expect_getPackageUid()
                .return_once(move |_package_name, _flags, _user_id| Ok(MOCK_UID + 1));
        });

        let verifier = IdentityVerifier::new(mock_package_manager_proxy);

        let result = verifier
            .verifyFqinForProcess(
                &LocalServiceFqin {
                    sdvPackageName: "com.sdv.sample".into(),
                    serviceBundleName: "sample".into(),
                    serviceInstanceName: "instance".into(),
                },
                &ProcessIdentifier { pid: 123, uid: MOCK_UID as i64 },
            )
            .await;

        assert!(result.is_ok());
        assert!(!result.unwrap());
    }

    #[tokio::test]
    async fn test_returns_error_on_package_manager_get_package_uid_error() {
        const MOCK_UID: i32 = 111222333;

        let mock_package_manager_proxy = create_mock_package_manager_proxy(|mock| {
            mock.expect_getNamesForUids()
                .return_once(move |_uid| Ok(vec!["shared:sdv.shared".into()]));
            mock.expect_getPackageUid().return_once(move |_package_name, _flags, _user_id| {
                Err(binder::Status::new_service_specific_error_str(
                    123,
                    Some(String::from("Mock Error!")),
                ))
            });
        });

        let verifier = IdentityVerifier::new(mock_package_manager_proxy);

        let result = verifier
            .verifyFqinForProcess(
                &LocalServiceFqin {
                    sdvPackageName: "com.sdv.sample".into(),
                    serviceBundleName: "sample".into(),
                    serviceInstanceName: "instance".into(),
                },
                &ProcessIdentifier { pid: 123, uid: MOCK_UID as i64 },
            )
            .await;

        assert!(result.is_err());
        assert!(result.unwrap_err().to_string().contains("Failed to get the package UID"));
    }
}
