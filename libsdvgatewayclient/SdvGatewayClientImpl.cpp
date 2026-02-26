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

#define LOG_TAG "libsdvgatewayclient"

#include "SdvGatewayClientImpl.h"

#include "Conversion.h"
#include "ConversionMacros.h"
#include "TlsCert.h"
#include "libsdvgatewayclient.h"

#include <aidl/google/sdv/ca/ICertificateAuthority.h>
#include <aidl/google/sdv/data_tunnel/ClientDescriptor.h>
#include <aidl/google/sdv/data_tunnel/PublicationDescriptor.h>
#include <aidl/google/sdv/gateway/BnSdvGatewaySessionListener.h>
#include <aidl/google/sdv/gateway/ISdvGateway.h>
#include <aidl/google/sdv/gateway/ISdvGatewaySession.h>
#include <aidl/google/sdv/gateway/InitCommsParams.h>
#include <aidl/google/sdv/gateway/SdvGatewayStatusCode.h>
#include <aidl/google/sdv/rpc/IRpcAgent.h>
#include <aidl/google/sdv/service_discovery/common/AccessControl.h>
#include <aidl/google/sdv/service_discovery/common/RegistrationToken.h>
#include <aidl/google/sdv/service_discovery/common/metadata/ApplicationMetadata.h>
#include <aidl/google/sdv/service_discovery/discovery/BnServiceUnitFetchListener.h>
#include <android-base/logging.h>
#include <android-base/macros.h>
#include <android/binder_auto_utils.h>
#include <android/binder_manager.h>
#include <android/multinetwork.h>
#include <fmq/AidlMessageQueue.h>
#include <log/log.h>
#include <openssl/sha.h>

#include <inttypes.h>
#include <libsdv_dt_core.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>

namespace android::sdv::gateway::client {

namespace {
using aidl::android::hardware::common::fmq::MQDescriptor;
using aidl::google::sdv::authz::IAuthzService;
using aidl::google::sdv::ca::ICertificateAuthority;
using aidl::google::sdv::data_tunnel::ClientDescriptor;
using aidl::google::sdv::data_tunnel::PublicationDescriptor;
using aidl::google::sdv::gateway::BnSdvGatewaySessionListener;
using aidl::google::sdv::gateway::ISdvGateway;
using aidl::google::sdv::gateway::ISdvGatewaySession;
using aidl::google::sdv::gateway::ISdvGatewaySessionListener;
using aidl::google::sdv::gateway::RequestCertificateChainParams;
using aidl::google::sdv::gateway::RequestCertificateChainResult;
using aidl::google::sdv::gateway::RpcCredentialsConfigResult;
using aidl::google::sdv::gateway::SdvGatewayStatusCode;
using aidl::google::sdv::identity::ServiceFqin;
using aidl::google::sdv::identity::ServiceIdentity;
using aidl::google::sdv::identity::UnitIdentifier;
using aidl::google::sdv::service_discovery::common::AccessControl;
using aidl::google::sdv::service_discovery::common::RegistrationToken;
using aidl::google::sdv::service_discovery::common::UnitType;
using aidl::google::sdv::service_discovery::common::metadata::ApplicationMetadata;
using aidl::google::sdv::service_discovery::common::metadata::PublisherUnitMetadata;
using aidl::google::sdv::service_discovery::discovery::IServiceDiscoveryAgent;
using aidl::google::sdv::service_discovery::discovery::IServiceRegistrationAgent;
using aidl::google::sdv::service_discovery::discovery::IServiceUnitFetchListener;
using aidl::google::sdv::service_discovery::discovery::ServiceUnitDefinition;
using aidl::google::sdv::service_discovery::discovery::UnitNameParameters;
using android::sdv::dt::core::CommChannel;
using ndk::ScopedAStatus;
using ndk::SpAIBinder;

using AidlInitCommsParams = aidl::google::sdv::gateway::InitCommsParams;
using AidlSocketAddress = aidl::google::sdv::gateway::SocketAddress;
using AidlFindRpcServerByNameParams = aidl::google::sdv::gateway::FindRpcServerByNameParams;
using AidlFindRpcServerResult = aidl::google::sdv::gateway::FindRpcServerResult;
using AidlRegisterRpcServerParams = aidl::google::sdv::gateway::RegisterRpcServerParams;
using AidlSubscribeToPublicationByNameParams =
        aidl::google::sdv::gateway::SubscribeToPublicationByNameParams;
using AidlCreatePublicationParams = aidl::google::sdv::gateway::CreatePublicationParams;
using AidlMQ = AidlMessageQueue<int8_t, UnsynchronizedWrite>;
using IDataTunnelAgent = aidl::google::sdv::data_tunnel::IAgentService;

using TimePoint = std::chrono::time_point<std::chrono::steady_clock>;

void* GatewayClientToken_onCreate(void* args) {
    return args;
}
void GatewayClientToken_onDestroy(void* /*userData*/) {}
binder_status_t GatewayClientToken_onTransact(AIBinder*, transaction_code_t, const AParcel*,
                                              AParcel*) {
    return STATUS_UNKNOWN_ERROR;
}

const AIBinder_Class* kGatewayClientToken =
        AIBinder_Class_define("GatewayClientToken", GatewayClientToken_onCreate,
                              GatewayClientToken_onDestroy, GatewayClientToken_onTransact);

ASDVGateway_StatusCode_t waitForCertificateAuthority(
        std::shared_ptr<ICertificateAuthority>& outService, ASDVGateway_Status_t* outStatus) {
    std::string serviceName = ICertificateAuthority::descriptor;
    serviceName += "/default";
    if (!AServiceManager_isDeclared(serviceName.c_str())) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      serviceName + " not declared", outStatus);
    }
    SpAIBinder serviceBinder(AServiceManager_waitForService(serviceName.c_str()));
    auto service = ICertificateAuthority::fromBinder(serviceBinder);
    if (service == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_UNAVAILABLE,
                                      serviceName + "not available", outStatus);
    }
    outService = service;
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t waitForRpcAgent(
        std::shared_ptr<aidl::google::sdv::rpc::IRpcAgent>& outService,
        ASDVGateway_Status_t* outStatus) {
    using aidl::google::sdv::rpc::IRpcAgent;
    std::string serviceName = IRpcAgent::descriptor;
    serviceName += "/default";
    if (!AServiceManager_isDeclared(serviceName.c_str())) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      serviceName + " not declared", outStatus);
    }
    SpAIBinder serviceBinder(AServiceManager_waitForService(serviceName.c_str()));
    auto service = IRpcAgent::fromBinder(serviceBinder);
    if (service == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_UNAVAILABLE,
                                      serviceName + "not available", outStatus);
    }
    outService = service;
    return ASDVGateway_StatusCode_OK;
}

// TODO: b/399204157 - Move to shared library
std::array<uint8_t, 32> sha256(const uint8_t* inputBytes, size_t inputBytesCount) {
    std::array<uint8_t, SHA256_DIGEST_LENGTH> result;
    SHA256_CTX sha256;
    SHA256_Init(&sha256);
    SHA256_Update(&sha256, inputBytes, inputBytesCount);
    SHA256_Final(result.data(), &sha256);
    return result;
}

// TODO: b/399204157 - Move to shared library
std::string base32DnsSec(const std::array<uint8_t, 32>& input) {
    // The alphabet is the same as one used in Rust.
    // https://doc.servo.org/data_encoding/constant.BASE32_DNSSEC.html
    const std::string alphabet = "0123456789abcdefghijklmnopqrstuv";

    std::string result;
    int bitsLeft = 0;
    uint32_t buffer = 0;

    for (uint8_t c : input) {
        buffer = (buffer << 8) | static_cast<uint8_t>(c);
        bitsLeft += 8;

        while (bitsLeft >= 5) {
            int i = (buffer >> (bitsLeft - 5)) & 31;
            result += alphabet[i];
            bitsLeft -= 5;
        }
    }

    if (bitsLeft > 0) {
        int i = (buffer << (5 - bitsLeft)) & 31;
        result += alphabet[i];
    }

    return result;
}

// TODO: b/399204157 - Move to shared library
// Transform the FQIN for usage as a Subject Alternative Name.
std::string fqinAsDns(const ServiceFqin& fqin) {
    std::string serviceFqinStr = fqin.sdvVmName + ":" + fqin.sdvPackageName + "." +
            fqin.serviceBundleName + "/" + fqin.serviceInstanceName;
    auto digest =
            sha256(reinterpret_cast<const uint8_t*>(serviceFqinStr.data()), serviceFqinStr.size());
    return base32DnsSec(digest);
}

class ServiceUnitFetchListenerImpl :
      public aidl::google::sdv::service_discovery::discovery::BnServiceUnitFetchListener {
public:
    ServiceUnitFetchListenerImpl() {}

    ndk::ScopedAStatus onServiceUnitFound(
            const std::vector<ServiceUnitDefinition>& definitions) override {
        std::lock_guard<std::mutex> lock(mDefinitionsMutex);
        mDefinitions.insert(mDefinitions.end(), definitions.begin(), definitions.end());
        return ScopedAStatus::ok();
    }

    std::vector<ServiceUnitDefinition> getServiceUnitDefinitions() {
        std::lock_guard<std::mutex> lock(mDefinitionsMutex);
        return mDefinitions;
    }

private:
    std::vector<ServiceUnitDefinition> mDefinitions;
    std::mutex mDefinitionsMutex;
};

class SdvGatewaySessionListener : public BnSdvGatewaySessionListener {
public:
    SdvGatewaySessionListener(
            std::function<void(ISdvGatewaySessionListener::EventType eventType)> onEvent) :
          mOnEvent(onEvent) {}
    ~SdvGatewaySessionListener() = default;

    ScopedAStatus onEvent(ISdvGatewaySessionListener::EventType eventType) override {
        mOnEvent(eventType);
        return ScopedAStatus::ok();
    }

private:
    std::function<void(ISdvGatewaySessionListener::EventType eventType)> mOnEvent;
};

}  // namespace

enum class PublicationPurpose {
    Reader,
    Writer,
};

enum class SubscriptionChangeType {
    Unchanged,
    Enabled,
    Disabled,
};

class RegisteredServiceUnit {
public:
    static ASDVGateway_StatusCode_t registerServiceUnit(
            std::shared_ptr<IServiceRegistrationAgent> agent, const std::string& serviceUnitName,
            const UnitType& unitType, const PublisherUnitMetadata& metadata,
            const std::vector<uint8_t>& valueHolder,
            std::unique_ptr<RegisteredServiceUnit>* outUnit, ASDVGateway_Status_t* outStatus) {
        RegistrationToken token;
        ScopedAStatus status =
                agent->registerServiceUnit(serviceUnitName, unitType, AccessControl{},
                                           ApplicationMetadata{.typedMetadata =
                                                                       ApplicationMetadata::
                                                                               TypedMetadata{
                                                                                       metadata},
                                                               .valueHolder = valueHolder},
                                           &token);
        if (!status.isOk()) {
            return fillStatusIfFirstError(status, outStatus);
        }

        ALOGI("Registered service unit, name = %s", serviceUnitName.c_str());
        *outUnit = std::unique_ptr<RegisteredServiceUnit>(
                new RegisteredServiceUnit(agent, serviceUnitName, token));
        return ASDVGateway_StatusCode_OK;
    }

