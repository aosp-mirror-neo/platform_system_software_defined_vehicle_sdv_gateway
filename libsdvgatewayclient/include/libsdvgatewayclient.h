/*
 * Copyright (C) 2026 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once

#include <android/versioning.h>

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif  // __cplusplus

/**
 * The status of a SDV Gateway client operation.
 */
typedef enum ASDVGateway_StatusCode : int32_t {
    /**
     * OK does not indicate an error; this value indicates the operation was successful.
     */
    ASDVGateway_StatusCode_OK = 0,
    /**
     * CANCELLED indicates the operation was cancelled, typically by the caller.
     */
    ASDVGateway_StatusCode_CANCELLED = 1,

    /**
     * UNKNOWN indicates an unknown error occurred. In general, more specific errors
     * should be raised, if possible. Errors raised by APIs that do not return
     * enough error information may be converted to this error.
     */
    ASDVGateway_StatusCode_UNKNOWN = 2,

    /**
     * INVALID_ARGUMENT indicates the caller specified an invalid argument, such as a
     * malformed filename. Note that use of such errors should be narrowly limited
     * to indicate the invalid nature of the arguments themselves. Errors with
     * validly formed arguments that may cause errors with the state of the
     * receiving system should be denoted with FAILED_PRECONDITION instead.
     */
    ASDVGateway_StatusCode_INVALID_ARGUMENT = 3,

    /**
     * DEADLINE_EXCEEDED indicates a deadline expired before the operation could
     * complete. For operations that may change state within a system, this error
     * may be returned even if the operation has completed successfully. For
     * example, a successful response from a server could have been delayed long
     * enough for the deadline to expire.
     */
    ASDVGateway_StatusCode_DEADLINE_EXCEEDED = 4,

    /**
     * NOT_FOUND indicates some requested entity was not found.
     *
     * NOT_FOUND is useful if a request should be denied for an entire class of
     * users, such as during a gradual feature rollout or undocumented allow list.
     * If a request should be denied for specific sets of users, such as through
     * user-based access control, use PERMISSION_DENIED instead.
     */
    ASDVGateway_StatusCode_NOT_FOUND = 5,

    /**
     * ALREADY_EXISTS indicates that the entity a caller attempted to create (such
     * as a file or directory) is already present.
     */
    ASDVGateway_StatusCode_ALREADY_EXISTS = 6,

    /**
     * PERMISSION_DENIED indicates that the caller does not have permission to
     * execute the specified operation. Note that this error is different than an
     * error due to an *un*authenticated user. This error code does not imply the
     * request is valid or the requested entity exists or satisfies any other
     * pre-conditions.
     *
     * PERMISSION_DENIED must not be used for rejections caused by exhausting some
     * resource. Instead, use RESOURCE_EXHAUSTED for those errors.
     * PERMISSION_DENIED must not be used if the caller cannot be identified.
     * Instead, use `kUnauthenticated` for those errors.
     */
    ASDVGateway_StatusCode_PERMISSION_DENIED = 7,

    /**
     * RESOURCE_EXHAUSTED indicates some resource has been exhausted, perhaps a
     * per-user quota, or perhaps the entire file system is out of space.
     */
    ASDVGateway_StatusCode_RESOURCE_EXHAUSTED = 8,

    /**
     * FAILED_PRECONDITION" indicates that the operation was rejected because the
     * system is not in a state required for the operation's execution. For
     * example, a directory to be deleted may be non-empty, an "rmdir" operation is
     * applied to a non-directory, etc.
     *
     * Some guidelines that may help a service implementer in deciding between
     * FAILED_PRECONDITION, ABORTED, and UNAVAILABLE:
     *
     *  (a) Use UNAVAILABLE if the client can retry just the failing call.
     *  (b) Use ABORTED if the client should retry at a higher transaction level
     *      (such as when a client-specified test-and-set fails, indicating the
     *      client should restart a read-modify-write sequence).
     *  (c) Use FAILED_PRECONDITION if the client should not retry until the system
     *      state has been explicitly fixed. For example, if a "rmdir" fails
     *      because the directory is non-empty, `kFailedPrecondition` should be
     *      returned since the client should not retry unless the files are deleted
     *      from the directory.
     */
    ASDVGateway_StatusCode_FAILED_PRECONDITION = 9,

    /**
     * ABORTED indicates the operation was aborted, typically due to a concurrency
     * issue such as a sequencer check failure or a failed transaction.
     *
     * See the guidelines above for deciding between FAILED_PRECONDITION, ABORTED,
     * and UNAVAILABLE.
     */
    ASDVGateway_StatusCode_ABORTED = 10,

    /**
     * OUT_OF_RANGE indicates the operation was attempted past the valid range,
     * such as seeking or reading past an end-of-file.
     *
     * Unlike INVALID_ARGUMENT, this error indicates a problem that may be fixed if
     * the system state changes. For example, a 32-bit file system will generate
     * INVALID_ARGUMENT if asked to read at an offset that is not in the range
     * [0,2^32-1], but it will generate OUT_OF_RANGE if asked to read from an
     * offset past the current file size.
     *
     * There is a fair bit of overlap between FAILED_PRECONDITION and OUT_OF_RANGE.
     * We recommend using OUT_OF_RANGE (the more specific error) when it applies so
     * that callers who are iterating through a space can easily look for an
     * OUT_OF_RANGE error to detect when they are done.
     */
    ASDVGateway_StatusCode_OUT_OF_RANGE = 11,

    /**
     * UNIMPLEMENTED indicates the operation is not implemented or supported in
     * this service. In this case, the operation should not be re-attempted.
     */
    ASDVGateway_StatusCode_UNIMPLEMENTED = 12,

    /**
     * INTERNAL indicates an internal error has occurred and some invariants
     * expected by the underlying system have not been satisfied. This error code is
     * reserved for serious errors.
     */
    ASDVGateway_StatusCode_INTERNAL = 13,

    /**
     * UNAVAILABLE indicates the service is currently unavailable and that this is
     * most likely a transient condition. An error such as this can be corrected by
     * retrying with a backoff scheme. Note that it is not always safe to retry
     * non-idempotent operations.
     *
     * See the guidelines above for deciding between FAILED_PRECONDITION, ABORTED,
     * and UNAVAILABLE.
     */
    ASDVGateway_StatusCode_UNAVAILABLE = 14,

    /**
     * DATA_LOSS indicates that unrecoverable data loss or corruption has occurred.
     * As this error is serious, proper alerting should be attached to errors such
     * as this.
     */
    ASDVGateway_StatusCode_DATA_LOSS = 15,

    /**
     * UNAUTHENTICATED indicates that the request does not have valid
     * authentication credentials for the operation. Correct the authentication and
     * try again.
     */
    ASDVGateway_StatusCode_UNAUTHENTICATED = 16,
} ASDVGateway_StatusCode_t;

/**
 * Structure owned by the caller and passed to the SDV Gateway client library to fill in the
 * operation status and optionally an error message. The errorMessage pointer and the maximum
 * allowed error size MUST be set to the address of an allocated buffer and its size (or to null
 * and zero if the caller is not interested in error messages).
 */
typedef struct ASDVGateway_Status {
    /**
     * Status code indicating a successful operation call or an error code.
     */
    ASDVGateway_StatusCode_t statusCode;

    /**
     * Pointer to a caller owned memory buffer where an error message will be filled in case of
     * error. No error message is set if the pointer is null.
     */
    char* errorMessage;
    /**
     * The maximum error message size that the SDV Gateway client function is allowed to write.
     * Error messages are always null terminated and concatenated if the error message is too long
     * to fit in the buffer.
     */
    uint32_t maxErrorMessageSize;
} ASDVGateway_Status_t;

/**
 * Opaque pointer to a SDV Gateway client used for Data Tunnel communication.
 */
struct ASDVGateway_Client;
typedef struct ASDVGateway_Client ASDVGateway_Client;