    ~RegisteredServiceUnit() {
        ScopedAStatus status = mAgent->unregisterServiceUnit(mName);
        if (!status.isOk()) {
            ALOGE("Failed to unregister service unit.");
        } else {
            ALOGI("Unregistered service unit, name = %s", mName.c_str());
        }
    }

    const RegistrationToken& registrationToken() const { return mRegistrationToken; }

private:
    RegisteredServiceUnit(std::shared_ptr<IServiceRegistrationAgent> agent, const std::string& name,
                          const RegistrationToken& token) :
          mAgent(agent), mName(name), mRegistrationToken(token) {}

    std::shared_ptr<IServiceRegistrationAgent> mAgent;
    std::string mName;
    RegistrationToken mRegistrationToken;
};

class RegisteredPublication {
public:
    static ASDVGateway_StatusCode_t registerPublication(
            std::shared_ptr<IDataTunnelAgent> agent,
            std::unique_ptr<RegisteredServiceUnit> serviceUnit, uint32_t messageSizeBytes,
            uint32_t messageCount, std::unique_ptr<RegisteredPublication>* outPublication,
            ASDVGateway_Status_t* outStatus) {
        std::unique_ptr<AidlMQ> mq = std::make_unique<AidlMQ>(messageSizeBytes * messageCount);
        PublicationDescriptor descriptor;
        ScopedAStatus status = agent->RegisterPublication(serviceUnit->registrationToken(),
                                                          mq->dupeDesc(), &descriptor);
        if (!status.isOk()) {
            return fillStatusIfFirstError(status, outStatus);
        }

        ALOGI("Registered publication, id = %d", descriptor.publication_id);
        *outPublication = std::unique_ptr<RegisteredPublication>(
                new RegisteredPublication(std::move(serviceUnit), std::move(mq),
                                          std::move(descriptor)));
        return ASDVGateway_StatusCode_OK;
    }

    const PublicationDescriptor& descriptor() const { return mDescriptor; }

    std::unique_ptr<AidlMQ> takeMq() { return std::move(mPublicationMq); }

private:
    RegisteredPublication(std::unique_ptr<RegisteredServiceUnit> serviceUnit,
                          std::unique_ptr<AidlMQ> mq, PublicationDescriptor descriptor) :
          mRegisteredServiceUnit(std::move(serviceUnit)),
          mPublicationMq(std::move(mq)),
          mDescriptor(std::move(descriptor)) {}

    std::unique_ptr<RegisteredServiceUnit> mRegisteredServiceUnit;
    std::unique_ptr<AidlMQ> mPublicationMq;

    PublicationDescriptor mDescriptor;
};

struct Publication {
    const int publicationId;
    const size_t messageSize;
    const size_t messageCount;
    const std::unique_ptr<AidlMQ> aidlMQ;
    /** Used internally to close (unsubscribe) or destroy the publication. */
    std::unique_ptr<RegisteredPublication> registeredPublication;
    std::shared_ptr<IDataTunnelAgent> dataTunnelAgent;
    /** Used internally to determine if reads or writes are allowed */
    const PublicationPurpose publicationPurpose;
    ASDVGateway_SubscriptionNotificationCallback subscriptionCallback;
    void* subscriptionCallbackUserData = nullptr;
    std::chrono::milliseconds subscriptionCallbackMinIntervalMs;
    std::mutex subscriptionCallbackMutex;
    /** Used to determine the next schedule point. Not thread safe: Is only accessed from the
     * notification thread: Not thread safe. */
    std::optional<TimePoint> nextScheduleTimePoint;

    Publication(std::unique_ptr<AidlMQ> aidlMQ, const PublicationDescriptor& publicationDescriptor,
                std::shared_ptr<IDataTunnelAgent> dataTunnelAgent,
                const PublicationPurpose publicationPurpose,
                ASDVGateway_SubscriptionNotificationCallback subscriptionCallback,
                void* subscriptionCallbackUserData, std::chrono::milliseconds minIntervalMs) :
          publicationId(publicationDescriptor.publication_id),
          messageSize(publicationDescriptor.message_size),
          messageCount(publicationDescriptor.message_count),
          aidlMQ(std::move(aidlMQ)),
          dataTunnelAgent(dataTunnelAgent),
          publicationPurpose(publicationPurpose),
          subscriptionCallback(subscriptionCallback),
          subscriptionCallbackUserData(subscriptionCallbackUserData),
          subscriptionCallbackMinIntervalMs(minIntervalMs) {}

    Publication(std::unique_ptr<RegisteredPublication> publication,
                std::shared_ptr<IDataTunnelAgent> dataTunnelAgent) :
          publicationId(publication->descriptor().publication_id),
          messageSize(publication->descriptor().message_size),
          messageCount(publication->descriptor().message_count),
          aidlMQ(publication->takeMq()),
          dataTunnelAgent(dataTunnelAgent),
          publicationPurpose(PublicationPurpose::Writer),
          subscriptionCallbackMinIntervalMs(std::chrono::milliseconds(0)) {
        registeredPublication = std::move(publication);
    }

    ~Publication() {
        // Unsubscribe or destroy publication before releasing any other resources (e.g. MQ).
        if (dataTunnelAgent == nullptr) {
            ALOGE("Failed to unsubscribe or destroy publication because dataTunnelAgent is null.");
            return;
        }
        if (registeredPublication != nullptr) {
            ScopedAStatus status = dataTunnelAgent->DestroyPublication(publicationId);
            if (!status.isOk()) {
                ALOGE("Failed to destroy publication.");
            } else {
                ALOGI("Destroyed publication %d.", publicationId);
            }
        } else {
            ScopedAStatus status = dataTunnelAgent->UnsubscribeFromPublication(publicationId);
            if (!status.isOk()) {
                ALOGE("Failed to destroy subscription %d.", publicationId);
            }
        }
    }

    bool skipFmqMessages(size_t skipCount) {
        AidlMessageQueue<int8_t, UnsynchronizedWrite>::MemTransaction mtx;
        bool result = aidlMQ->beginRead(skipCount, &mtx);
        if (result) {
            return aidlMQ->commitRead(skipCount);
        }
        return result;
    }

    void adjustFmqReadPointers(bool keepLastMessage) {
        size_t availableBytes = aidlMQ->availableToRead();
        if (availableBytes > messageSize * messageCount) {
            // Overflow, triggering a reset of the reading pointer
            skipFmqMessages(0);
            availableBytes = aidlMQ->availableToRead();
        }
        size_t messagesToSkip = availableBytes / messageSize;
        if (messagesToSkip > 0 && keepLastMessage) {
            // Keep the last message
            messagesToSkip--;
        }

        if (messagesToSkip > 0) {
            skipFmqMessages(messagesToSkip * messageSize);
        }
    }

    /// `destBuffer` must point to an allocated memory region containing messageCount
    ASDVGateway_StatusCode_t availableToRead(size_t& outAvailableToRead,
                                             ASDVGateway_Status_t* outStatus) {
        if (publicationPurpose != PublicationPurpose::Reader) {
            return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                          "Can only read from a subscription", outStatus);
        }
        outAvailableToRead = aidlMQ->availableToRead() / messageSize;
        return ASDVGateway_StatusCode_OK;
    }

    /// `destBuffer` must point to an allocated memory region containing messageCount
    ASDVGateway_StatusCode_t readAvailableToBuffer(bool onlyLatest, uint8_t* destBuffer,
                                                   uint32_t destMessagesBufferMaxSize,
                                                   size_t& outReadMessageCount,
                                                   ASDVGateway_Status_t* outStatus) {
        if (publicationPurpose != PublicationPurpose::Reader) {
            return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                          "Can only read from a subscription", outStatus);
        }
        const size_t desiredMessageCount = destMessagesBufferMaxSize / messageSize;
        if (desiredMessageCount == 0) {
            return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                          "Destination buffer size too small to fit one message",
                                          outStatus);
        }
        const size_t availableToReadBytes = aidlMQ->availableToRead();
        const size_t availableToReadMessageCount = availableToReadBytes / messageSize;
        const size_t actualMessageCount =
                std::min(desiredMessageCount, availableToReadMessageCount);
        if (actualMessageCount == 0) {
            return fillStatusIfFirstError(ASDVGateway_StatusCode_UNAVAILABLE,
                                          "no messages available for read", outStatus);
        }

        const size_t copyBytesCount = actualMessageCount * messageSize;
        const size_t totalReadBytesCount = onlyLatest ? availableToReadBytes : copyBytesCount;
        const size_t startBytesIdx =
                onlyLatest ? (availableToReadMessageCount - actualMessageCount) * messageSize : 0;
        // Using an explicit transaction instead of calling aidlMQ->read allows us to read starting
        // at a defined index. A non-zero index has the effect of skipping messages when reading.
        // The transaction size covers (skipped + read) messages in order to ensure that we're not
        // reading out of bounds.
        //
        // The following conditions should not be possible for the FMQ reads: data unavailable,
        // message too large, misaligned pointer (quant size is 1).
        AidlMessageQueue<int8_t, UnsynchronizedWrite>::MemTransaction mtx;
        if (!aidlMQ->beginRead(totalReadBytesCount, &mtx)) {
            // aidlMQ->beginRead may return false on:
            // 1. read / write pointer misaligned
            // 2. buffer overflow
            // 3. no enough buffer
            // 1. and 3. is not possible here, as we are using 1 as quant size, and we have checked
            // available buffer size above. Then the only cause should be buffer overflow here.
            return fillStatusIfFirstError(ASDVGateway_StatusCode_DATA_LOSS,
                                          "fmq beginRead failed - buffer overflow!", outStatus);
        }
        if (!mtx.copyFrom(reinterpret_cast<int8_t*>(destBuffer), startBytesIdx, copyBytesCount)) {
            // copyFrom will fail only when the invalid startBytesIdx / copyBytesCount are provided,
            // but both of them should be valid in this function as we have checked / calculated
            // them above.
            return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL, "fmq copyFrom failed",
                                          outStatus);
        }
        if (!aidlMQ->commitRead(totalReadBytesCount)) {
            // aidlMQ->commitRead may return false when overflow happens after beginRead.
            // In this case, dirty data might be read.
            return fillStatusIfFirstError(ASDVGateway_StatusCode_DATA_LOSS,
                                          "fmq commitRead failed - buffer overflow", outStatus);
        }

        outReadMessageCount = actualMessageCount;
        return ASDVGateway_StatusCode_OK;
    }

    /// `srcBuffer` must point to an allocated memory region containing `messageCount`
    ASDVGateway_StatusCode_t write(const uint8_t* srcBuffer, uint32_t srcBufferSize,
                                   size_t& outActualMessageCount,
                                   ASDVGateway_Status_t* outStatus = nullptr) {
        if (publicationPurpose != PublicationPurpose::Writer) {
            return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                          "Can only write to a publisher", outStatus);
        }

        const size_t srcMessageCount = srcBufferSize / messageSize;
        if (srcMessageCount == 0) {
            return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                          "src buffer too small for one message", outStatus);
        }
        if (srcBufferSize % messageSize != 0) {
            return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                          "src buffer must be a multiple of the message size in "
                                          "bytes",
                                          outStatus);
        }
        // TODO: b/375974507 - Is it even safe to write the entire FMQ buffer at a time? Verify if
        // this should be 1/2 of the message count.
        if (srcMessageCount > messageCount) {
            return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                          "cannot write more than the FMQ buffer at a time",
                                          outStatus);
        }

        // The following conditions should not be possible: waiting for readers (the asynchronous
        // write override old messages), message too large, misaligned pointer (quant size is 1).
        if (!aidlMQ->write(reinterpret_cast<const int8_t*>(srcBuffer), srcBufferSize)) {
            return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL, "fmq write failed",
                                          outStatus);
        }

        outActualMessageCount = srcMessageCount;
        return ASDVGateway_StatusCode_OK;
    }

    bool shouldTriggerSubscriptionInstantly() const {
        return subscriptionCallbackMinIntervalMs.count() == 0;
    }

    void triggerSubscriptionCallback(ASDVGateway_SubscriptionNotificationData_t* event) {
        ASDVGateway_SubscriptionNotificationCallback cachedSubscriptionCallback;
        void* cachedSubscriptionCallbackUserData;
        // Don't hold any locks while calling into user provided code.
        {
            std::lock_guard guard(subscriptionCallbackMutex);
            cachedSubscriptionCallback = subscriptionCallback;
            cachedSubscriptionCallbackUserData = subscriptionCallbackUserData;
        }
        if (cachedSubscriptionCallback != nullptr) {
            cachedSubscriptionCallback(event, cachedSubscriptionCallbackUserData);
        }
    }

    SubscriptionChangeType setSubscriptionCallback(
            ASDVGateway_SubscriptionNotificationCallback newSubscriptionCallback,
            void* newSubscriptionCallbackUserData) {
        SubscriptionChangeType changeType = SubscriptionChangeType::Unchanged;
        std::lock_guard guard(subscriptionCallbackMutex);
        if (subscriptionCallback == nullptr && newSubscriptionCallback != nullptr) {
            changeType = SubscriptionChangeType::Enabled;
        } else if (subscriptionCallback != nullptr && newSubscriptionCallback == nullptr) {
            changeType = SubscriptionChangeType::Disabled;
        }
        subscriptionCallback = newSubscriptionCallback;
        subscriptionCallbackUserData = newSubscriptionCallbackUserData;
        return changeType;
    }
};

class SdvGatewayClientImpl::PubSubManager {
public:
    PubSubManager(std::shared_ptr<IDataTunnelAgent> dataTunnelAgent) :
          mDataTunnelAgent(dataTunnelAgent) {}

    std::shared_ptr<Publication> find(int publicationId, PublicationPurpose publicationPurpose,
                                      ASDVGateway_Status_t* outStatus) {
        std::lock_guard guard(mPublicationsMutex);
        auto it = mPublications.find(publicationId);
        if (it == mPublications.end()) {
            fillStatusIfFirstError(ASDVGateway_StatusCode_NOT_FOUND, "Publication not found",
                                   outStatus);
            return nullptr;
        }
        if (it->second->publicationPurpose != publicationPurpose) {
            fillStatusIfFirstError(ASDVGateway_StatusCode_NOT_FOUND,
                                   "Publication has a wrong purpose", outStatus);
            return nullptr;
        }
        return it->second;
    }

    ASDVGateway_StatusCode_t removeAndCloseOrDestroy(int publicationId,
                                                     PublicationPurpose publicationPurpose,
                                                     ASDVGateway_Status_t* outStatus) {
        std::shared_ptr<Publication> publication = nullptr;
        {
            std::lock_guard guard(mPublicationsMutex);
            auto it = mPublications.find(publicationId);
            if (it == mPublications.end()) {
                fillStatusIfFirstError(ASDVGateway_StatusCode_NOT_FOUND, "Publication not found",
                                       outStatus);
                return ASDVGateway_StatusCode_NOT_FOUND;
            }
            if (it->second->publicationPurpose != publicationPurpose) {
                fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                       "Publication has a wrong purpose", outStatus);
                return ASDVGateway_StatusCode_INTERNAL;
            }
            publication = it->second;
            mPublications.erase(it);
        }

        return ASDVGateway_StatusCode_OK;
    }

    std::shared_ptr<Publication> createSubscriber(
            PublicationDescriptor publicationDescriptor,
            const ASDVGateway_Subscriber_Options_t* options,
            ASDVGateway_SubscriptionNotificationCallback subscriptionCallback,
            void* subscriptionCallbackUserData,
            ASDVGateway_PublicationMetadata_t* outPublicationMetadata,
            ASDVGateway_Status_t* outStatus) {
        if (outPublicationMetadata != nullptr) {
            outPublicationMetadata->publicationId = publicationDescriptor.publication_id;
            outPublicationMetadata->messageSizeBytes =
                    static_cast<uint32_t>(publicationDescriptor.message_size);
            outPublicationMetadata->messageCount =
                    static_cast<uint32_t>(publicationDescriptor.message_count);
        }

        const std::chrono::milliseconds minIntervalMs = (options == nullptr)
                ? std::chrono::milliseconds(0)
                : std::chrono::milliseconds(options->minIntervalMs);

        const auto publication =
                std::make_shared<Publication>(std::unique_ptr<AidlMQ>(
                                                      new AidlMQ(publicationDescriptor.mq_desc,
                                                                 false)),
                                              publicationDescriptor, mDataTunnelAgent,
                                              PublicationPurpose::Reader, subscriptionCallback,
                                              subscriptionCallbackUserData, minIntervalMs);
        if (publication->aidlMQ == nullptr) {
            fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL, "AidlMQ is null", outStatus);
            return nullptr;
        }
        const bool keepLastMessage = (options != nullptr) &&
                (options->flags & ASDVGATEWAY_SUBSCRIBER_OPTIONS_FLAG_FETCHLASTMESSAGE) != 0;
        publication->adjustFmqReadPointers(keepLastMessage);
        if (!publication->aidlMQ->isValid()) {
            fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL, "AidlMQ is invalid", outStatus);
            return nullptr;
        }

        // Hold the publication lock for as little time as possible
        {
            std::lock_guard guard(mPublicationsMutex);
            mPublications[publication->publicationId] = publication;
        }

        return publication;
    }

    std::shared_ptr<Publication> createCommPublisher(
            std::unique_ptr<RegisteredPublication> registedPublication,
            ASDVGateway_PublicationMetadata_t* outPublicationMetadata, ASDVGateway_Status_t*) {
        if (outPublicationMetadata != nullptr) {
            const auto& descriptor = registedPublication->descriptor();
            outPublicationMetadata->publicationId = descriptor.publication_id;
            outPublicationMetadata->messageSizeBytes =
                    static_cast<uint32_t>(descriptor.message_size);
            outPublicationMetadata->messageCount = static_cast<uint32_t>(descriptor.message_count);
        }

        std::shared_ptr<Publication> publication =
                std::make_shared<Publication>(std::move(registedPublication), mDataTunnelAgent);
        {
            std::lock_guard guard(mPublicationsMutex);
            mPublications[publication->publicationId] = publication;
        }

        return publication;
    }

    void shutdown() {
        std::lock_guard guard(mPublicationsMutex);
        mPublications.clear();
    }

private:
    std::shared_ptr<IDataTunnelAgent> mDataTunnelAgent;
    std::map<int, std::shared_ptr<Publication>> mPublications;
    std::mutex mPublicationsMutex;
};

class SdvGatewayClientImpl::NotificationClient {
public:
    struct NotificationData {
        // Map a publication id to the earliest time when they should be scheduled. Only used for
        // publications that have a minIntervalMs != 0.
        std::map<int, TimePoint> scheduledPublicationIds;
        std::optional<TimePoint> earliestScheduledTimePoint;

        std::set<int> dataAvailablePublicationIds;
        std::set<int> destroyedPublicationIds;
        bool isClientDisconnected = false;
        bool areRootCertsChanged = false;
        bool isRpcNetworkHandleChanged = false;
        bool shouldShutDown = false;

        bool shouldNotify() const {
            return !dataAvailablePublicationIds.empty() || !destroyedPublicationIds.empty() ||
                    isClientDisconnected || areRootCertsChanged || isRpcNetworkHandleChanged ||
                    shouldShutDown;
        }

        bool shouldNotifyOrCheckScheduled() const {
            return shouldNotify() || earliestScheduledTimePoint.has_value();
        }
    };
    using DtSubscriptionCallback = std::function<void(PubSubManager*, const NotificationData&)>;
    CommChannel* commChannel() { return mCommChannel.get(); }

    static std::unique_ptr<NotificationClient> createFromGatewaySession(
            const ServiceIdentity& ownServiceIdentity,
            std::shared_ptr<IDataTunnelAgent> dataTunnelAgent, PubSubManager* pubSubManager,
            DtSubscriptionCallback dtNotificationCallback, ASDVGateway_Status_t* outStatus) {
        ClientDescriptor clientDescriptor{};
        auto status = dataTunnelAgent->Connect(ownServiceIdentity.sid, &clientDescriptor);
        if (!status.isOk()) {
            fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL, status.getDescription(),
                                   outStatus);
            return nullptr;
        }
        if (clientDescriptor.comm_pipe_handle.fds.size() != 2) {
            fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL, "comm_pipe_handle.size() != 2",
                                   outStatus);
            return nullptr;
        }
        int readFd = clientDescriptor.comm_pipe_handle.fds[0].release();
        int writeFd = clientDescriptor.comm_pipe_handle.fds[1].release();
        auto instance = std::make_unique<NotificationClient>();
        auto commChannel = CommChannel::FromPipeFds(readFd, writeFd,
                                                    NotificationClient::onStaticDataTunnelMessage,
                                                    instance.get(), 0);
        if (!commChannel->IsConnected()) {
            fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                   "Comm channel is in a bad state", outStatus);
            return nullptr;
        }
        instance->init(std::move(commChannel), pubSubManager, dtNotificationCallback);
        return instance;
    }

    void notifyRootCertsChanged() {
        std::lock_guard guard(mNotificationMutex);
        mNotificationData.areRootCertsChanged = true;
        mNotificationWakeupCondition.notify_all();
    }

    void notifyShutDown() {
        std::lock_guard guard(mNotificationMutex);
        mNotificationData.shouldShutDown = true;
        mNotificationWakeupCondition.notify_all();
    }

    void notifyRpcNetworkHandleChanged() {
        std::lock_guard guard(mNotificationMutex);
        mNotificationData.isRpcNetworkHandleChanged = true;
        mNotificationWakeupCondition.notify_all();
    }

    ~NotificationClient() {
        if (mThread.joinable()) {
            mThread.join();
        }
    }