/**
 * RpcCredentials contains the information about whether the RPC channel to a server or an RPC
 * server should use secure credentials or not.
 */
typedef struct ASDVGateway_RpcCredentials {
    const char* privateKeyPem;
    const char* rootCertsPem;
    const char* certChainPem;
    const char* subjectAlternativeName;
    const char* vmName;
} ASDVGateway_RpcCredentials_t;

/**
 * The type of notification surfaced by the client.
 */
typedef enum ASDVGateway_ClientNotificationType : int32_t {
    /** Client has disconnected. No more Data Tunnel notifications will be received after this
       point. */
    ASDVGateway_ClientNotificationType_Disconnected = 3,
    /** The root certs have changed. The RPC servers must reload their root certificate
       configuration. */
    ASDVGateway_ClientNotificationType_RootCertsChanged = 4,
    /**
     * The state of the RPC availability has changed. Only triggered if there was a transition of
     * the availability state after the event listener for this notification was registered. Use
     * ASDVGateway_Client_isRpcAvailable to retrieve the current RPC availability state.
     */
    ASDVGateway_ClientNotificationType_RpcAvailabilityChanged = 5,
} ASDVGateway_ClientNotificationType_t;

/**
 * Callback for receiving notifications of ASDVGateway_ClientNotificationType events.
 *
 * NOTE: The callback function must avoid blocking or lengthy computation, as this will delay
 * delivery of other notifications or other internal operations.
 *
 * \param notificationType the type of event that occurred.
 * \param userData optional value set by the user together with the callback.
 */
typedef void (*ASDVGateway_ClientNotificationCallback)(
        ASDVGateway_ClientNotificationType_t notificationType, void* userData);

/**
 * Structure holding the metadata of a publication.
 */
typedef struct ASDVGateway_PublicationMetadata {
    /** Publication identifier. */
    int32_t publicationId;
    /** The size in bytes of a message that can be read/written to the publication. */
    uint32_t messageSizeBytes;
    /** The number of message that can be buffered by the publication. */
    uint32_t messageCount;
} ASDVGateway_PublicationMetadata_t;

/**
 * The type of notification surfaced by the client.
 */
typedef enum ASDVGateway_SubscriptionNotificationType : int32_t {
    /** New data is available for read */
    ASDVGateway_SubscriptionNotificationType_DataAvailable = 1,
    /** Publication destroyed exception */
    ASDVGateway_SubscriptionNotificationType_PublicationDestroyed = 2,
} ASDVGateway_SubscriptionNotificationType_t;

/**
 * Notification event data.
 */
typedef struct ASDVGateway_SubscriptionNotificationData {
    /** Notification type (DataAvailable, PublicationDestroyed) */
    ASDVGateway_SubscriptionNotificationType_t notificationType;
    /** Metadata for publication that the notification applies to. */
    ASDVGateway_PublicationMetadata_t publication;
} ASDVGateway_SubscriptionNotificationData_t;

/**
 * Callback for receiving notifications from Data Tunnel for subscriptions.
 *
 * NOTE: The callback function must avoid blocking or lengthy computation, as this will delay
 * delivery of other notifications or other internal operations.
 *
 * \param notification the pointer to a structure holding the arguments of the notification. The
 * underlying memory of the notification and of any pointer it holds is released after the callback
 * completes.
 * \param userData optional value set by the user together with the callback.
 */
typedef void (*ASDVGateway_SubscriptionNotificationCallback)(
        const ASDVGateway_SubscriptionNotificationData_t* notification, void* userData);

/**
 * Default behaviour for the subscriber.
 * Only messages published after the 'ASDVGateway_Client_subscribeToPublicationByName' call are
 * available for reading. Notifications are triggered when messages are available for reading.
 */
#define ASDVGATEWAY_SUBSCRIBER_OPTIONS_FLAG_NONE 0

/**
 * If this flag is set, the subscriber is able to read the last message that was published to the
 * publication before 'ASDVGateway_Client_subscribeToPublicationByName' is called.
 * Unlike messages published after subscribing to a publication, the last message (published before
 * subscribing) does not trigger a notification. The client should attempt to read the last message
 * directly after subscribing.
 */
#define ASDVGATEWAY_SUBSCRIBER_OPTIONS_FLAG_FETCHLASTMESSAGE 1

/**
 * Subscriber options for the local (in-process) Data Tunnel to a publication.
 */
typedef struct ASDVGateway_Subscriber_Options {
    /**
     * Must be set to a combination of the bit flags starting with the
     * ASDVGATEWAY_SUBSCRIBER_OPTIONS_FLAG_ prefix.
     */
    uint64_t flags;

    /**
     * The minimal interval between nearing notifications in milliseconds. The value 0 means "notify
     * on every message" and is the default if no options are specified. If there are new messages
     * coming within the interval of last notification, the callback will only be triggered after
     * the interval.
     */
    uint32_t minIntervalMs;
} ASDVGateway_Subscriber_Options_t;

/**
 * The maximum size in bytes (including the NUL (\0) character) for a SDV VM Name string.
 */
#define ASDVGATEWAY_VM_NAME_MAX_SIZE_BYTES_INCLUDING_NUL 32

/**
 * The maximum size in bytes (including the NUL (\0) character) for a SDV Package Name string.
 */
#define ASDVGATEWAY_PACKAGE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL 128

/**
 * The maximum size in bytes (including the NUL (\0) character) for a Service Bundle Name string.
 */
#define ASDVGATEWAY_SERVICE_BUNDLE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL 48

/**
 * The maximum size in bytes (including the NUL (\0) character) for a Service Instance Name string.
 */
#define ASDVGATEWAY_SERVICE_INSTANCE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL 48

/**
 * The maximum size in bytes (including the NUL (\0) character and 3 delimiters: ':', '.' and '/')
 * for a Service FQIN string.
 */
#define ASDVGATEWAY_SERVICE_FQIN_NAME_MAX_SIZE_BYTES_INCLUDING_NUL 256

/**
 * The maximum size in bytes (including the NUL (\0) character) for a topic name string.
 */
#define ASDVGATEWAY_TOPIC_NAME_MAX_SIZE_BYTES_INCLUDING_NUL 128

/**
 * The maximum size in bytes (including the NUL (\0) character) for a Unit Name string.
 */
#define ASDVGATEWAY_UNIT_NAME_MAX_SIZE_BYTES_INCLUDING_NUL 128

/**
 * The maximum size in bytes (including the NUL (\0) character) for a Unit Type Name string.
 */
#define ASDVGATEWAY_UNIT_TYPE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL 96

/**
 * The size in bytes of the opaque value holder byte array passed to SDV Service Discovery as part
 * of a ServerUnitMetadata or PublisherUnitMetadata.
 */
#define ASDVGATEWAY_UNIT_METADATA_VALUE_HOLDER_SIZE_BYTES 32

/**
 * The maximum size in bytes (including the NUL (\0) character) for a host string.
 */
#define ASDVGATEWAY_HOST_MAX_SIZE_INCLUDING_NUL 256

/**
 * Represents the Unit Type Name as declared by a Service Bundle.
 */