private:
    // Initialize the object instead of using a constructor to allow this to be passed to the
    // CommChannel callback.
    void init(std::unique_ptr<CommChannel> commChannel, PubSubManager* pubSubManager,
              DtSubscriptionCallback dtNotificationCallback) {
        mPubSubManager = pubSubManager;
        mCommChannel = std::move(commChannel);
        mDtSubscriptionCallback = std::move(dtNotificationCallback);
        mThread = std::thread([this]() { loopNotificationDispatcher(); });
    }

    void loopNotificationDispatcher() {
        ALOGI("loopNotificationDispatcher started");
        while (true) {
            // Wait for one of the conditions to be true:
            // * the DT pipe to the service has disconnected/is broken.
            // * the client should shut down.
            // * the set of deleted publications changed.
            // * the set of publications to instantly notify of data available changed.
            // * the set of publications to schedule data available notification changed.
            // Hold the lock for as little time as possible to allow the Comm Channel to enqueue new
            // notifications while calling the client controlled callback.
            NotificationData notificationData{};
            {
                std::unique_lock lk(mNotificationMutex);
                if (mNotificationData.earliestScheduledTimePoint.has_value()) {
                    const auto waitUntilTimePoint =
                            mNotificationData.earliestScheduledTimePoint.value();
                    mNotificationWakeupCondition
                            .wait_until(lk, waitUntilTimePoint, [this, &waitUntilTimePoint] {
                                return mNotificationData.shouldNotify() ||
                                        (mNotificationData.earliestScheduledTimePoint.has_value() &&
                                         mNotificationData.earliestScheduledTimePoint.value() <
                                                 waitUntilTimePoint);
                            });
                } else {
                    mNotificationWakeupCondition.wait(lk, [this] {
                        return mNotificationData.shouldNotifyOrCheckScheduled();
                    });
                }

                const TimePoint now = std::chrono::steady_clock::now();
                std::swap(mNotificationData, notificationData);

                for (auto [publicationId, scheduledAt] : notificationData.scheduledPublicationIds) {
                    if (scheduledAt > now) {
                        if (!mNotificationData.earliestScheduledTimePoint.has_value()) {
                            mNotificationData.earliestScheduledTimePoint = scheduledAt;
                        } else {
                            mNotificationData.earliestScheduledTimePoint =
                                    std::min(mNotificationData.earliestScheduledTimePoint.value(),
                                             scheduledAt);
                        }
                        mNotificationData.scheduledPublicationIds[publicationId] = scheduledAt;
                    } else {
                        notificationData.dataAvailablePublicationIds.insert(publicationId);
                    }
                }
            }

            // Data available notifications for subscriptions with minIntervalMs can cause no-op
            // notification data. They are important because they cause the timeout of the wait to
            // be re-evaluated even if no subscription callbacks are invoked.
            if (!notificationData.shouldNotify()) {
                continue;
            }

            if (mDtSubscriptionCallback) {
                mDtSubscriptionCallback(mPubSubManager, notificationData);
            }

            if (notificationData.shouldShutDown) {
                ALOGI("NotificationClient: Shutdown");
                break;
            }
        }
    }

    static void onStaticDataTunnelMessage(const CommChannel::Message& message, void* ptr, int32_t) {
        NotificationClient* commsClient = reinterpret_cast<NotificationClient*>(ptr);
        commsClient->onDataTunnelMessage(message);
    }

    void onDataTunnelMessage(const CommChannel::Message& message) {
        if (!message.IsValid()) {
            ALOGD("Received invalid message");
            return;
        }

        switch (message.type_) {
            case CommChannel::Message::DataAvailable: {
                const int publicationId = message.args_[0];
                auto publication =
                        mPubSubManager->find(publicationId, PublicationPurpose::Reader, nullptr);
                if (publication != nullptr) {
                    std::lock_guard guard(mNotificationMutex);
                    bool shouldWakeUp = true;
                    if (publication->shouldTriggerSubscriptionInstantly()) {
                        // Enqueue a publicationId that has data available for reading.
                        mNotificationData.dataAvailablePublicationIds.insert(publicationId);
                    } else {
                        // Publication uses minIntervalMs. After a notification is dispatched, the
                        // publication enters a notification blocking period.
                        auto& scheduledPublicationIds = mNotificationData.scheduledPublicationIds;
                        if (scheduledPublicationIds.find(publicationId) ==
                            scheduledPublicationIds.end()) {
                            // No notification is scheduled for this publication. Means that either
                            // no notification has been received yet or that a notification was
                            // scheduled and dispateched after the blocking period ended.
                            const auto now = std::chrono::steady_clock::now();
                            auto scheduledAt = now;
                            // nextScheduleTimePoint contains the value of the time when the
                            // blocking period ends. If it's in the past we already exited the
                            // blocking period and can instantly notify. If it's in the future we're
                            // still in the blocking period and schedule the notification at the end
                            // of the blocking period.
                            if (publication->nextScheduleTimePoint.has_value() &&
                                publication->nextScheduleTimePoint.value() > now) {
                                scheduledAt = publication->nextScheduleTimePoint.value();
                            }
                            publication->nextScheduleTimePoint =
                                    scheduledAt + publication->subscriptionCallbackMinIntervalMs;

                            scheduledPublicationIds[publicationId] = scheduledAt;
                            if (mNotificationData.earliestScheduledTimePoint.has_value()) {
                                if (mNotificationData.earliestScheduledTimePoint.value() <=
                                    scheduledAt) {
                                    // The notification thread is already scheduled to wake up
                                    // before this publication. Don't needlessly wake the thread up.
                                    shouldWakeUp = false;
                                } else {
                                    mNotificationData.earliestScheduledTimePoint = scheduledAt;
                                }
                            } else {
                                mNotificationData.earliestScheduledTimePoint = scheduledAt;
                            }
                        } else {
                            // The publication is in the minIntervalMs blocking period, Don't
                            // needlessly wake the thread up, it was already scheduled when the
                            // blocking period was first entered.
                            shouldWakeUp = false;
                        }
                    }
                    if (shouldWakeUp) {
                        mNotificationWakeupCondition.notify_all();
                    }
                }
            } break;
            case CommChannel::Message::Exception: {
                const int publicationId = message.args_[0];
                switch (message.args_[1]) {
                    case CommChannel::Message::Exception_TopicDestroyed: {
                        std::lock_guard guard(mNotificationMutex);
                        mNotificationData.destroyedPublicationIds.insert(publicationId);
                        mNotificationWakeupCondition.notify_all();
                    } break;
                    case CommChannel::Message::Exception_ClientDisconnected: {
                        std::lock_guard guard(mNotificationMutex);
                        mNotificationData.isClientDisconnected = true;
                        mNotificationWakeupCondition.notify_all();
                    } break;
                }
            } break;
            default:
                ALOGE("Received undefined message type %X [%d, %d, %d]!", message.type_,
                      message.args_[0], message.args_[1], message.args_[2]);
        }
    }

    std::unique_ptr<CommChannel> mCommChannel;

    std::thread mThread;
    PubSubManager* mPubSubManager = nullptr;
    DtSubscriptionCallback mDtSubscriptionCallback;

    std::condition_variable mNotificationWakeupCondition;
    NotificationData mNotificationData;
    std::mutex mNotificationMutex;
};

void SdvGatewayClientImpl::NativeGatewayConn::close() {
    if (pubSubManager != nullptr) {
        pubSubManager->shutdown();
    }
    if (notificationClient != nullptr) {
        notificationClient->notifyShutDown();
    }
    notificationClient.reset();
    pubSubManager.reset();
}

SdvGatewayClientImpl::SdvGatewayClientImpl() :
      mLinkToDeathToken(AIBinder_new(kGatewayClientToken, nullptr)),
      mAuthoritiesListener(ndk::SharedRefBase::make<AuthoritiesListenerImpl>(
              [this](const std::string& pem) { onAuthoritiesChanged(pem); })),
      mSessionListener(ndk::SharedRefBase::make<SdvGatewaySessionListener>(
              [this](ISdvGatewaySessionListener::EventType eventType) {
                  onSessionListenerEvent(eventType);
              })) {}

SdvGatewayClientImpl::~SdvGatewayClientImpl() {
    // Close the native connection to the SDV Gateway (notification pipes, FMQs for pup/sub)
    {
        std::lock_guard guard(mNativeGatewayConnMutex);
        mNativeGatewayConn.close();
    }
    // Close the session and release the session listener. This avoids a race condition that could
    // happen if the callback would be triggered while the destructor is active.
    {
        std::lock_guard guard(mSessionServiceMutex);
        if (mSessionService != nullptr) {
            const auto status = mSessionService->close();
            if (!status.isOk()) {
                ALOGE("ISdvGatewaySession::close failed: %d %s", status.getServiceSpecificError(),
                      status.getDescription().c_str());
            }
        }
        mSessionListener.reset();
        mSessionService.reset();
    }
}