typedef struct ASDVGateway_UnitType {
    char sdvPackageName[ASDVGATEWAY_PACKAGE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
    char serviceBundleName[ASDVGATEWAY_SERVICE_BUNDLE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
    char unitTypeName[ASDVGATEWAY_UNIT_TYPE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
} ASDVGateway_UnitType_t;

/**
 * ApplicationMetadata is used to transmit metadata related to the Publisher
 * or Server. It is commonly used to send serialized FileDescriptorProtos, which define
 * the structure of the messages being transmitted. These FileDescriptorProtos are essential
 * for enabling message parsing on the subscriber's side.
 *
 * The underlying memory for valueHolder must be allocated and lifetime managed by the caller.
 * It should be deallocated only after the execution of the corresponding 'createPublication'
 * or 'registerRpcServer' operations have executed and returned..
 */
typedef struct ASDVGateway_ApplicationMetadata {
    /* Specifies the number of bytes to be read from the byte array referenced by valueHolder */
    uint32_t valueHolderSizeBytes;
    /* Reference to the byte array holding the application metadata */
    uint8_t* valueHolder;
} ASDVGateway_ApplicationMetadata_t;

/**
 * ServerUnitMetadata contains the metadata required for registering a new RPC Server using the SDV
 * Gateway. Corresponds to the standardized metadata for a Server Service Unit registered with
 * Service Discovery.
 */
typedef struct ASDVGateway_ServerUnitMetadata {
    uint32_t version;
} ASDVGateway_ServerUnitMetadata_t;

/**
 * PublisherUnitMetadata contains the metadata required for registering a new Publisher using the
 * SDV Gateway. Corresponds to the standardized metadata for a Publisher Service Unit registered
 * with Service Discovery.
 */
typedef struct ASDVGateway_PublisherUnitMetadata {
    uint32_t version;
    /** The size in bytes of a message that can be read/written to the publication. */
    uint32_t messageSizeBytes;
    /** The number of message that can be buffered by the publication. */
    uint32_t messageCount;
} ASDVGateway_PublisherUnitMetadata_t;

/**
 * PublisherUnitMetadata contains the metadata required for registering a new Publisher using the
 * SDV Gateway. Corresponds to the standardized metadata for a Publisher Service Unit registered
 * with Service Discovery.
 *
 * Introduced in API 37.
 *
 * As the PublisherUnitMetadata binder parcelable from the
 * package google.sdv.service_discovery.common.metadata had a "String topic_name" field
 * added to it, a new version of the corresponding C struct is needed. Thus V2 adds the
 * corresponding topicName member.
 */
typedef struct ASDVGateway_PublisherUnitMetadataV2 {
    uint32_t version;
    /** The size in bytes of a message that can be read/written to the publication. */
    uint32_t messageSizeBytes;
    /** The number of message that can be buffered by the publication. */
    uint32_t messageCount;
    /** The name of the topic this publisher will send messages to. */
    char topicName[ASDVGATEWAY_TOPIC_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
} ASDVGateway_PublisherUnitMetadataV2_t;

/**
 * SocketAddress contains the host and port to connect a socket to in order to talk to the RPC
 * server.
 */
typedef struct ASDVGateway_SocketAddress {
    char host[ASDVGATEWAY_HOST_MAX_SIZE_INCLUDING_NUL];
    uint16_t port;
} ASDVGateway_SocketAddress_t;

/**
 * Creates a new client object for interacting with the SDV Gateway and returns a handle through an
 * output variable. Ownership of the client object is not passed to the called: the client object
 * must be destroyed by calling 'ASDVGateway_Client_delete' with the handle.
 *
 * Only a single client can be be created per process because the identity created by the client for
 * the application is only released once the process exits. Attempting to create a second client
 * will fail with an error even if the first client was deleted. The client communications must be
 * initialized by calling 'ASDVGateway_Client_initComms' before doing RPC or Data Tunnel operations.
 *
 * \param[out] outClient points to variable where the handle for interacting with the client should
 * be stored.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_new(ASDVGateway_Client** outClient,
                                                ASDVGateway_Status_t* outStatus);

/**
 * Closes the Data Tunnel connection and frees all resources allocated by the client. The client
 * must not be used after this point.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_delete(ASDVGateway_Client* client,
                                                   ASDVGateway_Status_t* outStatus);

/**
 * Sets (or clears) the callback function for receiving client state notifications.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] callback function to be called when a client notification is available.
 * \param[in] userData optional value that will be passed back as a parameter of the callback
 * function.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_setClientNotificationCallback(
        const ASDVGateway_Client* client, ASDVGateway_ClientNotificationCallback callback,
        void* userData, ASDVGateway_Status_t* outStatus);

/**
 * Deletes the memory backing the RPC Credentials owned by the SDV Gateway client. The
 * 'rpcCredentials' pointer becomes invalid after this call.
 *
 * \param[in] rpcCredentials pointer to object owned by the SDV Gateway client to delete.
 */
void ASDVGateway_Client_deleteRpcCredentials(ASDVGateway_Client* client,
                                             ASDVGateway_RpcCredentials_t* rpcCredentials);

/**
 * InitCommsParams contains the parameters needed to call initialize the communication between the
 * caller application and other applications using the SDV Comm Stack or SDV Gateway.
 */
typedef struct ASDVGateway_InitCommsParams {
    /** The package name of the calling application. */
    char packageName[ASDVGATEWAY_PACKAGE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
    /** The package name of the calling application. */
    char serviceBundleName[ASDVGATEWAY_SERVICE_BUNDLE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
    /** The name of the service instance. */
    char serviceInstanceName[ASDVGATEWAY_SERVICE_INSTANCE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
} ASDVGateway_InitCommsParams_t;

/**
 * Initializes the SDV Gateway to enable bi-directional communication with remote SDV services for
 * the calling AAOS-IVI application. Creates a service identity for the calling application with the
 * provided identity key, service name and the PackageManager verified package name of the
 * application, and registers it with SDV Gateway.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] initCommsParams identifier parameters for the calling application.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_initComms(
        const ASDVGateway_Client* client, const ASDVGateway_InitCommsParams_t* initCommsParams,
        ASDVGateway_Status_t* outStatus);

/**
 * UnitNameDiscoveryArgs is used to query the Service Discovery API for Service Units by package
 * name and Service Bundle name.
 *
 * Optionally the VM name and the Service Unit name can be specified as part of the query.
 * Optional fields are ignored if the first char is set to the NUL (\0) character.
 */
typedef struct ASDVGateway_UnitNameDiscoveryArgs {
    /**
     * Optional. The name of the SDV VM on which identified Service Units are registered.
     */
    char sdvVmName[ASDVGATEWAY_VM_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
    /**
     * Required. The name of the SDV Package within which the identified Service Units (and
     * containing Bundle) were deployed.
     */
    char packageName[ASDVGATEWAY_PACKAGE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
    /**
     * Required. The name of Service Bundle which registered the identified Service Units.
     */
    char serviceBundleName[ASDVGATEWAY_SERVICE_BUNDLE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
    /**
     * Optional. The service unit name which was used during the Data Tunnel publisher registration
     * or RPC server registration.
     */
    char serviceUnitName[ASDVGATEWAY_UNIT_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
} ASDVGateway_UnitNameDiscoveryArgs_t;

/**
 * ServiceFqin stores the Fully Qualified Instance Name (FQIN). The FQIN is the full human readable
 * name of a registered Service Bundle instance.
 *
 * A Service Bundle can have multiple multiple RPC servers and Data Tunnel publishers. The RPC
 * servers and Data Tunnel publishers share the same FQIN and have different service unit names. The
 * 'ASDVGateway_ServiceUnitIdentifier_t' is used to fully identify an RPC server or Data Tunnel
 * publisher.
 *
 * TODO: b/384478119 - Add API to validate service fqin and return an object of
 * ASDVGateway_ServiceFqin_t
 */
typedef struct ASDVGateway_ServiceFqin {
    /** The name of the SDV VM on which the Service Bundle instance is registered. */
    char sdvVmName[ASDVGATEWAY_VM_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
    /** The name of the SDV Package Name within which this Service Bundle was deployed. */
    char packageName[ASDVGATEWAY_PACKAGE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
    /** The Service Bundle Name of the registered Service Bundle instance. */
    char serviceBundleName[ASDVGATEWAY_SERVICE_BUNDLE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
    /** The name of the service instance. */
    char serviceInstanceName[ASDVGATEWAY_SERVICE_INSTANCE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
} ASDVGateway_ServiceFqin_t;

/**
 * Get the FQIN created during the initialization of the communication with the SDV Gateway for the
 * calling AAOS-IVI application.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[out] outServiceFqin pointer to a structure where the ServiceFqin result should be filled.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_getOwnServiceFqin(
        const ASDVGateway_Client* client, ASDVGateway_ServiceFqin_t* outServiceFqin,
        ASDVGateway_Status_t* outStatus);

/**
 * Get the FQIN created during the initialization of the communication with the SDV Gateway for the
 * calling AAOS-IVI application as a NIL terminated string. The FQIN in string format can be set as
 * a custom header (with the "x-sdv-fqin" key) when connecting to RPC servers as a client.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] maxFqinAsStringSizeBytes the number of bytes that the function is allowed to write to
 * the 'outFqinAsString' buffer. The call fails if it's not sufficient to fit the string (including
 * the NUL).
 * \param[out] outFqinAsString the char array to store the FQIN as string (including the NUL (\0)
 * character).
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_getOwnServiceFqinAsString(
        const ASDVGateway_Client* client, uint32_t maxFqinAsStringSizeBytes, char* outFqinAsString,
        ASDVGateway_Status_t* outStatus);

/**
 * Returns whether the device is ready for RPC APIs (e.g. ASDVGateway_Client_registerRpcServer).
 *
 * When this function returns false, all RPC related functions will fail. The state of RPC
 * availability can be monitored by ASDVGateway_ClientNotificationCallback with
 * ASDVGateway_ClientNotificationType_RpcAvailabilityChanged as notificationType.
 *
 * Calling ASDVGateway_Client_unbindProcessFromSdvRpcNetworkInterface does not affect the result of
 * this function, but the application developer must ensure that sockets of RPC servers or clients
 * of RPC servers are created using the SDV-RPC VLAN network interface.
 *
 * \param[in] client opaque pointer to a client object.
 * \return true when SDV RPC is available, false when SDV RPC is not available or client is nullptr.
 */
bool ASDVGateway_Client_isRpcAvailable(const ASDVGateway_Client* client);

/**
 * Returns true if the SDV-RPC VLAN network interface is the network of the process (also implies
 * that the device is ready for RPC APIs, see ASDVGateway_Client_isRpcAvailable).
 *
 * New RPC server sockets and new RPC client socket must be created while the SDV-RPC VLAN is the
 * default network of the process.
 *
 * \param[in] client opaque pointer to a client object.
 * \return true if the SDV-RPC VLAN network interface is the network of the process, false when the
 * client is null or the SDV-RPC VLAN is not bound to the process.
 */
bool ASDVGateway_Client_isProcessBoundToSdvRpcNetworkInterface(const ASDVGateway_Client* client);

/**
 * Unbinds the process from the SDV-RPC VLAN network interface.
 *
 * The client library automatically binds the process to the SDV-RPC VLAN network interface.
 * Applications only need to use this API call if they must to clear the network binding of the
 * process in order to use the default network interface instead of the SDV-RPC network interface.
 * For example: if the SDV-RPC VLAN is restricted and connecting to the internet (using libraries
 * that does not give the caller control over the network interface) is only possible using the
 * default network interface (not SDV-RPC VLAN) a caller can do the steps:
 *
 * 1. Call this API to unbind SDV-RPC VLAN.
 * 2. Open the sockets for the internet connection on the default network interface.
 * 3. Call ASDVGateway_Client_bindProcessToSdvRpcNetworkInterface to bind the process to SDV-RPC
 * VLAN.
 *
 * After ASDVGateway_Client_unbindProcessFromSdvRpcNetworkInterface has been called it's not
 * possible to create new RPC server sockets or to open any new RPC client socket's using SDV-RPC
 * VLAN until ASDVGateway_Client_bindProcessToSdvRpcNetworkInterface is called. Internally calls
 * android_setprocnetwork(NETWORK_UNSPECIFIED). All sockets that were created prior to this API call
 * (for example RPC servers, or connections to RPC servers) remain valid and continue to use the
 * network interface from the time of their creation.
 *
 * The call is successful and returns a status of OK if: the processes's network is already set to
 * the desired value or if the network was set successfully to the new value. Attempting to set the
 * network to the SDV-RPC VLAN network before RPC is available (see
 * ASDVGateway_Client_isRpcAvailable and ASDVGateway_ClientNotificationType_RpcAvailabilityChanged)
 * will return a FAILED_PRECONDITION. If the underlying API call for switching the network fails and
 * INTERNAL error status is returned.
 *
 * \param[in] client opaque pointer to a client object.
 * \return a success status code if the process was bound to SDV-RPC VLAN, or the failure code in
 * case of error. The error message can only be retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_unbindProcessFromSdvRpcNetworkInterface(
        const ASDVGateway_Client* client, ASDVGateway_Status_t* outStatus);

/**
 * Binds the process to the SDV-RPC VLAN network interface.
 *
 * The client library automatically binds the process to the SDV-RPC VLAN network interface.
 * Applications only need to use this API call if they have called
 * ASDVGateway_Client_unbindProcessFromSdvRpcNetworkInterface to unbind the process's network and
 * would like to re-bind it to the SDV-RPC VLAN network interface. Internally calls
 * android_setprocnetwork(...). All sockets that were created prior to this API call (for example
 * RPC Server, or connections to RPC servers) remain valid and continue to use the network interface
 * from the time of their creation.
 *
 * The call is successful and returns a status of OK if: the processes's network is already set to
 * the desired value or if the network was set successfully to the new value. Attempting to set the
 * network to the SDV-RPC VLAN network before RPC is available (see
 * ASDVGateway_Client_isRpcAvailable and ASDVGateway_ClientNotificationType_RpcAvailabilityChanged)
 * will return a FAILED_PRECONDITION. If the undelying API call for switching the network fails and
 * INTERNAL error status is returned.
 *
 * \param[in] client opaque pointer to a client object.
 * \return a success status code if the process was bound to SDV-RPC VLAN, or the failure code in
 * case of error. The error message can only be retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_bindProcessToSdvRpcNetworkInterface(
        const ASDVGateway_Client* client, ASDVGateway_Status_t* outStatus);

/**
 * Verifies if the RPC server should allow the RPC client to communicate with it. The RPC server
 * with the serviceUnitName is registered by the calling AAOS-IVI application.
 *
 * If insecure mode is used (see 'ASDVGateway_Client_rpcCredentials') the
 * clientSubjectAlternativeName parameter is ignored and the clientSubjectAlternativeNameSize
 * parameter must be set to 0.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] clientSubjectAlternativeName the SAN field contained in the client's certificate.
 * \param[in] clientSubjectAlternativeNameSize the size in bytes of SAN field contained in the
 * client's certificate (excluding the terminating NUL (\0) character).
 * \param[in] clientFqinHeader the FQIN header contained in the client's request.
 * \param[in] clientFqinHeaderSize the size in bytes of the FQIN header contained in the client's
 * request (excluding the terminating NUL (\0) character).
 * \param[in] serviceUnitName the service unit name of the RPC server.
 * \param[in] serviceUnitNameSize the size in bytes of the service unit name of the RPC server
 * (excluding the terminating NUL (\0) character).
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return ASDVGateway_StatusCode_OK if the client is authorized to communicate to the server,
 * ASDVGateway_StatusCode_PERMISSION_DENIED if the client is not authorized to communicate with the
 * server, or a failure code in case of error. The error message can only be retrieved using
 * 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_verifyRpcClientAuthorization(
        const ASDVGateway_Client* client, const char* clientSubjectAlternativeName,
        uint32_t clientSubjectAlternativeNameSize, const char* clientFqinHeader,
        uint32_t clientFqinHeaderSize, const char* serviceUnitName, uint32_t serviceUnitNameSize,
        ASDVGateway_Status_t* outStatus);

/**
 * Validates if the provided service FQIN string conforms to the expected structure, and returns
 * a struct object of ASDVGateway_ServiceFqin_t in case the service FQIN is valid.
 * Returns an error status code in case the service FQIN is invalid.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] serviceFqin pointer to a char array containing the full qualified instance name
 * \param[in] serviceFqinSize size of the serviceFqin char array in bytes (excluding the terminating
 * NUL (\0) character).
 * \param[out] outServiceFqin pointer to a structure where the ServiceFqin struct should be stored
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_createServiceFqin(
        const ASDVGateway_Client* client, const char* serviceFqin, uint32_t serviceFqinSize,
        ASDVGateway_ServiceFqin_t* outServiceFqin, ASDVGateway_Status_t* outStatus);

/**
 * ServiceUnitIdentifier fully identifies an RPC server or Data Tunnel publisher by its FQIN and
 * service unit name.
 */
typedef struct ASDVGateway_ServiceUnitIdentifier {
    /** Fully Qualified Instance Name (FQIN) of the Service Bundle instance. */
    ASDVGateway_ServiceFqin_t serviceFqin;
    /** The service unit name of an RPC server or Data Tunnel publisher made available by the
     * Service Bundle instance. */
    char serviceUnitName[ASDVGATEWAY_UNIT_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
} ASDVGateway_ServiceUnitIdentifier_t;

/**
 * ServiceUnitChangeEventType contains the service unit event types.
 */
enum ASDVGateway_ServiceUnitChangeEventType : uint8_t {
    /**
     * Type for the service unit registration event.
     */
    ASDVGateway_ServiceUnitChangeEventType_REGISTERED = 1,
    /**
     * Type for the service unit unregistration event.
     */
    ASDVGateway_ServiceUnitChangeEventType_UNREGISTERED = 2,
};

/**
 * Opaque pointer to a service unit definition.
 */
struct ASDVGateway_ServiceUnitDefinition;
typedef ASDVGateway_ServiceUnitDefinition ASDVGateway_ServiceUnitDefinition;

/**
 * Returns the service unit identifier of the service unit definition in a memory location provided
 * by the caller.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] serviceUnitDefinition opaque pointer to a service unit definition.
 * \param[out] outServiceUnitIdentifier pointer to a structure where the service unit identifier
 * should be stored.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(
        const ASDVGateway_Client* client,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        ASDVGateway_ServiceUnitIdentifier_t* outServiceUnitIdentifier,
        ASDVGateway_Status_t* outStatus);

/**
 * Returns the unit type of the service unit definition in a memory location provided by the caller.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] serviceUnitDefinition opaque pointer to a service unit definition.
 * \param[out] outUnitType pointer to a structure where the unit type should be stored.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getUnitType(
        const ASDVGateway_Client* client,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        ASDVGateway_UnitType_t* outUnitType, ASDVGateway_Status_t* outStatus);

/**
 * Returns whether the service unit definition has server unit metadata in a memory location
 * provided by the caller.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] serviceUnitDefinition opaque pointer to a service unit definition.
 * \return true if the service unit definition has server unit metadata, false otherwise.
 */
bool ASDVGateway_ServiceUnitDefinition_hasServerUnitMetadata(
        const ASDVGateway_Client* client,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition);

/**
 * Returns whether the service unit definition has publisher unit metadata in a memory location
 * provided by the caller.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] serviceUnitDefinition opaque pointer to a service unit definition.
 * \return true if the service unit definition has publisher unit metadata, false otherwise.
 */
bool ASDVGateway_ServiceUnitDefinition_hasPublisherUnitMetadata(
        const ASDVGateway_Client* client,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition);

/**
 * Returns the size in bytes of the value holder of the service unit definition in a memory location
 * provided by the caller.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] serviceUnitDefinition opaque pointer to a service unit definition.
 * \param[out] outValueHolderSize pointer to a variable where the size in bytes of the value holder
 * should be stored.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getValueHolderSizeBytes(
        const ASDVGateway_Client* client,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        uint32_t* outValueHolderSize, ASDVGateway_Status_t* outStatus);

/**
 * Returns the value holder of the service unit definition in a memory location provided by the
 * caller. The caller is responsible for allocating a large enough output buffer.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] serviceUnitDefinition opaque pointer to a service unit definition.
 * \param[in] maxValueHolderBufferSize the maximum bytes size of the 'outValueHolder' buffer.
 * \param[out] outValueHolder pointer to a buffer where the value holder should be stored. The
 * caller MUST ensure the buffer is at least 'maxValueHolderBufferSize' bytes in size.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getValueHolderBuffer(
        const ASDVGateway_Client* client,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        uint32_t maxValueHolderBufferSize, uint8_t* outValueHolder,
        ASDVGateway_Status_t* outStatus);

/**
 * Returns the server unit metadata of the service unit definition in a memory location provided by
 * the caller.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] serviceUnitDefinition opaque pointer to a service unit definition.
 * \param[out] outServerUnitMetadata pointer to a structure where the server unit metadata should be
 * stored.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getServerUnitMetadata(
        const ASDVGateway_Client* client,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        ASDVGateway_ServerUnitMetadata_t* outServerUnitMetadata, ASDVGateway_Status_t* outStatus);

/**
 * Returns the publisher unit metadata of the service unit definition in a memory location provided
 * by the caller.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] serviceUnitDefinition opaque pointer to a service unit definition.
 * \param[out] outPublisherUnitMetadata pointer to a structure where the publisher unit metadata
 * should be stored.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadata(
        const ASDVGateway_Client* client,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        ASDVGateway_PublisherUnitMetadata_t* outPublisherUnitMetadata,
        ASDVGateway_Status_t* outStatus);

/**
 * Returns the publisher unit metadata of the service unit definition in a memory location provided
 * by the caller.
 *
 * Compared to ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadata, V2 takes a
 * ASDVGateway_PublisherUnitMetadataV2_t parameter. See documentation of
 * ASDVGateway_PublisherUnitMetadataV2_t for details.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] serviceUnitDefinition opaque pointer to a service unit definition.
 * \param[out] outPublisherUnitMetadata pointer to a structure where the publisher unit metadata
 * should be stored.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_ServiceUnitDefinition_getPublisherUnitMetadataV2(
        const ASDVGateway_Client* client,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition,
        ASDVGateway_PublisherUnitMetadataV2_t* outPublisherUnitMetadata,
        ASDVGateway_Status_t* outStatus);

/**
 * ServiceUnitChangeListenerCallback is a listener callback function for service unit events.
 *
 * NOTE: The callback function must avoid blocking or lengthy computation, as this will delay
 * delivery of other notifications or other internal operations.
 */
typedef void (*ASDVGateway_ServiceUnitChangeListenerCallback)(
        const ASDVGateway_ServiceUnitChangeEventType eventType,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition, void* userData);

struct ASDVGateway_ServiceUnitChangeByTypeListenerHandle;
typedef ASDVGateway_ServiceUnitChangeByTypeListenerHandle
        ASDVGateway_ServiceUnitChangeByTypeListenerHandle;

struct ASDVGateway_ServiceUnitChangeByNameListenerHandle;
typedef ASDVGateway_ServiceUnitChangeByNameListenerHandle
        ASDVGateway_ServiceUnitChangeByNameListenerHandle;

/**
 * Registers a listener that will receive asynchronous registration/unregistration events for
 * service units with the specified unit type. The listener continues to receive events until
 * 'ASDVGateway_Client_unregisterListenerForServiceUnitChangeByType' is called on the returned
 * handle.
 *
 * The listener receives (asynchronous) events for all currently registered service units that match
 * the unit type immediately after this call.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] unitType pointer to a structure containing the package name, service bundle name, and
 * unit type name for the service unit to listen for.
 * \param[in] listenerCallback callback function to be called when a service unit change event is
 * available. Called asynchronously in a thread owned by the SDV Gateway client.
 * \param[in] userData optional value that will be passed back as a parameter of the callback
 * function.
 * \param[out] outListenerHandle pointer to a handle where the listener handle should be stored.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_registerListenerForServiceUnitChangeByType(
        const ASDVGateway_Client* client, const ASDVGateway_UnitType_t* unitType,
        ASDVGateway_ServiceUnitChangeListenerCallback listenerCallback, void* userData,
        ASDVGateway_ServiceUnitChangeByTypeListenerHandle** outListenerHandle,
        ASDVGateway_Status_t* outStatus);

/**
 * Unregisters a listener for service unit change events by unit type.
 *
 * It is guaranteed that after this returns that there will be no further callback executions,
 * and none are currently in progress, with one exception:
 *
 * If this unregistration function is called *from within* an execution of the callback -- in
 * that case this function will succeed and return control to the currently-executing callback,
 * but no subsequent callback execution will be started.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] listenerHandle handle returned by a previous call to
 * 'ASDVGateway_Client_registerListenerForServiceUnitChangeByType'.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_unregisterListenerForServiceUnitChangeByType(
        const ASDVGateway_Client* client,
        ASDVGateway_ServiceUnitChangeByTypeListenerHandle* listenerHandle,
        ASDVGateway_Status_t* outStatus);

/**
 * Registers a listener that will receive asynchronous registration/unregistration events for
 * service units with a matching name. The listener continues to receive events until
 * 'ASDVGateway_Client_unregisterListenerForServiceUnitChangeByType' is called on the returned
 * handle.
 *
 * The listener receives (asynchronous) events for all currently registered service units that match
 * the service unit name immediately after this call.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] unitName pointer to a structure containing the package name, service bundle name, and
 * service unit name for the service unit to listen for.
 * \param[in] listenerCallback callback function to be called when a service unit change event is
 * available. Called asynchronously in a thread owned by the SDV Gateway client.
 * \param[in] userData optional value that will be passed back as a parameter of the callback
 * function.
 * \param[out] outListenerHandle pointer to a handle where the listener handle should be stored.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_registerListenerForServiceUnitChangeByName(
        const ASDVGateway_Client* client, const ASDVGateway_UnitNameDiscoveryArgs_t* unitName,
        ASDVGateway_ServiceUnitChangeListenerCallback listenerCallback, void* userData,
        ASDVGateway_ServiceUnitChangeByNameListenerHandle** outListenerHandle,
        ASDVGateway_Status_t* outStatus);

/**
 * Unregisters a listener for service unit change events by name.
 *
 * It is guaranteed that after this returns that there will be no further callback executions,
 * and none are currently in progress, with one exception:
 *
 * If this unregistration function is called *from within* an execution of the callback -- in
 * that case this function will succeed and return control to the currently-executing callback,
 * but no subsequent callback execution will be started.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] listenerHandle handle returned by a previous call to
 * 'ASDVGateway_Client_registerListenerForServiceUnitChangeByName'.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_unregisterListenerForServiceUnitChangeByName(
        const ASDVGateway_Client* client,
        ASDVGateway_ServiceUnitChangeByNameListenerHandle* listenerHandle,
        ASDVGateway_Status_t* outStatus);

/**
 * Callback for receiving results from ASDVGateway_Client_fetchServiceUnits* functions.
 *
 * \param serviceUnitDefinition opaque pointer to the service unit definition for one result.
 * Its lifetime is not guaranteed to last beyond the callback function's execution, and the
 * pointer should not be stored elsewhere by the callback and accessed after it returns.
 * \param userData optional value set by the user together with the callback.
 */
typedef void (*ASDVGateway_FetchServiceUnitsCallback)(
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition, void* userData);

/**
 * Fetches all currently registered service units that have the specified unit type. The callback
 * receives the service units one by one during the function call. The callback is not called again
 * after this function completes.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] unitType pointer to a structure containing the package name, service bundle name, and
 * unit type name for the service unit to fetch.
 * \param[in] callback callback function to be called for each service unit definition. Called
 * synchronously before the fetch completes in the thread of the caller.
 * \param[in] userData optional value that will be passed back as a parameter of the callback
 * function.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_fetchServiceUnitsByType(
        const ASDVGateway_Client* client, const ASDVGateway_UnitType_t* unitType,
        ASDVGateway_FetchServiceUnitsCallback callback, void* userData,
        ASDVGateway_Status_t* outStatus);

/**
 * Fetches all the currently registered service units that match the specified name. The callback
 * receives the service units one by one during the function call. The callback is not called again
 * after this function completes.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] unitName pointer to a structure containing the package name, service bundle name, and
 * service unit name for the service unit to fetch.
 * \param[in] callback callback function to be called for each service unit definition. Called
 * synchronously before the fetch completes in the thread of the caller.
 * \param[in] userData optional value that will be passed back as a parameter of the callback
 * function.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_fetchServiceUnitsByName(
        const ASDVGateway_Client* client, const ASDVGateway_UnitNameDiscoveryArgs_t* unitName,
        ASDVGateway_FetchServiceUnitsCallback callback, void* userData,
        ASDVGateway_Status_t* outStatus);

/**
 * CreateRpcServerParams contains the parameters for creating and registering a RPC server with SDV
 * Gateway.
 */
typedef struct ASDVGateway_RegisterRpcServerParams {
    /** The service unit name of the RPC server to create. */
    char serviceUnitName[ASDVGATEWAY_UNIT_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
    /** The unit type that the service will be implementing. */
    ASDVGateway_UnitType_t unitType;
    /** The port where SDV-SD and RpcAgent should listen for connections on. */
    uint16_t listeningPort;
    /**
     * The metadata of the application to be serviced by this RPC server, consisting of version.
     */
    ASDVGateway_ServerUnitMetadata_t serverUnitMetadata;
    /**
     * The metadata of the application to be serviced by this RPC server, Consists of pointer to
     * byte array valueHolder, and the size of valueHolder in bytes
     */
    ASDVGateway_ApplicationMetadata_t applicationMetadata;
} ASDVGateway_RegisterRpcServerParams_t;

/**
 * Returns the credentials required to create an RPC server prior to registering it by calling
 * 'ASDVGateway_Client_registerRpcServer'. The operation is successful and the credentials are set
 * to null if insecure communication must be used.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[out] outRpcCredentials points to a pointer where a handle owned by the client with the RPC
 * credentials should be stored or null if insecure credentials must be used. The memory to the
 * ASDVGateway_RpcCredentials_t is owned by the client and must be deleted by calling
 * 'ASDVGateway_Client_deleteRpcCredentials' when the caller does not need the RPC credentials
 * anymore.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_rpcCredentials(
        const ASDVGateway_Client* client, ASDVGateway_RpcCredentials_t** outRpcCredentials,
        ASDVGateway_Status_t* outStatus);

/**
 * Registers an RPC server that has already been created in this applications's process with SDV
 * Gateway using the provided parameters.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] registerRpcServerParams parameters for registering a new RPC server.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_registerRpcServer(
        const ASDVGateway_Client* client,
        const ASDVGateway_RegisterRpcServerParams_t* registerRpcServerParams,
        ASDVGateway_Status_t* outStatus);

/**
 * Registers an RPC server that has already been created in this applications's process with SDV
 * Gateway using the provided parameters.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] registerRpcServerParams parameters for registering a new RPC server.
 * \param[out] outServerSocketFileDescriptor points to the variable where the server's socket fd
 * should be stored. The socket fd should used by the caller to create the RPC server. Can't be
 * null.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_registerRpcServerWithFd(
        const ASDVGateway_Client* client,
        const ASDVGateway_RegisterRpcServerParams_t* registerRpcServerParams,
        int32_t* outServerSocketFileDescriptor, ASDVGateway_Status_t* outStatus);

/**
 * UnregisterRpcServerParams contains the parameters for unregistering a RPC server with SDV
 * Gateway.
 */
typedef struct ASDVGateway_UnregisterRpcServerParams {
    /** The service unit name of the RPC server to unregister. */
    char serviceUnitName[ASDVGATEWAY_UNIT_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
} ASDVGateway_UnregisterRpcServerParams_t;

/**
 * Unregisters an RPC server that has been registered before with the given service name.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] params params to unregistering a new RPC server.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_unregisterRpcServer(
        const ASDVGateway_Client* client, const ASDVGateway_UnregisterRpcServerParams* params,
        ASDVGateway_Status_t* outStatus);

/**
 * ConnectToRpcServerByNameParams contains the parameters needed to find an already registered RPC
 * server by name.
 */
typedef struct ASDVGateway_FindRpcServerByNameParams {
    char sdvVmName[ASDVGATEWAY_VM_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
    char packageName[ASDVGATEWAY_PACKAGE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
    char serviceBundleName[ASDVGATEWAY_SERVICE_BUNDLE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
    char serviceUnitName[ASDVGATEWAY_UNIT_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
} ASDVGateway_FindRpcServerByNameParams_t;

/**
 * Connects to a RPC server and returns the grpc_channel to communicate with it. The RPC server
 * instance is searched by service unit name.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] findRpcServerByNameParams containing the package, service bundle, and service unit
 * name for the RPC server to locate.
 * \param[out] outSocketAddress points to a structure owned by the caller where the socket address
 * should be stored.
 * \param[out] outRpcCredentials points to a pointer where a handle owned by the client with the RPC
 * credentials should be stored or null if an insecure channel should be used. The memory to the
 * ASDVGateway_RpcCredentials_t is owned by the client and must be deleted by calling
 * 'ASDVGateway_Client_deleteRpcCredentials' when the caller does not need the RPC credentials
 * anymore.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_findRpcServerByName(
        const ASDVGateway_Client* client,
        const ASDVGateway_FindRpcServerByNameParams_t* findRpcServerByNameParams,
        ASDVGateway_SocketAddress_t* outSocketAddress,
        ASDVGateway_RpcCredentials_t** outRpcCredentials, ASDVGateway_Status_t* outStatus);

/**
 * Connects to a RPC server and returns the grpc_channel to communicate with it. The RPC server
 * instance is searched by service unit name.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] findRpcServerByNameParams containing the package, service bundle, and service unit
 * name for the RPC server to locate.
 * \param[out] outClientSocketFileDescriptor points to the variable where the client socket fd
 * should be stored. The socket fd is used by the caller to create the client channel to the RPC
 * server. Can't be null.
 * \param[out] outRpcCredentials points to a pointer where a handle owned by the client with the RPC
 * credentials should be stored or null if an insecure channel should be used. The memory to the
 * ASDVGateway_RpcCredentials_t is owned by the client and must be deleted by calling
 * 'ASDVGateway_Client_deleteRpcCredentials' when the caller does not need the RPC credentials
 * anymore.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_findRpcServerByNameWithFd(
        const ASDVGateway_Client* client,
        const ASDVGateway_FindRpcServerByNameParams_t* findRpcServerByNameParams,
        int32_t* outClientSocketFileDescriptor, ASDVGateway_RpcCredentials_t** outRpcCredentials,
        ASDVGateway_Status_t* outStatus);

/**
 * Parameters for creating a Data Tunnel publication.
 */
typedef struct ASDVGateway_CreatePublicationParams {
    /** The name of the service unit to register and create a publisher for. */
    char serviceUnitName[ASDVGATEWAY_UNIT_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
    /** The unit type of the service unit to register and create a publisher for. */
    ASDVGateway_UnitType_t unitType;
    /**
     * The version, the size in bytes of the publication's messages, the number of messages that
     * can be stored in the publication
     */
    ASDVGateway_PublisherUnitMetadata_t publisherUnitMetadata;
    /**
     * Consists of pointer to  byte array valueHolder, and the size of valueHolder in bytes
     */
    ASDVGateway_ApplicationMetadata_t applicationMetadata;
} ASDVGateway_CreatePublicationParams_t;

/**
 * Parameters for creating a Data Tunnel publication. V2
 *
 * Introduced in API 37
 *
 * V2 takes in a ASDVGateway_PublisherUnitMetadataV2_t instead
 * of ASDVGateway_PublisherUnitMetadata_t.
 * See the documentation of ASDVGateway_PublisherUnitMetadataV2_t for details.
 *
 */
typedef struct ASDVGateway_CreatePublicationParamsV2 {
    /** The name of the service unit to register and create a publisher for. */
    char serviceUnitName[ASDVGATEWAY_UNIT_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
    /** The unit type of the service unit to register and create a publisher for. */
    ASDVGateway_UnitType_t unitType;
    /**
     * The version, the size in bytes of the publication's messages, the number of messages that
     * can be stored in the publication
     */
    ASDVGateway_PublisherUnitMetadataV2_t publisherUnitMetadata;
    /**
     * Consists of pointer to  byte array valueHolder, and the size of valueHolder in bytes
     */
    ASDVGateway_ApplicationMetadata_t applicationMetadata;
} ASDVGateway_CreatePublicationParamsV2_t;

/**
 * Creates a new Data Tunnel publication for a service unit with the specified parameters and
 * registers the service unit (making it discoverable). Returns the publication's metadata though an
 * output variable. To publish messages use 'ASDVGateway_Client_publishMessages'.
 *
 * Deprecated: Use ASDVGateway_Client_createPublicationV2 instead.
 *
 * The created publication can be found by other applications by
 * a) name: using the package name and bundle name of the application + serviceUnitName.
 * b) type: using the UnitType. The UnitType is independent of the application's identity and of
 * the serviceUnitName.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] createPublicationParams the arguments for creating a Data Tunnel publication.
 * \param[out] outPublicationMetadata the information for publishing messages to the publication
 * from this application's process.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_createPublication(
        const ASDVGateway_Client* client,
        const ASDVGateway_CreatePublicationParams_t* createPublicationParams,
        ASDVGateway_PublicationMetadata_t* outPublicationMetadata, ASDVGateway_Status_t* outStatus)
        __DEPRECATED_IN(37, "Use ASDVGateway_Client_createPublicationV2 instead.");

/**
 * Creates a new Data Tunnel publication for a service unit with the specified parameters and
 * registers the service unit (making it discoverable). Returns the publication's metadata though an
 * output variable. To publish messages use 'ASDVGateway_Client_publishMessages'.
 *
 * Compared to ASDVGateway_Client_createPublication, V2 takes a
 * ASDVGateway_CreatePublicationParamsV2_t parameter. See documentation of
 * ASDVGateway_CreatePublicationParamsV2_t for details.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] createPublicationParams the arguments for creating a Data Tunnel publication.
 * \param[out] outPublicationMetadata the information for publishing messages to the publication
 * from this application's process.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_createPublicationV2(
        const ASDVGateway_Client* client,
        const ASDVGateway_CreatePublicationParamsV2_t* createPublicationParams,
        ASDVGateway_PublicationMetadata_t* outPublicationMetadata, ASDVGateway_Status_t* outStatus);

/**
 * Destroys a previously created Data Tunnel publication and unregisters its service unit.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] createPublicationParams the arguments for creating a Data Tunnel publication.
 * \param[out] outPublicationMetadata the information for publishing messages to the publication
 * from this application's process.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_destroyPublication(ASDVGateway_Client* client,
                                                               int32_t publicationId,
                                                               ASDVGateway_Status_t* outStatus);

typedef struct ASDVGateway_SubscribeToPublicationByNameParams {
    char sdvVmName[ASDVGATEWAY_VM_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
    char packageName[ASDVGATEWAY_PACKAGE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
    char serviceBundleName[ASDVGATEWAY_SERVICE_BUNDLE_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
    char serviceUnitName[ASDVGATEWAY_UNIT_NAME_MAX_SIZE_BYTES_INCLUDING_NUL];
} ASDVGateway_SubscribeToPublicationByNameParams_t;

/**
 * Subscribes to the publication identified by service unit name and returns publication information
 * required for reading messages published by the publication.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] subscribeToPublicationByNameParams identifies the publication to subscriber to by
 * name.
 * \param[in] options optional options for reading the messages of the publication from this
 * application's process.
 * \param[in] notificationCallback triggered when data is available for the subscribed publications.
 * Set the callback to null to not receive any notifications for this publication. After the
 * subscribe call, the callback for receiving notifications can be changed by calling
 * 'ASDVGateway_Client_setNotificationCallbackForPublicationId'.
 * \param[in] notificationCallbackUserData optional value that will be passed back as a parameter of
 * the callback function.
 * \param[out] outPublicationMetadata the information for reading messages of the publication from
 * this application's process.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_subscribeToPublicationByName(
        const ASDVGateway_Client* client,
        const ASDVGateway_SubscribeToPublicationByNameParams_t* subscribeToPublicationByNameParams,
        const ASDVGateway_Subscriber_Options_t* options,
        ASDVGateway_SubscriptionNotificationCallback notificationCallback,
        void* notificationCallbackUserData,
        ASDVGateway_PublicationMetadata_t* outPublicationMetadata, ASDVGateway_Status_t* outStatus);

/**
 * Sets the notification callback for a the publication subscription. Replaces callbacks that were
 * set for the publication in 'ASDVGateway_Client_subscribeToPublicationByName' or previous set
 * notification calls. Setting the callback to null is allowed and will result in no notifications
 * being sent, reading by polling is still possible.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] publicationId identifies the publication to set a notification callback for.
 * \param[in] subscribeToPublicationByNameParams identifies the publication to subscriber to by
 * name.
 * \param[in] notificationCallback triggered when data is available for the subscribed publications.
 * Set the callback to null to not receive any notifications for this publication.
 * \param[in] notificationCallbackUserData optional value that will be passed back as a parameter of
 * the callback function.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_setNotificationCallbackForPublicationId(
        const ASDVGateway_Client* client, const int32_t publicationId,
        ASDVGateway_SubscriptionNotificationCallback notificationCallback,
        void* notificationCallbackUserData, ASDVGateway_Status_t* outStatus);

/**
 * Unsubscribes from the publication identified by publication Id.
 *
 * \param[in] client opaque pointer to a client object.
 * \param[in] publicationId identifies the publication to unsubscribe from.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_unsubscribeFromPublication(
        const ASDVGateway_Client* client, int32_t publicationId, ASDVGateway_Status_t* outStatus);

/**
 * Get the number of messages available to read from the Data Tunnel FMQ of the subscription
 * with the specified publication id.
 * Returns 'ASDVGateway_StatusCode_OK' if able to determine number of available messages
 * 'ASDVGateway_StatusCode_UNAVAILABLE' when unable to determine number of messages available for
 * reading.
 *
 *
 * \param client opaque pointer to a client object.
 * \param srcPublicationId the id of the publication to read messages from. Value returned by
 * successful subscribe to publication calls.
 * \param outAvailableToRead pointer to variable that will contain the actual number of
 * messages available to read.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_availableToRead(ASDVGateway_Client* client,
                                                            int32_t srcPublicationId,
                                                            uint32_t* outAvailableToRead,
                                                            ASDVGateway_Status_t* outStatus);

/**
 * Reads message(s) from the Data Tunnel FMQ of the subscription with the specified publication id.
 * Returns 'ASDVGateway_StatusCode_OK' if at least one message was read,
 * 'ASDVGateway_StatusCode_UNAVAILABLE' when no messages are available for reading,
 * 'ASDVGateway_StatusCode_DATA_LOSS' when buffer overflow happens and messages have been skipped.
 *
 * When ASDVGateway_StatusCode_DATA_LOSS is returned, the buffer might be written with dirty data
 * and should be discarded.
 *
 * \param client opaque pointer to a client object.
 * \param srcPublicationId the id of the publication to read messages from. Value returned by
 * successful subscribe to publication calls.
 * \param destMessagesBuffer pointer to a destination buffer for read messages into. The caller MUST
 * ensure the buffer is at least destMessagesBufferMaxSize bytes in size.
 * \param destMessagesBufferMaxSize the number of bytes that the function is allowed to write to the
 * buffer. At most floor(destMessagesBufferMaxSize / messageSizeBytes) messages can be read.
 * \param outActualMessageCount pointer to variable that will contain the actual number of read
 * messages.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_readAvailableMessages(
        ASDVGateway_Client* client, int32_t srcPublicationId, uint8_t* destMessagesBuffer,
        uint32_t destMessagesBufferMaxSize, uint32_t* outActualMessageCount,
        ASDVGateway_Status_t* outStatus);

/**
 * Reads the latest message(s) from the Data Tunnel FMQ of the subscription with the specified
 * publication id. Returns 'ASDVGateway_StatusCode_OK' if at least one message was read,
 * 'ASDVGateway_StatusCode_UNAVAILABLE' when no messages are available for reading,
 * 'ASDVGateway_StatusCode_DATA_LOSS' when buffer overflow happens and messages have been skipped.
 *
 * When ASDVGateway_StatusCode_DATA_LOSS is returned, the buffer might be written with dirty data
 * and should be discarded.
 *
 * All available messages from the FMQ are consumed by this call: if the destination buffer can fit
 * more messages than what is available in the FMQ - older messages are skipped.
 *
 * For example if the FMQ has 5 messages available and this API is called with a destination buffer
 * that fits 2 messages: the oldest 3 messages are skipped and the latest 2 messages are filled in
 * the destination buffer, leaving 0 messages available for reading in the FMQ.
 *
 * \param client opaque pointer to a client object.
 * \param srcPublicationId the id of the publication to read messages from. Value returned by
 * successful subscribe to publication calls.
 * \param destMessagesBuffer pointer to a destination buffer for read messages into. The caller MUST
 * ensure the buffer is at least destMessagesBufferMaxSize bytes in size.
 * \param destMessagesBufferMaxSize the number of bytes that the function is allowed to write to the
 * buffer. At most floor(destMessagesBufferMaxSize / messageSizeBytes) messages can be read.
 * \param outActualMessageCount pointer to variable that will contain the actual number of read
 * messages.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_readLatestAvailableMessages(
        ASDVGateway_Client* client, int32_t srcPublicationId, uint8_t* destMessagesBuffer,
        uint32_t destMessagesBufferMaxSize, uint32_t* outActualMessageCount,
        ASDVGateway_Status_t* outStatus);

/**
 * Publishes messages to a publication that was previously created using
 * 'ASDVGateway_Client_createPublication'. More precisely: writes message(s) to the Data Tunnel FMQ
 * of the publication with the specified publication id and notifies that the message(s) have been
 * written so that other applications subscribing to the publication get notified.
 *
 * \param client opaque pointer to a client object.
 * \param srcMessagesBuffer pointer to a source buffer for messages to write.
 * \param srcMessagesBufferSize the number of bytes in the source buffer for messages to write. Must
 * be a multiple of the message size in bytes. (srcMessagesBufferSize / messageCountBytes) messages
 * are written to the publication.
 * \param destPublicationId the id of the publication to write messages to. Value returned by
 * successful 'ASDVGateway_Client_createPublication' calls.
 * \param[out] outStatus null or pointer to a status structure where the status code and error
 * message will be filled in.
 * \return a success status code or the failure code in case of error. The error message can only be
 * retrieved using 'outStatus'.
 */
ASDVGateway_StatusCode_t ASDVGateway_Client_publishMessages(ASDVGateway_Client* client,
                                                            const uint8_t* srcMessagesBuffer,
                                                            uint32_t srcMessagesBufferSize,
                                                            int32_t destPublicationId,
                                                            ASDVGateway_Status_t* outStatus);

#ifdef __cplusplus
}  // extern "C"
#endif  // __cplusplus