void SdvGatewayClientImpl::setClientNotificationCallback(
        ASDVGateway_ClientNotificationCallback clientCallback, void* userData) {
    std::lock_guard guard(mClientCallbackMutex);
    mClientCallback = clientCallback;
    mClientCallbackUserData = userData;
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::createPubSubManagerAndNotificationClient(
        const ServiceIdentity& ownServiceIdentity,
        std::shared_ptr<IDataTunnelAgent> dataTunnelAgent,
        SdvGatewayClientImpl::NativeGatewayConn* outNativeGatewayConn,
        ASDVGateway_Status_t* outStatus) {
    NotificationClient::DtSubscriptionCallback callbackWrapper = [this](auto* pubSubManager,
                                                                        const NotificationClient::
                                                                                NotificationData&
                                                                                        data) {
        ASDVGateway_SubscriptionNotificationData_t event;
        if (!data.dataAvailablePublicationIds.empty()) {
            for (int32_t publicationId : data.dataAvailablePublicationIds) {
                // Not finding a publication is not an error in this context since the
                // publication can be removed after the notification is received, or a
                // notification can arrive before the "bind" subscriber call.
                auto publication =
                        pubSubManager->find(publicationId, PublicationPurpose::Reader, nullptr);
                if (publication == nullptr || publication->subscriptionCallback == nullptr) {
                    continue;
                }

                event.notificationType = ASDVGateway_SubscriptionNotificationType_DataAvailable;
                event.publication.publicationId = publicationId;
                event.publication.messageSizeBytes = publication->messageSize;
                event.publication.messageCount = publication->messageCount;
                publication->triggerSubscriptionCallback(&event);
            }
        }
        if (!data.destroyedPublicationIds.empty()) {
            for (int32_t publicationId : data.destroyedPublicationIds) {
                // Not finding a publication is not an error in this context since the
                // publication can be removed after the notification is received, or a
                // notification can arrive before the "bind" subscriber call.
                auto publication =
                        pubSubManager->find(publicationId, PublicationPurpose::Reader, nullptr);
                if (publication == nullptr || publication->subscriptionCallback == nullptr) {
                    continue;
                }

                event.notificationType =
                        ASDVGateway_SubscriptionNotificationType_PublicationDestroyed;
                event.publication.publicationId = publicationId;
                event.publication.messageSizeBytes = publication->messageSize;
                event.publication.messageCount = publication->messageCount;
                publication->triggerSubscriptionCallback(&event);
            }
        }
        if (data.isClientDisconnected || data.areRootCertsChanged ||
            data.isRpcNetworkHandleChanged) {
            ASDVGateway_ClientNotificationCallback clientCallback = nullptr;
            void* clientCallbackUserData = nullptr;
            // Hold the lock for as little time as possible and invoke the callback only
            // after it is released to avoid potential deadlocks.
            {
                std::lock_guard guard(mClientCallbackMutex);
                clientCallback = mClientCallback;
                clientCallbackUserData = mClientCallbackUserData;
            }
            if (clientCallback != nullptr) {
                if (data.areRootCertsChanged) {
                    clientCallback(ASDVGateway_ClientNotificationType_RootCertsChanged,
                                   clientCallbackUserData);
                }
                if (data.isClientDisconnected) {
                    clientCallback(ASDVGateway_ClientNotificationType_Disconnected,
                                   clientCallbackUserData);
                }
                if (data.isRpcNetworkHandleChanged) {
                    clientCallback(ASDVGateway_ClientNotificationType_RpcAvailabilityChanged,
                                   clientCallbackUserData);
                }
            }
        }
    };

    auto pubSubManager = std::make_unique<PubSubManager>(dataTunnelAgent);
    std::unique_ptr<NotificationClient> notificationClient =
            NotificationClient::createFromGatewaySession(ownServiceIdentity, dataTunnelAgent,
                                                         pubSubManager.get(),
                                                         std::move(callbackWrapper), outStatus);
    if (notificationClient == nullptr) {
        // TODO: b/375974507 - Ideally we should get the status code from createFromGatewaySession
        return ASDVGateway_StatusCode_INTERNAL;
    }

    outNativeGatewayConn->pubSubManager = std::move(pubSubManager);
    outNativeGatewayConn->notificationClient = std::move(notificationClient);
    return ASDVGateway_StatusCode_OK;
}

bool SdvGatewayClientImpl::isRpcNetworkHandleSetToProc() {
    return mRpcNetworkHandle.load().has_value();
}

bool SdvGatewayClientImpl::isProcessBoundToSdvRpcNetworkInterface() {
    std::optional<int64_t> sdvRpcNetworkHandle = mRpcNetworkHandle.load();
    if (!sdvRpcNetworkHandle.has_value()) {
        return false;
    }

    net_handle_t networkHandle = NETWORK_UNSPECIFIED;
    const int getProcNetworkResult = android_getprocnetwork(&networkHandle);
    return (getProcNetworkResult == 0) &&
            (static_cast<net_handle_t>(sdvRpcNetworkHandle.value()) == networkHandle);
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::bindProcessToSdvRpcNetworkInterface(
        ASDVGateway_Status_t* outStatus) {
    std::optional<int64_t> sdvRpcNetworkHandle = mRpcNetworkHandle.load();
    if (!sdvRpcNetworkHandle.has_value()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      "RPC network handle is not available", outStatus);
    }

    const net_handle_t networkHandle = static_cast<net_handle_t>(sdvRpcNetworkHandle.value());
    const int setProcNetworkResult = android_setprocnetwork(networkHandle);
    if (setProcNetworkResult != 0) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "android_setprocnetwork(" + std::to_string(networkHandle) +
                                              ") failed with error: " +
                                              std::to_string(setProcNetworkResult),
                                      outStatus);
    }
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::unbindProcessFromSdvRpcNetworkInterface(
        ASDVGateway_Status_t* outStatus) {
    const net_handle_t networkHandle = NETWORK_UNSPECIFIED;
    const int setProcNetworkResult = android_setprocnetwork(networkHandle);
    if (setProcNetworkResult != 0) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "android_setprocnetwork(" + std::to_string(networkHandle) +
                                              ") failed with error: " +
                                              std::to_string(setProcNetworkResult),
                                      outStatus);
    }
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::ensureRpcNetworkHandleSetToProc(
        ASDVGateway_Status_t* outStatus) {
    if (isRpcNetworkHandleSetToProc()) {
        return ASDVGateway_StatusCode_OK;
    }

    return fillStatusIfFirstError(ASDVGateway_StatusCode_UNAVAILABLE,
                                  "RPC network handle not yet available", outStatus);
}

void SdvGatewayClientImpl::onSessionListenerEvent(ISdvGatewaySessionListener::EventType eventType) {
    switch (eventType) {
        case ISdvGatewaySessionListener::EventType::RPC_NETWORK_HANDLE_CHANGED: {
            int64_t networkHandle = 0;
            const auto status = mSessionService->getRpcNetworkHandle(&networkHandle);
            if (!status.isOk()) {
                ALOGE("getRpcNetworkHandle failed");
                return;
            }

            int setProcNetworkResult =
                    android_setprocnetwork(static_cast<net_handle_t>(networkHandle));
            if (setProcNetworkResult == 0) {
                if (networkHandle != NETWORK_UNSPECIFIED) {
                    mRpcNetworkHandle.store(std::make_optional(networkHandle));
                    ALOGI("Bind process to RPC network handle: %" PRIx64 " post init",
                          networkHandle);
                } else {
                    mRpcNetworkHandle.store(std::nullopt);
                    ALOGI("Unbind process from RPC network handle: %" PRIx64 " post init",
                          networkHandle);
                }
                getNotificationClient()->notifyRpcNetworkHandleChanged();
            } else {
                ALOGE("android_setprocnetwork failed with return value %d", setProcNetworkResult);
            }
        } break;
        default:
            ALOGW("Unhandled ISdvGatewaySessionListener::EventType");
            break;
    }
}

void SdvGatewayClientImpl::onAuthoritiesChanged(const std::string& authoritiesListPem) {
    {
        std::lock_guard guard(mRpcCredentialsConfigMutex);
        if (mRpcCredentialsConfig.has_value()) {
            mRpcCredentialsConfig->rootCertsPem = authoritiesListPem;
        }
    }

    getNotificationClient()->notifyRootCertsChanged();
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::createRpcCredentials(
        std::optional<std::string> subjectAlternativeName, std::optional<std::string> vmName,
        ASDVGateway_RpcCredentials_t** outRpcCredentialsConfig, ASDVGateway_Status_t* outStatus) {
    if (mSessionService == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL, "ISdvGatewaySession is null",
                                      outStatus);
    }
    if (outRpcCredentialsConfig == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outRpcCredentialsConfig is null", outStatus);
    }

    RpcCredentialsConfig rpcCredentialsConfig;
    {
        std::lock_guard guard(mRpcCredentialsConfigMutex);
        if (!mRpcCredentialsConfig.has_value()) {
            return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                          "initComms has not been successfully called", outStatus);
        }
        rpcCredentialsConfig = mRpcCredentialsConfig.value();
    }

    ALOGI("createRpcCredentials rootCertsPem: %d", (int)rpcCredentialsConfig.rootCertsPem.size());

    if (rpcCredentialsConfig.useInsecureRpc) {
        *outRpcCredentialsConfig = nullptr;
        return ASDVGateway_StatusCode_OK;
    }

    auto memoryHolder = std::make_unique<RpcCredentialsWrapper>();
    {
        memoryHolder->clientConfig = rpcCredentialsConfig;
        if (subjectAlternativeName.has_value()) {
            memoryHolder->clientConfig.subjectAlternativeName = subjectAlternativeName.value();
        }
        if (vmName.has_value()) {
            memoryHolder->clientConfig.vmName = vmName.value();
        }

        ASDVGateway_RpcCredentials_t* cPtr = &(memoryHolder->pointers);
        cPtr->privateKeyPem = memoryHolder->clientConfig.privateKeyPem.c_str();
        cPtr->rootCertsPem = memoryHolder->clientConfig.rootCertsPem.c_str();
        cPtr->certChainPem = memoryHolder->clientConfig.certChainPem.c_str();
        cPtr->subjectAlternativeName = memoryHolder->clientConfig.subjectAlternativeName.c_str();
        cPtr->vmName = memoryHolder->clientConfig.vmName.c_str();

        std::lock_guard guard(mNativeGatewayConnMutex);
        mRpcCredentials[cPtr] = std::move(memoryHolder);
        *outRpcCredentialsConfig = cPtr;
    }

    return ASDVGateway_StatusCode_OK;
}

void SdvGatewayClientImpl::deleteRpcCredentialsConfig(
        ASDVGateway_RpcCredentials_t* rpcCredentials) {
    std::lock_guard guard(mNativeGatewayConnMutex);
    mRpcCredentials.erase(rpcCredentials);
}

SdvGatewayClientImpl::PubSubManager* SdvGatewayClientImpl::getPubSubManager() {
    std::lock_guard guard(mNativeGatewayConnMutex);
    return mNativeGatewayConn.pubSubManager.get();
}

SdvGatewayClientImpl::NotificationClient* SdvGatewayClientImpl::getNotificationClient() {
    std::lock_guard guard(mNativeGatewayConnMutex);
    return mNativeGatewayConn.notificationClient.get();
}

std::shared_ptr<IServiceDiscoveryAgent> SdvGatewayClientImpl::getServiceDiscoveryAgent() {
    std::lock_guard guard(mServiceDiscoveryAgentMutex);
    return mServiceDiscoveryAgent;
}

std::shared_ptr<IDataTunnelAgent> SdvGatewayClientImpl::getDataTunnelAgent() {
    std::lock_guard guard(mDataTunnelAgentMutex);
    return mDataTunnelAgent;
}

std::shared_ptr<IAuthzService> SdvGatewayClientImpl::getAuthzService() {
    std::lock_guard guard(mAuthzServiceMutex);
    return mAuthzService;
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::getOwnServiceFqin(
        ASDVGateway_ServiceFqin_t* outServiceFqin, ASDVGateway_Status_t* outStatus) {
    if (outServiceFqin == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outServiceFqin is null ", outStatus);
    }

    std::lock_guard guard(mOwnServiceIdentityMutex);
    if (!mOwnServiceIdentity.has_value()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      "No ServiceIdentity present. Client comms not initialized?",
                                      outStatus);
    }

    ASDVGateway_ServiceFqin_t serviceFqin;
    ASDVGateway_StatusCode_t fillStatus =
            fillServiceFqinFromAidl(mOwnServiceIdentity.value().name, &serviceFqin, outStatus);
    if (fillStatus != ASDVGateway_StatusCode_OK) {
        return fillStatus;
    }

    *outServiceFqin = serviceFqin;
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::getOwnServiceFqinAsString(
        uint32_t maxFqinAsStringSizeBytes, char* outFqinAsString, ASDVGateway_Status_t* outStatus) {
    if (outFqinAsString == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outFqinAsString is null ", outStatus);
    }

    std::lock_guard guard(mOwnServiceIdentityMutex);
    if (!mOwnServiceIdentity.has_value()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      "No ServiceIdentity present. Client comms not initialized?",
                                      outStatus);
    }
    const ServiceFqin& serviceFqin = mOwnServiceIdentity.value().name;
    std::string fqinStr = serviceFqin.sdvVmName + ":" + serviceFqin.sdvPackageName + "." +
            serviceFqin.serviceBundleName + "/" + serviceFqin.serviceInstanceName;
    if (maxFqinAsStringSizeBytes <= fqinStr.size()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "maxFqinAsStringSizeBytes is too small to fit the NUL "
                                      "terminated FQIN string",
                                      outStatus);
    }
    return copyStrToCStr(fqinStr, outFqinAsString, maxFqinAsStringSizeBytes, outStatus);
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::createServiceFqin(
        const char* serviceFqin, uint32_t serviceFqinSize,
        ASDVGateway_ServiceFqin_t* outServiceFqin, ASDVGateway_Status_t* outStatus) {
    if (serviceFqin == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceFqin is null ", outStatus);
    }

    if (outServiceFqin == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outServiceFqin is null ", outStatus);
    }

    ServiceFqin aidlServiceFqin;
    ASDVGateway_StatusCode_t statusCode =
            parseServiceFqinFromCStr(serviceFqin, serviceFqinSize, &aidlServiceFqin, outStatus);
    if (statusCode != ASDVGateway_StatusCode_OK) {
        return statusCode;
    }
    return fillServiceFqinFromAidl(aidlServiceFqin, outServiceFqin, outStatus);
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::initClient(
        std::shared_ptr<aidl::google::sdv::gateway::ISdvGatewaySession> sessionService,
        ASDVGateway_Status_t* outStatus) {
    if (sessionService == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "sessionService is null", outStatus);
    }

    std::lock_guard guard(mSessionServiceMutex);
    mSessionService = sessionService;
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::initComms(
        const ASDVGateway_InitCommsParams_t* initCommsParams, ASDVGateway_Status_t* outStatus) {
    if (initCommsParams == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "initCommsParams is null", outStatus);
    }

    AidlInitCommsParams params;
    ASDVGateway_StatusCode_t statusCode =
            fillAidlInitCommsParams(initCommsParams, &params, outStatus);
    if (statusCode != ASDVGateway_StatusCode_OK) {
        return statusCode;
    }

    // TODO: b/380041110 - Generate private/public key pair instead of using hardcoded value.
    params.identityKey.keyValue = std::array<uint8_t, 32>{42, 42, 42, 43, 43, 43, 1, 2, 3};
    params.linkToDeath = mLinkToDeathToken;

    if (mSessionService == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL, "ISdvGatewaySession is null",
                                      outStatus);
    }

    ScopedAStatus status = mSessionService->initComms(params);
    if (status.isOk()) {
        {
            std::lock_guard guard(mServiceDiscoveryAgentMutex);
            status = mSessionService->serviceDiscoveryAgent(&mServiceDiscoveryAgent);
            if (!status.isOk()) {
                return fillStatusIfFirstError(status, outStatus);
            }
            if (mServiceDiscoveryAgent == nullptr) {
                return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                              "IServiceDiscoveryAgent is null", outStatus);
            }
        }

        {
            std::lock_guard guard(mAuthzServiceMutex);
            status = mSessionService->authzService(&mAuthzService);
            if (!status.isOk()) {
                return fillStatusIfFirstError(status, outStatus);
            }
            if (mAuthzService == nullptr) {
                return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                              "IAuthzService is null", outStatus);
            }
        }

        ServiceIdentity serviceIdentity;
        {
            std::lock_guard guard(mOwnServiceIdentityMutex);
            status = mSessionService->ownServiceIdentity(&serviceIdentity);
            if (!status.isOk()) {
                return fillStatusIfFirstError(status, outStatus);
            }

            mOwnServiceIdentity = std::make_optional(serviceIdentity);
        }

        std::shared_ptr<IDataTunnelAgent> dataTunnelAgent;
        {
            std::lock_guard guard(mDataTunnelAgentMutex);
            status = mSessionService->dataTunnelAgent(&dataTunnelAgent);
            if (!status.isOk()) {
                return fillStatusIfFirstError(status, outStatus);
            }
            if (dataTunnelAgent == nullptr) {
                return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                              "data_tunnel::IAgentService is null", outStatus);
            }
            mDataTunnelAgent = dataTunnelAgent;
        }

        {
            std::lock_guard guard(mNativeGatewayConnMutex);
            ASDVGateway_StatusCode_t dtStatus =
                    createPubSubManagerAndNotificationClient(serviceIdentity, dataTunnelAgent,
                                                             &mNativeGatewayConn, outStatus);
            if (dtStatus != ASDVGateway_StatusCode_OK) {
                return dtStatus;
            }
        }

        {
            std::lock_guard guard(mServiceRegistrationAgentMutex);
            status = mSessionService->serviceRegistrationAgent(&mServiceRegistrationAgent);
            if (!status.isOk()) {
                return fillStatusIfFirstError(status, outStatus);
            }
            if (mServiceRegistrationAgent == nullptr) {
                return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                              "IServiceRegistrationAgent is null", outStatus);
            }
        }
    } else {
        {
            std::lock_guard guard(mOwnServiceIdentityMutex);
            mOwnServiceIdentity.reset();
        }

        {
            std::lock_guard guard(mNativeGatewayConnMutex);
            mNativeGatewayConn.close();
            return fillStatusIfFirstError(status, outStatus);
        }
    }

    RpcCredentialsConfigResult rpcCredentialsConfigResult;
    status = mSessionService->rpcCredentialsConfig(&rpcCredentialsConfigResult);
    if (!status.isOk()) {
        return fillStatusIfFirstError(status, outStatus);
    }

    {
        std::lock_guard guard(mRpcCredentialsConfigMutex);
        mRpcCredentialsConfig = std::make_optional<RpcCredentialsConfig>();
        mRpcCredentialsConfig->useInsecureRpc = rpcCredentialsConfigResult.useInsecureRpc;
        mRpcCredentialsConfig->subjectAlternativeName =
                rpcCredentialsConfigResult.subjectAlternativeName;
    }

    // Attempt to retrieve the RPC network handle and set it for the current process. Set a listener
    // if the handle is not yet available.
    {
        int64_t networkHandle = 0;
        status = mSessionService->getRpcNetworkHandle(&networkHandle);
        if (!status.isOk()) {
            mRpcNetworkHandle.store(std::nullopt);
            ALOGI("RPC network handle not yet available");
        } else {
            int setProcNetworkResult =
                    android_setprocnetwork(static_cast<net_handle_t>(networkHandle));
            if (setProcNetworkResult != 0) {
                return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                              "Failed to android_setprocnetwork to " +
                                                      std::to_string(networkHandle) +
                                                      " with error: " +
                                                      std::to_string(setProcNetworkResult),
                                              outStatus);
            }
            mRpcNetworkHandle.store(std::make_optional(networkHandle));
            ALOGI("Bind process to RPC network handle: %" PRId64 " during init", networkHandle);
        }

        // Set the session listener to receive notifications for client state changes. The listener
        // is not triggered for the current state.
        status = mSessionService->setListener(mSessionListener);
        if (!status.isOk()) {
            return fillStatusIfFirstError(status, outStatus);
        }
    }

    if (rpcCredentialsConfigResult.useInsecureRpc) {
        return ASDVGateway_StatusCode_OK;
    }

    status = mSessionService->setAuthoritiesListener(mAuthoritiesListener);
    if (!status.isOk()) {
        return fillStatusIfFirstError(status, outStatus);
    }
    if (!mAuthoritiesListener->waitForFirstNotificationOrTimeout()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "AuthoritiesListener callback timeout", outStatus);
    }

    PrivKeyAndTlsCertRequest privKeyAndTlsCertRequest;
    ASDVGateway_StatusCode_t cryptoStatus =
            generatePrivKeyAndTlsCertRequest(rpcCredentialsConfigResult.subjectAlternativeName,
                                             &privKeyAndTlsCertRequest, outStatus);
    if (cryptoStatus != ASDVGateway_StatusCode_OK) {
        return cryptoStatus;
    }

    // TODO: b/379274496 - Call SDV Gateway service instead of service discovery directly.
    std::shared_ptr<ICertificateAuthority> certificateAuthorityService;
    cryptoStatus = waitForCertificateAuthority(certificateAuthorityService, outStatus);
    if (cryptoStatus != ASDVGateway_StatusCode_OK) {
        return cryptoStatus;
    }

    std::string certificateChainPem;
    status = certificateAuthorityService
                     ->requestCertification(privKeyAndTlsCertRequest.certRequestPem,
                                            &certificateChainPem);
    if (!status.isOk()) {
        return fillStatusIfFirstError(status, outStatus);
    } else {
        std::lock_guard guard(mRpcCredentialsConfigMutex);
        mRpcCredentialsConfig->privateKeyPem = privKeyAndTlsCertRequest.privateKeyPem;
        mRpcCredentialsConfig->certChainPem = certificateChainPem;
    }
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::findRpcServerByName(
        const ASDVGateway_FindRpcServerByNameParams_t* findRpcServerByNameParams,
        ASDVGateway_SocketAddress_t* outSocketAddress,
        ASDVGateway_RpcCredentials_t** outRpcCredentials, ASDVGateway_Status_t* outStatus) {
    if (findRpcServerByNameParams == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "findRpcServerByNameParams is null", outStatus);
    }
    if (outSocketAddress == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outSocketAddress is null", outStatus);
    }
    if (mSessionService == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL, "ISdvGatewaySession is null",
                                      outStatus);
    }
    ASDVGateway_StatusCode_t statusCode = ensureRpcNetworkHandleSetToProc(outStatus);
    if (statusCode != ASDVGateway_StatusCode_OK) {
        return statusCode;
    }

    AidlFindRpcServerByNameParams params;
    statusCode = fillAidlFindRpcServerByNameParams(findRpcServerByNameParams, &params, outStatus);
    if (statusCode != ASDVGateway_StatusCode_OK) {
        return statusCode;
    }

    AidlFindRpcServerResult result;
    ScopedAStatus status = mSessionService->findRpcServerByName(params, &result);
    if (!status.isOk()) {
        return fillStatusIfFirstError(status, outStatus);
    }

    const AidlSocketAddress& socketAddress = result.socketAddress;
    socketAddress.host.copy(outSocketAddress->host, arraysize(outSocketAddress->host));
    outSocketAddress->port = socketAddress.port;

    return createRpcCredentials(std::make_optional(result.subjectAlternativeName), result.vmName,
                                outRpcCredentials, outStatus);
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::findRpcServerByNameWithFd(
        const ASDVGateway_FindRpcServerByNameParams_t* findRpcServerByNameParams,
        int32_t* outSocketFileDescriptor, ASDVGateway_RpcCredentials_t** outRpcCredentials,
        ASDVGateway_Status_t* outStatus) {
    if (findRpcServerByNameParams == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "findRpcServerByNameParams is null", outStatus);
    }
    if (outSocketFileDescriptor == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outSocketFileDescriptor is null", outStatus);
    }
    if (mSessionService == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL, "ISdvGatewaySession is null",
                                      outStatus);
    }
    ASDVGateway_StatusCode_t statusCode = ensureRpcNetworkHandleSetToProc(outStatus);
    if (statusCode != ASDVGateway_StatusCode_OK) {
        return statusCode;
    }

    AidlFindRpcServerByNameParams params;
    statusCode = fillAidlFindRpcServerByNameParams(findRpcServerByNameParams, &params, outStatus);
    if (statusCode != ASDVGateway_StatusCode_OK) {
        return statusCode;
    }

    auto unitNameParameters = aidl::google::sdv::service_discovery::discovery::UnitNameParameters{
            .sdvVmName = std::nullopt,
            .sdvPackageName = params.packageName,
            .serviceBundleName = params.serviceBundleName,
            .unitName = params.serviceUnitName,
    };
    std::vector<aidl::google::sdv::service_discovery::discovery::ServiceUnitDefinition>
            serviceUnitDefinitions;
    ScopedAStatus status = mServiceDiscoveryAgent->listServiceUnitsByName(unitNameParameters,
                                                                          &serviceUnitDefinitions);
    if (!status.isOk()) {
        return fillStatusIfFirstError(status, outStatus);
    }

    if (serviceUnitDefinitions.size() != 1) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "serviceUnitDefinitions.size != 1", outStatus);
    }
    auto sid = serviceUnitDefinitions[0].identity.sid;
    std::string subjectAlternativeName = fqinAsDns(serviceUnitDefinitions[0].identity.name);
    std::string vmName = serviceUnitDefinitions[0].identity.name.sdvVmName;

    std::shared_ptr<aidl::google::sdv::rpc::IRpcAgent> rpcAgent;
    statusCode = waitForRpcAgent(rpcAgent, outStatus);
    if (statusCode != ASDVGateway_StatusCode_OK) {
        return statusCode;
    }
    if (rpcAgent == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL, "rpcAgent is null",
                                      outStatus);
    }

    ::ndk::ScopedFileDescriptor socketFileDescriptor;
    status = rpcAgent->getFdConnection(sid, params.serviceUnitName, &socketFileDescriptor);
    if (!status.isOk()) {
        return fillStatusIfFirstError(status, outStatus);
    }

    *outSocketFileDescriptor = socketFileDescriptor.release();
    return createRpcCredentials(std::make_optional(subjectAlternativeName), vmName,
                                outRpcCredentials, outStatus);
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::rpcCredentialsForRegisteringServer(
        ASDVGateway_RpcCredentials_t** outRpcCredentials, ASDVGateway_Status_t* outStatus) {
    return createRpcCredentials(std::nullopt, std::nullopt, outRpcCredentials, outStatus);
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::registerRpcServer(
        const ASDVGateway_RegisterRpcServerParams_t* registerRpcServerParams,
        ASDVGateway_Status_t* outStatus) {
    if (registerRpcServerParams == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "registerRpcServerParams is null", outStatus);
    }
    ASDVGateway_StatusCode_t statusCode = ensureRpcNetworkHandleSetToProc(outStatus);
    if (statusCode != ASDVGateway_StatusCode_OK) {
        return statusCode;
    }

    AidlRegisterRpcServerParams params;
    statusCode = fillAidlRegisterRpcServerParams(registerRpcServerParams, &params, outStatus);
    if (statusCode != ASDVGateway_StatusCode_OK) {
        return statusCode;
    }
    if (mSessionService == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL, "ISdvGatewaySession is null",
                                      outStatus);
    }
    ScopedAStatus status = mSessionService->registerRpcServer(params);
    return fillStatusIfFirstError(status, outStatus);
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::registerRpcServerWithFd(
        const ASDVGateway_RegisterRpcServerParams_t* registerRpcServerParams,
        int32_t* outFileDescriptor, ASDVGateway_Status_t* outStatus) {
    if (registerRpcServerParams == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "registerRpcServerParams is null", outStatus);
    }
    if (outFileDescriptor == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outFileDescriptor is null", outStatus);
    }

    AidlRegisterRpcServerParams params;
    ASDVGateway_StatusCode_t statusCode =
            fillAidlRegisterRpcServerParams(registerRpcServerParams, &params, outStatus);
    if (statusCode != ASDVGateway_StatusCode_OK) {
        return statusCode;
    }
    if (mSessionService == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL, "ISdvGatewaySession is null",
                                      outStatus);
    }

    std::shared_ptr<IServiceRegistrationAgent> serviceRegistrationAgent;
    {
        std::lock_guard guard(mServiceRegistrationAgentMutex);
        serviceRegistrationAgent = mServiceRegistrationAgent;
        if (serviceRegistrationAgent == nullptr) {
            return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                          "serviceRegistrationAgent is null", outStatus);
        }
    }

    std::shared_ptr<aidl::google::sdv::rpc::IRpcAgent> rpcAgent;
    statusCode = waitForRpcAgent(rpcAgent, outStatus);
    if (statusCode != ASDVGateway_StatusCode_OK) {
        return statusCode;
    }

    std::vector<uint8_t> clonedValueHolder(params.serverUnitMetadata.valueHolder.begin(),
                                           params.serverUnitMetadata.valueHolder.end());
    ApplicationMetadata
            appMetadata(ApplicationMetadata::
                                TypedMetadata{aidl::google::sdv::service_discovery::common::
                                                      metadata::ServerUnitMetadata{
                                                              params.serverUnitMetadata.version}},
                        clonedValueHolder);

    RegistrationToken registrationToken;
    const auto serviceMgrResult =
            serviceRegistrationAgent
                    ->registerServiceUnit(params.serviceUnitName,
                                          UnitType{
                                                  .sdvPackageName = params.unitType.sdvPackageName,
                                                  .serviceBundleName =
                                                          params.unitType.serviceBundleName,
                                                  .typeName = params.unitType.typeName,
                                          },
                                          AccessControl{}, appMetadata, &registrationToken);

    if (!serviceMgrResult.isOk()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Service Discovery Registration Agent failed to register "
                                      "service",
                                      outStatus);
    }
    // Register listening port of server with RpcAgent.
    ::ndk::ScopedFileDescriptor fileDescriptor;
    const auto status = rpcAgent->registerServer(registrationToken, &fileDescriptor);
    if (!status.isOk()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "RpcAgent.registerServer failed", outStatus);
    }

    *outFileDescriptor = fileDescriptor.release();
    return fillStatusIfFirstError(status, outStatus);
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::unregisterRpcServer(
        const ASDVGateway_UnregisterRpcServerParams* params, ASDVGateway_Status_t* outStatus) {
    if (params == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT, "params is null",
                                      outStatus);
    }

    std::string serviceName;
    if (!copyCStrToStr(params->serviceUnitName, sizeof(params->serviceUnitName), serviceName)) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceUnitName exceeds max allowed size", outStatus);
    }

    if (serviceName.size() == 0) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceUnitName is empty", outStatus);
    }
    ScopedAStatus status = mSessionService->unregisterRpcServer(serviceName);
    return fillStatusIfFirstError(status, outStatus);
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::verifyRpcClientAuthorization(
        const char* clientSubjectAlternativeName, uint32_t clientSubjectAlternativeNameSize,
        const char* clientFqinHeader, uint32_t clientFqinHeaderSize, const char* serviceUnitName,
        uint32_t serviceUnitNameSize, ASDVGateway_Status_t* outStatus) {
    bool shouldCheckClientSubjectAlternativeName = false;
    {
        std::lock_guard guard(mRpcCredentialsConfigMutex);
        if (!mRpcCredentialsConfig.has_value()) {
            return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                          "initComms has not been successfully called", outStatus);
        }
        shouldCheckClientSubjectAlternativeName = !mRpcCredentialsConfig->useInsecureRpc;
    }
    if (shouldCheckClientSubjectAlternativeName) {
        if (clientSubjectAlternativeName == nullptr) {
            return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                          "clientSubjectAlternativeName is null", outStatus);
        }
        if (clientSubjectAlternativeNameSize == 0) {
            return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                          "clientSubjectAlternativeNameSize is zero", outStatus);
        }
    } else {
        if (clientSubjectAlternativeNameSize != 0) {
            return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                          "clientSubjectAlternativeNameSize must be zero when "
                                          "insecure credentials are used",
                                          outStatus);
        }
    }
    if (clientFqinHeader == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "clientFqinHeader is null", outStatus);
    }
    if (clientFqinHeaderSize == 0 ||
        clientFqinHeaderSize >= ASDVGATEWAY_SERVICE_FQIN_NAME_MAX_SIZE_BYTES_INCLUDING_NUL) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "clientFqinHeaderSize is zero or more than max size allowed",
                                      outStatus);
    }
    if (serviceUnitName == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceUnitName is null", outStatus);
    }
    if (serviceUnitNameSize == 0 ||
        serviceUnitNameSize >= ASDVGATEWAY_UNIT_NAME_MAX_SIZE_BYTES_INCLUDING_NUL) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "serviceUnitNameSize is zero or more than max size allowed",
                                      outStatus);
    }

    ServiceFqin clientServiceFqin;
    ASDVGateway_StatusCode_t statusCode =
            parseServiceFqinFromCStr(clientFqinHeader, clientFqinHeaderSize, &clientServiceFqin,
                                     outStatus);
    if (statusCode != ASDVGateway_StatusCode_OK) {
        return statusCode;
    }

    ServiceFqin ownServiceFqin;
    {
        std::lock_guard guard(mOwnServiceIdentityMutex);
        if (!mOwnServiceIdentity.has_value()) {
            return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                          "No ServiceIdentity present. Client comms not "
                                          "initialized?",
                                          outStatus);
        }
        ownServiceFqin = mOwnServiceIdentity.value().name;
    }

    if (shouldCheckClientSubjectAlternativeName) {
        std::string sanFromFqinHeader = fqinAsDns(clientServiceFqin);
        if ((sanFromFqinHeader.size() != clientSubjectAlternativeNameSize) ||
            (sanFromFqinHeader !=
             std::string(clientSubjectAlternativeName, clientSubjectAlternativeNameSize))) {
            return fillStatusIfFirstError(ASDVGateway_StatusCode_PERMISSION_DENIED,
                                          "hashed FQIN and SAN do not match", outStatus);
        }
    }

    std::lock_guard guard(mAuthzServiceMutex);
    if (mAuthzService == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      "IAuthzService is null. Client comms not initialized?",
                                      outStatus);
    }
    bool isAuthorized = false;
    ScopedAStatus status =
            mAuthzService->isAuthorized(clientServiceFqin, ownServiceFqin,
                                        std::string(serviceUnitName, serviceUnitNameSize),
                                        &isAuthorized);
    if (!status.isOk()) {
        return fillStatusIfFirstError(status, outStatus);
    }
    if (!isAuthorized) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_PERMISSION_DENIED, "Not authorized",
                                      outStatus);
    }
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::subscribeToPublicationByName(
        const ASDVGateway_SubscribeToPublicationByNameParams_t* subscribeToPublicationByNameParams,
        const ASDVGateway_Subscriber_Options_t* options,
        ASDVGateway_SubscriptionNotificationCallback notificationCallback,
        void* notificationCallbackUserData,
        ASDVGateway_PublicationMetadata_t* outPublicationMetadata,
        ASDVGateway_Status_t* outStatus) {
    if (subscribeToPublicationByNameParams == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "subscribeToPublicationByNameParams is null", outStatus);
    }
    if (outPublicationMetadata == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outPublicationMetadata is null", outStatus);
    }

    AidlSubscribeToPublicationByNameParams params;
    ASDVGateway_StatusCode_t statusCode =
            fillAidlSubscribeToPublicationByNameParams(subscribeToPublicationByNameParams, &params,
                                                       outStatus);
    if (statusCode != ASDVGateway_StatusCode_OK) {
        return statusCode;
    }

    auto listener = ndk::SharedRefBase::make<ServiceUnitFetchListenerImpl>();
    {
        std::lock_guard guard(mServiceDiscoveryAgentMutex);
        if (mServiceDiscoveryAgent == nullptr) {
            return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                          "serviceDiscoveryAgent is null", outStatus);
        }
        auto fetchStatus = mServiceDiscoveryAgent->fetchServiceUnitsByName(
                UnitNameParameters{
                        .sdvVmName = params.sdvVmName.empty()
                                ? std::nullopt
                                : std::make_optional(params.sdvVmName),
                        .sdvPackageName = params.sdvPackageName,
                        .serviceBundleName = params.serviceBundleName,
                        .unitName = params.serviceUnitName,
                },
                listener);
        if (!fetchStatus.isOk()) {
            return fillStatusIfFirstError(fetchStatus, outStatus);
        }
    }

    const auto serviceUnitDefinitions = listener->getServiceUnitDefinitions();

    if (serviceUnitDefinitions.empty()) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_NOT_FOUND,
                                      "No services found for " + params.serviceUnitName, outStatus);
    }
    if (serviceUnitDefinitions.size() > 1) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_NOT_FOUND,
                                      "Multiple services found for " + params.serviceUnitName,
                                      outStatus);
    }
    auto& serviceUnitDefinition = serviceUnitDefinitions[0];

    std::shared_ptr<IDataTunnelAgent> dataTunnelAgent = getDataTunnelAgent();
    if (dataTunnelAgent == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "dataTunnelAgent is null", outStatus);
    }

    PublicationDescriptor publication;
    ScopedAStatus status = dataTunnelAgent->SubscribeToPublication(
            UnitIdentifier{
                    .service_identity = serviceUnitDefinition.identity,
                    .unit_name = params.serviceUnitName,
            },
            &publication);
    if (!status.isOk()) {
        return fillStatusIfFirstError(status, outStatus);
    }

    int32_t publicationId = 0;
    auto pubSubManager = getPubSubManager();
    if (pubSubManager == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      "Client comms not initialized", outStatus);
    }
    auto subscription =
            pubSubManager->createSubscriber(std::move(publication), options, notificationCallback,
                                            notificationCallbackUserData, outPublicationMetadata,
                                            outStatus);
    if (subscription != nullptr) {
        publicationId = subscription->publicationId;

        // Notifications from DT Agent are disabled by default. Enable them if a callback is set.
        const bool enableNotifications = (notificationCallback != nullptr);
        if (enableNotifications) {
            getNotificationClient()->commChannel()->SendMessage(
                    CommChannel::Message::SetNotificationStateMessage(publicationId, true));
        }
    }
    outPublicationMetadata->publicationId = publicationId;
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::setNotificationCallbackForPublicationId(
        const int32_t publicationId,
        ASDVGateway_SubscriptionNotificationCallback notificationCallback,
        void* notificationCallbackUserData, ASDVGateway_Status_t* outStatus) {
    auto pubSubManager = getPubSubManager();
    if (pubSubManager == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      "Client comms not initialized", outStatus);
    }
    auto subscription = pubSubManager->find(publicationId, PublicationPurpose::Reader, outStatus);
    if (subscription == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_NOT_FOUND,
                                      "Setting callback to non-existent publicationId: " +
                                              std::to_string(publicationId),
                                      outStatus);
    }
    SubscriptionChangeType subscriptionChangeType =
            subscription->setSubscriptionCallback(notificationCallback,
                                                  notificationCallbackUserData);
    switch (subscriptionChangeType) {
        case SubscriptionChangeType::Enabled:
            getNotificationClient()->commChannel()->SendMessage(
                    CommChannel::Message::SetNotificationStateMessage(publicationId, true));
            break;
        case SubscriptionChangeType::Disabled:
            getNotificationClient()->commChannel()->SendMessage(
                    CommChannel::Message::SetNotificationStateMessage(publicationId, false));
            break;
        default:
            // The DT Agent has the correct notification state. Nothing to do.
            break;
    }
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::unsubscribeFromPublication(
        int32_t publicationId, ASDVGateway_Status_t* outStatus) {
    auto pubSubManager = getPubSubManager();
    if (pubSubManager == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      "Client comms not initialized", outStatus);
    }
    return pubSubManager->removeAndCloseOrDestroy(publicationId, PublicationPurpose::Reader,
                                                  outStatus);
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::createPublicationV2(
        const ASDVGateway_CreatePublicationParamsV2_t* params,
        ASDVGateway_PublicationMetadata_t* outPublicationMetadata,
        ASDVGateway_Status_t* outStatus) {
    if (params == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "createPublicationParams is null", outStatus);
    }
    if (outPublicationMetadata == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outPublicationMetadata is null", outStatus);
    }

    std::unique_ptr<RegisteredServiceUnit> serviceUnit;
    std::shared_ptr<IServiceRegistrationAgent> serviceRegistrationAgent;
    {
        std::lock_guard guard(mServiceRegistrationAgentMutex);
        serviceRegistrationAgent = mServiceRegistrationAgent;
        if (serviceRegistrationAgent == nullptr) {
            return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                          "serviceRegistrationAgent is null", outStatus);
        }
    }

    UnitType unitType;
    ASDVGateway_StatusCode_t status = fillAidlUnitType(&params->unitType, &unitType, outStatus);
    if (status != ASDVGateway_StatusCode_OK) {
        return status;
    }
    status = RegisteredServiceUnit::
            registerServiceUnit(serviceRegistrationAgent, params->serviceUnitName, unitType,
                                PublisherUnitMetadata{
                                        .version = static_cast<int32_t>(
                                                params->publisherUnitMetadata.version),
                                        .message_size = static_cast<int32_t>(
                                                params->publisherUnitMetadata.messageSizeBytes),
                                        .message_count = static_cast<int32_t>(
                                                params->publisherUnitMetadata.messageCount),
                                        .topic_name = params->publisherUnitMetadata.topicName,
                                },
                                std::vector<uint8_t>(params->applicationMetadata.valueHolder,
                                                     params->applicationMetadata.valueHolder +
                                                             params->applicationMetadata
                                                                     .valueHolderSizeBytes),
                                &serviceUnit, outStatus);
    if (status != ASDVGateway_StatusCode_OK) {
        return status;
    }
    std::shared_ptr<IDataTunnelAgent> dataTunnelAgent = getDataTunnelAgent();
    if (dataTunnelAgent == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "dataTunnelAgent is null", outStatus);
    }

    std::unique_ptr<RegisteredPublication> registeredPublication;
    status = RegisteredPublication::registerPublication(dataTunnelAgent, std::move(serviceUnit),
                                                        params->publisherUnitMetadata
                                                                .messageSizeBytes,
                                                        params->publisherUnitMetadata.messageCount,
                                                        &registeredPublication, outStatus);
    if (status != ASDVGateway_StatusCode_OK) {
        return status;
    }
    auto pubSubManager = getPubSubManager();
    if (pubSubManager == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      "Client comms not initialized", outStatus);
    }
    pubSubManager->createCommPublisher(std::move(registeredPublication), outPublicationMetadata,
                                       outStatus);
    return ASDVGateway_StatusCode_OK;
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::destroyPublication(int32_t publicationId,
                                                                  ASDVGateway_Status_t* outStatus) {
    auto pubSubManager = getPubSubManager();
    if (pubSubManager == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_FAILED_PRECONDITION,
                                      "Client comms not initialized", outStatus);
    }
    return pubSubManager->removeAndCloseOrDestroy(publicationId, PublicationPurpose::Writer,
                                                  outStatus);
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::availableToRead(int32_t srcPublicationId,
                                                               uint32_t* outAvailableToRead,
                                                               ASDVGateway_Status_t* outStatus) {
    if (outAvailableToRead == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outAvailableToRead is null", outStatus);
    }
    *outAvailableToRead = 0;

    auto pubSubManager = getPubSubManager();
    auto subscription =
            pubSubManager->find(srcPublicationId, PublicationPurpose::Reader, outStatus);
    if (subscription == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_NOT_FOUND,
                                      "Reading from inexistent publicationId: " +
                                              std::to_string(srcPublicationId),
                                      outStatus);
    }

    size_t actualMessageCount = 0;
    ASDVGateway_StatusCode_t statusCode =
            subscription->availableToRead(actualMessageCount, outStatus);
    *outAvailableToRead = actualMessageCount;
    return statusCode;
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::readAvailableMessagesInternal(
        bool onlyLatest, int32_t srcPublicationId, uint8_t* destMessagesBuffer,
        uint32_t destMessagesBufferMaxSize, uint32_t* outActualMessageCount,
        ASDVGateway_Status_t* outStatus) {
    if (outActualMessageCount == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "outActualMessageCount is null", outStatus);
    }
    *outActualMessageCount = 0;

    if (destMessagesBuffer == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INVALID_ARGUMENT,
                                      "destMessagesBuffer is null", outStatus);
    }

    auto pubSubManager = getPubSubManager();
    auto subscription =
            pubSubManager->find(srcPublicationId, PublicationPurpose::Reader, outStatus);
    if (subscription == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_NOT_FOUND,
                                      "Reading from non-existent publicationId: " +
                                              std::to_string(srcPublicationId),
                                      outStatus);
    }

    size_t actualMessageCount = 0;
    ASDVGateway_StatusCode_t statusCode =
            subscription->readAvailableToBuffer(onlyLatest, destMessagesBuffer,
                                                destMessagesBufferMaxSize, actualMessageCount,
                                                outStatus);
    *outActualMessageCount = actualMessageCount;
    return statusCode;
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::readAvailableMessages(
        int32_t srcPublicationId, uint8_t* destMessagesBuffer, uint32_t destMessagesBufferMaxSize,
        uint32_t* outActualMessageCount, ASDVGateway_Status_t* outStatus) {
    return readAvailableMessagesInternal(/*onlyLatest*/ false, srcPublicationId, destMessagesBuffer,
                                         destMessagesBufferMaxSize, outActualMessageCount,
                                         outStatus);
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::readLatestAvailableMessages(
        int32_t srcPublicationId, uint8_t* destMessagesBuffer, uint32_t destMessagesBufferMaxSize,
        uint32_t* outActualMessageCount, ASDVGateway_Status_t* outStatus) {
    return readAvailableMessagesInternal(/*onlyLatest*/ true, srcPublicationId, destMessagesBuffer,
                                         destMessagesBufferMaxSize, outActualMessageCount,
                                         outStatus);
}

ASDVGateway_StatusCode_t SdvGatewayClientImpl::publishMessages(const uint8_t* srcMessagesBuffer,
                                                               uint32_t srcMessagesBufferSize,
                                                               int32_t destPublicationId,
                                                               ASDVGateway_Status_t* outStatus) {
    auto pubSubManager = getPubSubManager();
    auto publisher = pubSubManager->find(destPublicationId, PublicationPurpose::Writer, outStatus);
    if (publisher == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_NOT_FOUND,
                                      "Publishing to non-existent publicationId: " +
                                              std::to_string(destPublicationId),
                                      outStatus);
    }

    size_t actualMessageCount = 0;
    ASDVGateway_StatusCode_t statusCode = publisher->write(srcMessagesBuffer, srcMessagesBufferSize,
                                                           actualMessageCount, outStatus);
    if (statusCode == ASDVGateway_StatusCode_OK) {
        CHECK(actualMessageCount > 0) << "Successful writes must write at least one message";
        auto message = android::sdv::dt::core::CommChannel::Message::
                DataAvailableMessage(destPublicationId, actualMessageCount);
        if (!getNotificationClient()->commChannel()->SendMessage(message)) {
            return fillStatusIfFirstError(ASDVGateway_StatusCode_ABORTED,
                                          "Failed to send message(s) written notification for "
                                          "publicationId: " +
                                                  std::to_string(destPublicationId),
                                          outStatus);
        }
    }

    return statusCode;
}

}  // namespace android::sdv::gateway::client
