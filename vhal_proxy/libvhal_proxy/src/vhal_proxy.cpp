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

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>
#define LOG_TAG "VhalProxy"

#include "vhal_proxy.h"

#include <android-base/logging.h>
#include <android-base/stringprintf.h>
#include <android/binder_manager.h>
#include <utils/SystemClock.h>

#include <dirent.h>

#include <regex>
#include <type_traits>

namespace {

using ::aidl::android::hardware::automotive::vehicle::RawPropValues;
using ::aidl::android::hardware::automotive::vehicle::StatusCode;
using ::aidl::android::hardware::automotive::vehicle::VehiclePropertyStatus;
using ::aidl::android::hardware::automotive::vehicle::VehiclePropValue;
using ::android::hardware::automotive::vehicle::StatusError;
using ::android::hardware::automotive::vehicle::VhalResult;
using ::google::protobuf::Descriptor;
using ::google::protobuf::FieldDescriptor;
using ::google::protobuf::Message;
using ::google::protobuf::Reflection;

template <typename T>
static T GetProtoValue(const Message& message, const Reflection*& reflection,
                       const FieldDescriptor*& field) {
    if constexpr (std::is_same_v<T, int32_t>) {
        return reflection->GetInt32(message, field);
    } else if constexpr (std::is_same_v<T, float>) {
        return reflection->GetFloat(message, field);
    } else if constexpr (std::is_same_v<T, int64_t>) {
        // Handle promotion from UINT32 or direct INT64 when storing as int64_t
        if (field->type() == FieldDescriptor::Type::TYPE_INT64) {
            return reflection->GetInt64(message, field);
        } else if (field->type() == FieldDescriptor::Type::TYPE_UINT32) {
            return static_cast<int64_t>(reflection->GetUInt32(message, field));
        } else {
            assert(false &&
                   "GetProtoValue<int64_t> called for incompatible non-repeated field type!");
            return 0;  // Or throw an exception
        }
        return reflection->GetInt64(message, field);
    } else if constexpr (std::is_same_v<T, bool>) {
        return reflection->GetBool(message, field);
    }
    static_assert(true, "Unsupported type provided!");
}

template <typename T>
static T GetProtoValue(const Message& message, const Reflection*& reflection,
                       const FieldDescriptor*& field, int index) {
    if constexpr (std::is_same_v<T, int32_t>) {
        return reflection->GetRepeatedInt32(message, field, index);
    } else if constexpr (std::is_same_v<T, float>) {
        return reflection->GetRepeatedFloat(message, field, index);
    } else if constexpr (std::is_same_v<T, int64_t>) {
        if (field->type() == FieldDescriptor::Type::TYPE_INT64) {
            return reflection->GetRepeatedInt64(message, field, index);
        } else if (field->type() == FieldDescriptor::Type::TYPE_UINT32) {
            // Read repeated uint32, safely promote to int64
            return static_cast<int64_t>(reflection->GetRepeatedUInt32(message, field, index));
        } else {
            // Error: Requesting int64 storage for an incompatible field type
            assert(false && "GetProtoValue<int64_t> called for incompatible repeated field type!");
            return 0;  // Or throw an exception
        }
    } else if constexpr (std::is_same_v<T, bool>) {
        return reflection->GetRepeatedBool(message, field, index);
    }
    static_assert(true, "Unsupported type provided!");
}

// Convert the proto field to the given type and add to the values array
template <typename T>
static void ParseValues(const Message& message, const Reflection*& reflection,
                        const FieldDescriptor*& field, std::vector<T>& values) {
    if (!field->is_repeated()) {
        values.emplace_back(GetProtoValue<T>(message, reflection, field));
        return;
    }
    int array_size = reflection->FieldSize(message, field);
    values.reserve(array_size);
    for (int i = 0; i < array_size; i++) {
        values.emplace_back(GetProtoValue<T>(message, reflection, field, i));
    }
}

static void ParseValues(const Message& message, const Reflection*& reflection,
                        const FieldDescriptor*& field, std::vector<uint8_t>& values) {
    std::string byte_array = reflection->GetString(message, field);
    values.reserve(byte_array.length());
    for (auto& byte_value : byte_array) {
        // C++ mandates digits are contiguous
        values.emplace_back(static_cast<uint8_t>(byte_value - '0'));
    }
}

static void ParseValues(const Message& message, const Reflection*& reflection,
                        const FieldDescriptor*& field, std::string& value) {
    value = reflection->GetString(message, field);
}

static bool DoesProtoFieldExistAndIsSet(const Message& message, const Reflection*& reflection,
                                        const FieldDescriptor*& field) {
    if (field == nullptr) {
        return false;
    }
    if (field->is_repeated()) {
        return reflection->FieldSize(message, field) > 0;
    }
    // For non-repeated primitive types, HasField returns false if the value is default (e.g. 0 for
    // int32).
    return field->type() != FieldDescriptor::TYPE_MESSAGE || reflection->HasField(message, field);
}

// Read JSON file at dir_path and parse each property to a VhalProperty.
static void LoadVhalProxyConfigsFromDir(
        const std::string& dir_path,
        std::unordered_map<int32_t, android::sdv::vhal_proxy::VhalProperty>&
                vhal_proxy_properties_by_id) {
    static android::sdv::vhal_proxy::VhalProxyConfigLoader loader;
    ALOGI("Loading properties from %s", dir_path.c_str());
    if (auto dir = opendir(dir_path.c_str()); dir != NULL) {
        std::regex reg_json(".*[.]json", std::regex::icase);
        while (auto f = readdir(dir)) {
            if (!std::regex_match(f->d_name, reg_json)) {
                continue;
            }
            std::string file_path = dir_path + "/" + std::string(f->d_name);
            ALOGI("Loading properties from %s", file_path.c_str());
            auto result = loader.LoadVhalProxyConfig(file_path);
            if (!result.ok()) {
                ALOGE("Failed to load config file: %s, error: %s", file_path.c_str(),
                      result.error().message().c_str());
                continue;
            }
            for (auto& [prop_id, vhal_property] : result.value()) {
                vhal_proxy_properties_by_id[prop_id] = std::move(vhal_property);
            }
        }
        closedir(dir);
    }
}

// Read provided files and return the VhalProperty for each property.
static std::unordered_map<int32_t, android::sdv::vhal_proxy::VhalProperty> LoadVhalProperties(
        const std::vector<std::string>& config_dirs) {
    std::unordered_map<int32_t, android::sdv::vhal_proxy::VhalProperty> vhal_proxy_properties_by_id;
    for (const auto& config_dir : config_dirs) {
        LoadVhalProxyConfigsFromDir(config_dir, vhal_proxy_properties_by_id);
    }
    return vhal_proxy_properties_by_id;
}

static bool SetMessage(const std::string& field_name, const RawPropValues& raw_prop_values,
                       Message* message) {
    auto descriptor = message->GetDescriptor();
    auto reflection = message->GetReflection();
    const auto field = descriptor->FindFieldByName(field_name);
    if (field == nullptr) {
        ALOGE("Proto field does not exist: %s", field_name.c_str());
        return false;
    }

    switch (field->type()) {
        case FieldDescriptor::TYPE_INT32: {
            for (const auto& int32_val : raw_prop_values.int32Values) {
                if (field->is_repeated()) {
                    reflection->AddInt32(message, field, int32_val);
                } else {
                    reflection->SetInt32(message, field, int32_val);
                }
            }
            break;
        }
        case FieldDescriptor::TYPE_INT64: {
            for (const auto& int64_val : raw_prop_values.int64Values) {
                if (field->is_repeated()) {
                    reflection->AddInt64(message, field, int64_val);
                } else {
                    reflection->SetInt64(message, field, int64_val);
                }
            }
            break;
        }
        case FieldDescriptor::TYPE_FLOAT: {
            for (const auto& float_val : raw_prop_values.floatValues) {
                if (field->is_repeated()) {
                    reflection->AddFloat(message, field, float_val);
                } else {
                    reflection->SetFloat(message, field, float_val);
                }
            }
            break;
        }
        case FieldDescriptor::TYPE_BYTES: {
            std::string byteString = "";
            for (const auto& byte_val : raw_prop_values.byteValues) {
                byteString += std::to_string(byte_val);
            }
            reflection->SetString(message, field, byteString);
            break;
        }
        case FieldDescriptor::TYPE_STRING: {
            reflection->SetString(message, field, raw_prop_values.stringValue);
            break;
        }
        case FieldDescriptor::TYPE_BOOL: {
            // VHAL uses int32 for boolean values.
            for (const auto& int32_val : raw_prop_values.int32Values) {
                if (field->is_repeated()) {
                    reflection->AddBool(message, field, static_cast<bool>(int32_val));
                } else {
                    reflection->SetBool(message, field, static_cast<bool>(int32_val));
                }
            }
            break;
        }
        default:
            ALOGE("Input value type not supported: %d", field->type());
            return false;
    }
    return true;
}

static bool SerializeWithLengthPrefix(Message* message, std::vector<uint8_t>* output_bytes) {
    if (!output_bytes) {
        return false;
    }
    output_bytes->clear();

    const size_t message_size = message->ByteSizeLong();

    const size_t max_varint_len = sizeof(int32_t);
    output_bytes->resize(message_size + max_varint_len);

    google::protobuf::io::ArrayOutputStream array_stream(output_bytes->data(),
                                                         output_bytes->size());

    google::protobuf::io::CodedOutputStream coded_output(&array_stream);

    // Write the message size as a varint prefix.
    coded_output.WriteVarint32(message_size);
    if (!message->SerializeToCodedStream(&coded_output)) {
        output_bytes->clear();
        return false;
    }

    // After serialization, check if any error occurred during writing.
    if (coded_output.HadError()) {
        output_bytes->clear();
        return false;
    }

    output_bytes->resize(coded_output.ByteCount());
    return true;
}

struct StatusWithErrorMsg : ASDVGateway_Status_t {
    StatusWithErrorMsg() {
        statusCode = ASDVGateway_StatusCode_OK;
        errorMessage = errorMessageBuffer.data();
        maxErrorMessageSize = errorMessageBuffer.size();
    }

    std::array<char, 2048> errorMessageBuffer;
};

static void printStatus(const char* operationDescription,
                        const StatusWithErrorMsg& status_with_error_msg) {
    if (status_with_error_msg.statusCode != ASDVGateway_StatusCode_OK) {
        LOG(ERROR) << operationDescription
                   << " completed with status: " << status_with_error_msg.statusCode
                   << " and error message: " << status_with_error_msg.errorMessage;
    } else {
        LOG(INFO) << operationDescription << " completed successfully";
    }
}

void SetField(char* dest_field, const std::string& value, size_t N) {
    strncpy(dest_field, value.data(), N - 1);
    dest_field[N - 1] = '\0';
}

};  // namespace

namespace android::sdv::vhal_proxy {

constexpr int kPublisherVersionNum = 1;

VhalProxy::VhalProxy(const std::vector<std::string>& config_dirs, std::string service_fqin,
                     bool is_debug) :
      VhalProxy(config_dirs, service_fqin, false, is_debug) {}

VhalProxy::VhalProxy(const std::vector<std::string>& config_dirs, std::string service_fqin,
                     bool for_testing, bool is_debug, ASDVGateway_Client* sdv_gateway_client) :
      debug(is_debug), subscriptions_done_(false), service_fqin_(service_fqin) {
    if (for_testing) {
        sdv_gateway_client_ = sdv_gateway_client;
        InitForTesting(config_dirs);
    } else {
        StatusWithErrorMsg status_with_error_msg;
        ASDVGateway_Client_new(&sdv_gateway_client_, &status_with_error_msg);
        printStatus("ASDVGateway_Client_new", status_with_error_msg);
        Init(config_dirs);
    }
}

VhalProxy::~VhalProxy() {
    if (pub_worker_thread_.joinable()) {
        pub_worker_thread_.join();
    }
    if (sub_worker_thread_.joinable()) {
        sub_worker_thread_.join();
    }
    if (sdv_gateway_thread_.joinable()) {
        sdv_gateway_thread_.join();
    }
}

// Creates a Data Tunnel publication and in case of success returns its metadata (that can be
// used to publish messages)
std::optional<ASDVGateway_PublicationMetadata_t> VhalProxy::CreatePublication(
        const ASDVGateway_CreatePublicationParams_t& params) {
    if (sdv_gateway_client_ == nullptr) {
        LOG(ERROR) << "Missing client. Skipping createPublication";
        return std::nullopt;
    }

    ASDVGateway_PublicationMetadata_t metadata;
    StatusWithErrorMsg status_with_error_msg;
    ASDVGateway_Client_createPublication(sdv_gateway_client_, &params, &metadata,
                                         &status_with_error_msg);

    printStatus("ASDVGateway_Client_createPublication", status_with_error_msg);
    if (status_with_error_msg.statusCode != ASDVGateway_StatusCode_OK) {
        return std::nullopt;
    } else {
        std::ostringstream oss;
        LOG(INFO) << "createdPublication { publicationId: " << metadata.publicationId
                  << ", messageSizeBytes: " << metadata.messageSizeBytes
                  << ", messageCount: " << metadata.messageCount << " }";

        return std::make_optional(metadata);
    }
}

// Subscribes to a Data Tunnel publication by name with the specified options, sets a callback
// to handle the notifications and returns the subscription metadata.
std::optional<ASDVGateway_PublicationMetadata_t> VhalProxy::subscribeToPublicationByName(
        const ASDVGateway_SubscribeToPublicationByNameParams_t& params,
        const ASDVGateway_Subscriber_Options_t& options) {
    if (sdv_gateway_client_ == nullptr) {
        LOG(ERROR) << "Missing client. Skipping subscribeToPublicationByName";
        return std::nullopt;
    }

    ASDVGateway_PublicationMetadata_t metadata{};
    StatusWithErrorMsg status_with_error_msg;
    ASDVGateway_Client_subscribeToPublicationByName(sdv_gateway_client_, &params, &options, NULL,
                                                    nullptr, &metadata, &status_with_error_msg);

    printStatus("ASDVGateway_Client_subscribeToPublicationByName", status_with_error_msg);
    if (status_with_error_msg.statusCode != ASDVGateway_StatusCode_OK) {
        ALOGE("Params packageName: %s serviceBundleName: %s serviceUnitName: %s",
              params.packageName, params.serviceBundleName, params.serviceUnitName);
        return std::nullopt;
    }

    return std::make_optional(metadata);
}

bool VhalProxy::InitComms() {
    if (sdv_gateway_client_ == nullptr) {
        LOG(ERROR) << "Missing client. Skipping InitComms";
        return false;
    }

    ASDVGateway_ServiceFqin_t service_fqin{};
    StatusWithErrorMsg status_with_error_msg;
    ASDVGateway_Client_createServiceFqin(sdv_gateway_client_, service_fqin_.c_str(),
                                         service_fqin_.size(), &service_fqin,
                                         &status_with_error_msg);

    printStatus("ASDVGateway_Client_createServiceFqin", status_with_error_msg);
    if (status_with_error_msg.statusCode != ASDVGateway_StatusCode_OK) {
        ALOGE("Unable to create ServiceFqin object from %s error: %s. Vhal Proxy not "
              "functional",
              service_fqin_.c_str(), status_with_error_msg.errorMessage);
        return false;
    }

    ASDVGateway_InitCommsParams_t params;
    SetField(params.packageName, service_fqin.packageName, sizeof(params.packageName));
    SetField(params.serviceBundleName, service_fqin.serviceBundleName,
             sizeof(params.serviceBundleName));
    SetField(params.serviceInstanceName, service_fqin.serviceInstanceName,
             sizeof(params.serviceInstanceName));

    ASDVGateway_Client_initComms(sdv_gateway_client_, &params, &status_with_error_msg);

    if (status_with_error_msg.statusCode != ASDVGateway_StatusCode_OK) {
        LOG(ERROR) << "ASDVGateway_Client_initComms completed with status: "
                   << status_with_error_msg.statusCode
                   << " and error message: " << status_with_error_msg.errorMessage;
        return false;
    }

    LOG(INFO) << "ASDVGateway_Client_initComms completed successfully";
    return true;
}

void VhalProxy::HandleServiceUnitChangeCallback(
        const ASDVGateway_ServiceUnitChangeEventType eventType,
        const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition, int32_t property_id,
        int32_t area_id) {
    ALOGE("HandleServiceUnitChangeCallback %d", eventType);
    ASDVGateway_ServiceUnitIdentifier_t identifier{};
    StatusWithErrorMsg status_with_error_msg;
    ASDVGateway_StatusCode_t status =
            ASDVGateway_ServiceUnitDefinition_getServiceUnitIdentifier(sdv_gateway_client_,
                                                                       serviceUnitDefinition,
                                                                       &identifier,
                                                                       &status_with_error_msg);
    if (status != ASDVGateway_StatusCode_OK) {
        LOG(ERROR) << "Unable to retrieve ServiceUnitIdentifier from ServiceUnitDefinition "
                      "received in callback";
        return;
    }

    auto subscriber_unit_it = subscribers_by_prop_id_.find(property_id);
    if (subscriber_unit_it == subscribers_by_prop_id_.end()) {
        ALOGE("Subscriber for property id: %d does not exist in vhal proxy", property_id);
        return;
    }
    auto& subscriber_unit = subscriber_unit_it->second;

    auto sdv_service_unit_it =
            subscriber_unit->vhal_property.service_units_by_area_id.find(area_id);
    if (sdv_service_unit_it == subscriber_unit->vhal_property.service_units_by_area_id.end()) {
        ALOGE("Subscriber for property id: %d and area id: %d does not exist in vhal proxy",
              property_id, area_id);
        return;
    }

    if (eventType == ASDVGateway_ServiceUnitChangeEventType_REGISTERED) {
        ASDVGateway_SubscribeToPublicationByNameParams_t params;
        SetField(params.packageName, identifier.serviceFqin.packageName,
                 sizeof(params.packageName));
        SetField(params.serviceBundleName, identifier.serviceFqin.serviceBundleName,
                 sizeof(params.serviceBundleName));
        SetField(params.serviceUnitName, identifier.serviceUnitName,
                 sizeof(params.serviceUnitName));

        auto metadata = subscribeToPublicationByName(
                params,
                ASDVGateway_Subscriber_Options_t{
                        // Set the flag to read the last available message.
                        .flags = ASDVGATEWAY_SUBSCRIBER_OPTIONS_FLAG_FETCHLASTMESSAGE,
                        .minIntervalMs = 0,
                });

        if (!metadata.has_value()) {
            unavailable_subscribers_.add(property_id, area_id);
            ALOGE("Unable to register subscriber for "
                  "property_id: %d, area_id: %d",
                  property_id, area_id);
        } else {
            auto& sdv_service_unit = sdv_service_unit_it->second;

            subscriber_unit->addOrUpdateMapping(area_id,
                                                ServiceAreaMapping{area_id, sdv_service_unit,
                                                                   std::move(metadata.value())});

            if (property_change_callback_) {
                SubscriptionNotificationCb notification_callback =
                        [property_id, area_id,
                         this](const ASDVGateway_SubscriptionNotificationData_t& notification) {
                            if (notification.notificationType ==
                                ASDVGateway_SubscriptionNotificationType_DataAvailable) {
                                property_change_callback_(property_id, area_id);
                            } else {
                                ALOGD("Received ASDVGateway_SubscriptionNotificationData_t: %d",
                                      notification.notificationType);
                            }
                            return;
                        };

                auto callbackPtr = std::make_unique<SubscriptionNotificationCb>();
                *callbackPtr = std::move(notification_callback);

                ASDVGateway_Client_setNotificationCallbackForPublicationId(
                        sdv_gateway_client_, metadata->publicationId,
                        SubscriptionNotificationCallback,
                        reinterpret_cast<void*>(callbackPtr.get()), &status_with_error_msg);

                if (status_with_error_msg.statusCode == ASDVGateway_StatusCode_OK) {
                    std::lock_guard<std::mutex> lock(subscription_callbacks_mutex_);
                    // Store the callback in a map to ensure the memory backing it is available when
                    // notifications are fired.
                    subscription_callbacks_[metadata->publicationId] = std::move(callbackPtr);
                }
            }

            unavailable_subscribers_.remove(property_id, area_id);
        }

    } else {
        // Remove the service area mapping from VhalServiceUnit
        auto service_area_mapping_opt = subscriber_unit->getMapping(area_id);
        if (!service_area_mapping_opt.has_value()) {
            ALOGE("Subscriber for area_id: %d and property id: %d does not exist", area_id,
                  property_id);
            return;
        }
        auto& service_area_mapping = service_area_mapping_opt.value();
        auto metadata = service_area_mapping.handle;

        ASDVGateway_StatusCode_t status =
                ASDVGateway_Client_unsubscribeFromPublication(sdv_gateway_client_,
                                                              metadata.publicationId,
                                                              &status_with_error_msg);

        if (status != ASDVGateway_StatusCode_OK) {
            printStatus("ASDVGateway_Client_unsubscribeFromPublication", status_with_error_msg);
            return;
        } else {
            subscriber_unit->removeMapping(area_id);
            std::lock_guard<std::mutex> lock(subscription_callbacks_mutex_);
            // Remove the callback from map to free the memory
            subscription_callbacks_.erase(metadata.publicationId);
        }

        // Add it to unavailable subscribers
        unavailable_subscribers_.add(property_id, area_id);
        if (property_change_callback_) {
            property_change_callback_(property_id, area_id);
        }
    }
}

void VhalProxy::Init(const std::vector<std::string>& config_dirs) {
    for (auto& [property_id, vhal_property] : LoadVhalProperties(config_dirs)) {
        switch (vhal_property.message_mapping.action) {
            case MessageMapping::Action::Publish: {
                for ([[maybe_unused]] const auto& v : vhal_property.service_units_by_area_id) {
                    publishers_by_prop_id_.emplace(property_id,
                                                   std::make_unique<VhalServiceUnit>(
                                                           std::move(vhal_property)));
                }
                break;
            }
            case MessageMapping::Action::Subscribe: {
                for ([[maybe_unused]] const auto& v : vhal_property.service_units_by_area_id) {
                    subscribers_by_prop_id_.emplace(property_id,
                                                    std::make_unique<VhalServiceUnit>(
                                                            std::move(vhal_property)));
                }
                break;
            }
        }
    }

    if (!InitComms()) {
        ALOGE("Unable to start Sdv Gateway Client. Vhal Proxy not functional!");
        return;
    }
    pub_worker_thread_ = std::thread(&VhalProxy::RegisterPublishers, this);
    sub_worker_thread_ = std::thread(&VhalProxy::RegisterSubscribers, this);
    service_unit_listener_worker_thread_ =
            std::thread(&VhalProxy::RegisterServiceUnitChangeListeners, this);
    ALOGI("Successfully initialized VHAL proxy");
}

void VhalProxy::InitForTesting(const std::vector<std::string>& config_dirs) {
    for (auto& [property_id, vhal_property] : LoadVhalProperties(config_dirs)) {
        switch (vhal_property.message_mapping.action) {
            case MessageMapping::Action::Publish: {
                for ([[maybe_unused]] const auto& v : vhal_property.service_units_by_area_id) {
                    publishers_by_prop_id_.emplace(property_id,
                                                   std::make_unique<VhalServiceUnit>(
                                                           std::move(vhal_property)));
                }
                break;
            }
            case MessageMapping::Action::Subscribe: {
                for ([[maybe_unused]] const auto& v : vhal_property.service_units_by_area_id) {
                    subscribers_by_prop_id_.emplace(property_id,
                                                    std::make_unique<VhalServiceUnit>(
                                                            std::move(vhal_property)));
                }
                break;
            }
        }
    }

    std::mutex mtx;
    std::condition_variable cv;
    bool pub_finished = false;
    bool sub_finished = false;

    pub_worker_thread_ = std::thread([&]() {
        RegisterPublishers();
        {
            std::lock_guard<std::mutex> lock(mtx);
            pub_finished = true;
            cv.notify_one();
        }
    });

    sub_worker_thread_ = std::thread([&]() {
        RegisterSubscribers();
        {
            std::lock_guard<std::mutex> lock(mtx);
            sub_finished = true;
            cv.notify_one();
        }
    });

    // Wait for both threads to finish
    if (!pub_finished || !sub_finished) {
        std::unique_lock<std::mutex> lock(mtx);
        cv.wait(lock, [&] { return pub_finished && sub_finished; });
    }

    VhalProxy::RegisterServiceUnitChangeListeners();

    ALOGD("Successfully initialized VHAL proxy for testing");
}

void VhalProxy::RegisterServiceUnitChangeListeners() {
    ALOGI("Adding service unit change listeners for %zu services", subscribers_by_prop_id_.size());
    for (auto& [property_id, subscriber_unit] : subscribers_by_prop_id_) {
        for (auto& [area_id, sdv_service_unit] :
             subscriber_unit->vhal_property.service_units_by_area_id) {
            ASDVGateway_UnitNameDiscoveryArgs_t unitNameDiscoveryArgs;
            SetField(unitNameDiscoveryArgs.packageName, sdv_service_unit.package_name,
                     sizeof(unitNameDiscoveryArgs.packageName));
            SetField(unitNameDiscoveryArgs.serviceBundleName, sdv_service_unit.service_bundle_name,
                     sizeof(unitNameDiscoveryArgs.serviceBundleName));
            SetField(unitNameDiscoveryArgs.serviceUnitName, sdv_service_unit.unit_name,
                     sizeof(unitNameDiscoveryArgs.serviceUnitName));

            auto context_ptr = std::make_unique<CallbackContext>(this, property_id, area_id);

            ASDVGateway_ServiceUnitChangeByNameListenerHandle* handle = nullptr;
            StatusWithErrorMsg status_with_error_msg;
            ASDVGateway_Client_registerListenerForServiceUnitChangeByName(
                    sdv_gateway_client_, &unitNameDiscoveryArgs,
                    OnServiceUnitChangeListenerCallback,
                    /*userData*/ reinterpret_cast<void*>(context_ptr.get()), &handle,
                    &status_with_error_msg);

            if (status_with_error_msg.statusCode != ASDVGateway_StatusCode_OK) {
                LOG(ERROR) << "Unable to set service unit change by name callback for property_id "
                           << property_id << " and area_id: " << area_id;
            } else {
                std::pair<int32_t, int32_t> key{property_id, area_id};
                CallbackContextAndHandle value{
                        std::move(context_ptr),
                        handle,
                };
                callback_contexts_and_handles_.insert({key, std::move(value)});
            }
        }
    }
}

void VhalProxy::RegisterSubscribersHelper() {
    for (auto& [property_id, subscriber_unit] : subscribers_by_prop_id_) {
        for (auto& [area_id, sdv_service_unit] :
             subscriber_unit->vhal_property.service_units_by_area_id) {
            ASDVGateway_SubscribeToPublicationByNameParams_t params;
            SetField(params.packageName, sdv_service_unit.package_name, sizeof(params.packageName));
            SetField(params.serviceBundleName, sdv_service_unit.service_bundle_name,
                     sizeof(params.serviceBundleName));
            SetField(params.serviceUnitName, sdv_service_unit.unit_name,
                     sizeof(params.serviceUnitName));

            auto metadata = subscribeToPublicationByName(
                    params,
                    ASDVGateway_Subscriber_Options_t{
                            // Set the flag to read the last available message.
                            .flags = ASDVGATEWAY_SUBSCRIBER_OPTIONS_FLAG_FETCHLASTMESSAGE,
                            .minIntervalMs = 0,
                    });

            if (metadata.has_value()) {
                subscriber_unit->addOrUpdateMapping(area_id,
                                                    ServiceAreaMapping{area_id, sdv_service_unit,
                                                                       std::move(
                                                                               metadata.value())});
            } else {
                unavailable_subscribers_.add(property_id, area_id);
                ALOGE("Unable to register subscriber for "
                      "property_id: %d, area_id: %d",
                      property_id, area_id);
            }
        }
    }
}

void VhalProxy::RegisterSubscribers() {
    ALOGI("Subscribing to %zu services", subscribers_by_prop_id_.size());
    RegisterSubscribersHelper();
    {
        std::lock_guard<std::mutex> lck(sub_work_mtx_);
        subscriptions_done_ = true;
    }
    sub_work_cv_.notify_all();
}

void VhalProxy::RegisterPublishersHelper() {
    for (auto& [property_id, publisher_unit] : publishers_by_prop_id_) {
        for (auto& [area_id, sdv_service_unit] :
             publisher_unit->vhal_property.service_units_by_area_id) {
            // Service Unit has already been registered
            if (publisher_unit->contains(area_id)) continue;

            const auto unit_type =
                    publisher_unit->vhal_property.message_mapping.unit_type_opt.value();
            const auto message_full_name = std::string(unit_type.sdv_package_name()) + "." +
                    std::string(unit_type.unit_type_name());

            const google::protobuf::Descriptor* message_descriptor =
                    publisher_unit->vhal_property.descriptor_pool->FindMessageTypeByName(
                            message_full_name);

            google::protobuf::FileDescriptorProto fileDescriptorProto;
            message_descriptor->file()->CopyTo(&fileDescriptorProto);

            // Serialize the FileDescriptorProto to a string
            std::string serializedDescriptorString;
            fileDescriptorProto.SerializeToString(&serializedDescriptorString);

            const size_t size_in_bytes = serializedDescriptorString.size();

            ASDVGateway_ApplicationMetadata_t app_metadata;
            app_metadata.valueHolderSizeBytes = size_in_bytes;
            app_metadata.valueHolder = new uint8_t[size_in_bytes];

            // Copy the string data
            std::memcpy(app_metadata.valueHolder, serializedDescriptorString.data(), size_in_bytes);

            ASDVGateway_CreatePublicationParams_t params{
                    .publisherUnitMetadata =
                            ASDVGateway_PublisherUnitMetadata_t{
                                    .version = kPublisherVersionNum,
                                    .messageSizeBytes = static_cast<uint32_t>(
                                            publisher_unit->vhal_property.message_mapping
                                                    .message_size),
                                    .messageCount = static_cast<uint32_t>(
                                            publisher_unit->vhal_property.message_mapping
                                                    .message_count),
                            },
                    .applicationMetadata = app_metadata,
            };

            ASDVGateway_UnitType_t gateway_unit_type;
            SetField(gateway_unit_type.sdvPackageName, unit_type.sdv_package_name().data(),
                     sizeof(gateway_unit_type.sdvPackageName));
            SetField(gateway_unit_type.serviceBundleName, unit_type.service_bundle_name().data(),
                     sizeof(gateway_unit_type.serviceBundleName));
            SetField(gateway_unit_type.unitTypeName, unit_type.unit_type_name().data(),
                     sizeof(gateway_unit_type.unitTypeName));

            SetField(params.serviceUnitName, sdv_service_unit.unit_name,
                     sizeof(params.serviceUnitName));

            params.unitType = gateway_unit_type;

            auto publicationMetadata = CreatePublication(params);

            // Start a thread that publishes messages at regular intervals.
            if (!publicationMetadata.has_value()) {
                ALOGE("Unable to initialize PublisherMetadata for registration of "
                      "property_id: %d, area_id: %d ",
                      property_id, area_id);
                unavailable_publishers_.add(property_id, area_id);
            } else {
                ALOGD("pub result Ok");
                publisher_unit->addOrUpdateMapping(area_id,
                                                   ServiceAreaMapping{area_id, sdv_service_unit,
                                                                      std::move(publicationMetadata
                                                                                        .value())});
            }
        }
    }
}

void VhalProxy::RegisterPublishers() {
    ALOGI("Starting RegisterPublishers. SdvGateway initialized");
    RegisterPublishersHelper();
    ALOGI("VhalProxy finished registering publishers");
}

VhalResult<std::vector<VehiclePropValue>> VhalProxy::ReadMessages(int32_t property_id,
                                                                  int32_t area_id) {
    std::vector<VehiclePropValue> vehicle_prop_values;
    auto subscriber_unit_it = subscribers_by_prop_id_.find(property_id);
    if (subscriber_unit_it == subscribers_by_prop_id_.end()) {
        ALOGE("Subscriber for property id: %d does not exist in vhal proxy", property_id);
        VehiclePropValue vehicle_prop_value{.timestamp = android::elapsedRealtimeNano(),
                                            .areaId = area_id,
                                            .prop = property_id};
        vehicle_prop_value.status = VehiclePropertyStatus::UNAVAILABLE;
        return std::vector<VehiclePropValue>{vehicle_prop_value};
    }
    auto& subscriber_unit = subscriber_unit_it->second;

    auto service_area_mapping_opt = subscriber_unit->getMapping(area_id);
    if (!service_area_mapping_opt.has_value()) {
        ALOGE("Subscriber for area_id: %d and property id: %d does not exist", area_id,
              property_id);
        VehiclePropValue vehicle_prop_value{.timestamp = android::elapsedRealtimeNano(),
                                            .areaId = area_id,
                                            .prop = property_id};
        vehicle_prop_value.status = VehiclePropertyStatus::UNAVAILABLE;
        return std::vector<VehiclePropValue>{vehicle_prop_value};
    }
    auto& service_area_mapping = service_area_mapping_opt.value();
    auto metadata = service_area_mapping.handle;

    uint32_t messages_available = 0;
    StatusWithErrorMsg status_with_error_msg;

    ASDVGateway_Client_availableToRead(sdv_gateway_client_, metadata.publicationId,
                                       &messages_available, &status_with_error_msg);

    if (status_with_error_msg.statusCode != ASDVGateway_StatusCode_OK || messages_available == 0) {
        ALOGE("No messages available for property id: %d area_id: %d", area_id, property_id);
        VehiclePropValue vehicle_prop_value{.timestamp = android::elapsedRealtimeNano(),
                                            .areaId = area_id,
                                            .prop = property_id};
        if (unavailable_subscribers_.contains(property_id, area_id)) {
            vehicle_prop_value.status = VehiclePropertyStatus::UNAVAILABLE;
        }
        return std::vector<VehiclePropValue>{vehicle_prop_value};
    }

    const auto message_size = subscriber_unit->vhal_property.message_mapping.message_size;
    const auto buffer_size = message_size * messages_available;

    uint32_t actual_message_count = 0;

    // Create buffer of required size and read all messages into it using sdv gateway
    std::unique_ptr<std::uint8_t[]> serialized_message(new uint8_t[buffer_size]);
    ASDVGateway_Client_readAvailableMessages(sdv_gateway_client_, metadata.publicationId,
                                             serialized_message.get(), buffer_size,
                                             &actual_message_count, &status_with_error_msg);

    if (status_with_error_msg.statusCode != ASDVGateway_StatusCode_OK ||
        actual_message_count == 0) {
        ALOGE("Unable to read messages for property id: %d area_id: %d error: %s", area_id,
              property_id, status_with_error_msg.errorMessage);
        return StatusError(StatusCode::INTERNAL_ERROR);
    }

    // Fetch message descriptors to parse the messages read.
    const auto unit_type = subscriber_unit->vhal_property.message_mapping.unit_type_opt.value();
    const auto message_full_name = std::string(unit_type.sdv_package_name()) + "." +
            std::string(unit_type.unit_type_name());
    const Descriptor* message_descriptor =
            subscriber_unit->vhal_property.descriptor_pool->FindMessageTypeByName(
                    message_full_name);

    google::protobuf::DynamicMessageFactory factory;

    for (unsigned int i = 0; i < actual_message_count; i++) {
        VehiclePropValue vehicle_prop_value{.timestamp = android::elapsedRealtimeNano(),
                                            .areaId = area_id,
                                            .prop = property_id};

        const Message* dynamic_message = factory.GetPrototype(message_descriptor);
        std::unique_ptr<Message> parsed_message(dynamic_message->New());

        size_t offset = i * message_size;

        // Create an ArrayInputStream to read the current message
        google::protobuf::io::ArrayInputStream array_stream(serialized_message.get() + offset,
                                                            message_size);
        google::protobuf::io::CodedInputStream coded_stream(&array_stream);
        uint32_t message_size;
        if (!coded_stream.ReadVarint32(&message_size)) {
            ALOGE("Failed to parse prepended length for message %d for property id: %d using array "
                  "stream",
                  i, property_id);
            continue;

        } else {
            [[maybe_unused]] google::protobuf::io::CodedInputStream::Limit limit =
                    coded_stream.PushLimit(message_size);
            if (!parsed_message->ParseFromCodedStream(&coded_stream)) {
                ALOGE("Failed to parse message %d for property id: %d using coded stream", i,
                      property_id);
                continue;
            }
        }

        auto reflection = parsed_message->GetReflection();

        auto field = message_descriptor->FindFieldByLowercaseName(
                subscriber_unit->vhal_property.message_mapping.field_path);

        if (field == nullptr) {
            ALOGE("Field: %s Not found in message descriptor",
                  subscriber_unit->vhal_property.message_mapping.field_path.c_str());
            continue;
        }

        bool has_value = false;
        switch (field->type()) {
            case FieldDescriptor::Type::TYPE_FLOAT:
                if (DoesProtoFieldExistAndIsSet(*parsed_message, reflection, field)) {
                    has_value = true;
                    ParseValues<float>(*parsed_message, reflection, field,
                                       vehicle_prop_value.value.floatValues);
                }
                break;
            case FieldDescriptor::Type::TYPE_INT64:
                if (DoesProtoFieldExistAndIsSet(*parsed_message, reflection, field)) {
                    has_value = true;
                    ParseValues<int64_t>(*parsed_message, reflection, field,
                                         vehicle_prop_value.value.int64Values);
                }
                break;
            case FieldDescriptor::Type::TYPE_INT32:
                if (DoesProtoFieldExistAndIsSet(*parsed_message, reflection, field)) {
                    has_value = true;
                    ParseValues<int32_t>(*parsed_message, reflection, field,
                                         vehicle_prop_value.value.int32Values);
                }
                break;
            case FieldDescriptor::Type::TYPE_UINT32:
                if (DoesProtoFieldExistAndIsSet(*parsed_message, reflection, field)) {
                    has_value = true;
                    ParseValues<int64_t>(*parsed_message, reflection, field,
                                         vehicle_prop_value.value.int64Values);
                }
                break;
            case FieldDescriptor::Type::TYPE_STRING:
                if (DoesProtoFieldExistAndIsSet(*parsed_message, reflection, field)) {
                    has_value = true;
                    ParseValues(*parsed_message, reflection, field,
                                vehicle_prop_value.value.stringValue);
                }
                break;
            case FieldDescriptor::Type::TYPE_BYTES:
                if (DoesProtoFieldExistAndIsSet(*parsed_message, reflection, field)) {
                    has_value = true;
                    ParseValues(*parsed_message, reflection, field,
                                vehicle_prop_value.value.byteValues);
                }
                break;
            case FieldDescriptor::Type::TYPE_BOOL:
                if (DoesProtoFieldExistAndIsSet(*parsed_message, reflection, field)) {
                    has_value = true;
                    std::vector<bool> bool_values;
                    ParseValues<bool>(*parsed_message, reflection, field, bool_values);
                    vehicle_prop_value.value.int32Values.assign(bool_values.begin(),
                                                                bool_values.end());
                }
                break;
            default:
                ALOGE("The field has value of unknown type");
                break;
        }
        if (has_value) {
            if (debug) {
                ALOGD("New event - %s", vehicle_prop_value.toString().c_str());
            }
            vehicle_prop_values.emplace_back(std::move(vehicle_prop_value));
        } else {
            std::string full_name(field->full_name());
            std::string type_name(field->type_name());
            ALOGE("Could not parse data received from sdv comms for field %s and field type: %s",
                  full_name.c_str(), type_name.c_str());
        }
    }

    return vehicle_prop_values;
}

std::vector<VhalResult<void>> VhalProxy::WriteMessages(
        const std::vector<VehiclePropValue>& vehicle_prop_values) {
    std::vector<VhalResult<void>> results;
    google::protobuf::DynamicMessageFactory factory;
    StatusWithErrorMsg status_with_error_msg;

    for (const auto& vehicle_prop_value : vehicle_prop_values) {
        auto publisher_unit_it = publishers_by_prop_id_.find(vehicle_prop_value.prop);
        if (publisher_unit_it == publishers_by_prop_id_.end()) {
            ALOGE("Publisher with id: %d does not exist in vhal proxy", vehicle_prop_value.prop);
            results.push_back(
                    StatusError(StatusCode::INVALID_ARG) << android::base::
                            StringPrintf("Publisher with id: %d does not exist in vhal proxy",
                                         vehicle_prop_value.prop));
            continue;
        }
        auto& publisher_unit = publisher_unit_it->second;

        auto service_area_mapping_opt = publisher_unit->getMapping(vehicle_prop_value.areaId);
        if (!service_area_mapping_opt.has_value()) {
            ALOGE("Publisher with area_id: %d does not exist for publisher with id: %d",
                  vehicle_prop_value.areaId, vehicle_prop_value.prop);
            results.push_back(StatusError(StatusCode::INVALID_ARG)
                              << android::base::StringPrintf("Publisher with areaId: %d does not "
                                                             "exist for publisher with id: %d",
                                                             vehicle_prop_value.areaId,
                                                             vehicle_prop_value.prop));
            continue;
        }
        if (debug) {
            ALOGD("Writing message - %s", vehicle_prop_value.toString().c_str());
        }
        auto& service_area_mapping = service_area_mapping_opt.value();

        const auto unit_type = publisher_unit->vhal_property.message_mapping.unit_type_opt.value();
        const auto message_full_name = std::string(unit_type.sdv_package_name()) + "." +
                std::string(unit_type.unit_type_name());

        const Descriptor* message_descriptor =
                publisher_unit->vhal_property.descriptor_pool->FindMessageTypeByName(
                        message_full_name);
        const Message* prototype = factory.GetPrototype(message_descriptor);
        Message* message = prototype->New();

        if (!SetMessage(publisher_unit->vhal_property.message_mapping.field_path,
                        vehicle_prop_value.value, message)) {
            ALOGE("Error in message mapping for vehicle property: %d, and area_id: %d",
                  vehicle_prop_value.prop, vehicle_prop_value.areaId);
            results.push_back(StatusError(StatusCode::INTERNAL_ERROR));
            continue;
        }

        const auto message_size = publisher_unit->vhal_property.message_mapping.message_size;

        std::vector<uint8_t> serializedMessage(message_size);
        if (!SerializeWithLengthPrefix(message, &serializedMessage)) {
            ALOGE("Unable to serialize message: %s", message->DebugString().c_str());
            results.push_back(StatusError(StatusCode::INTERNAL_ERROR));
            continue;
        }

        ALOGE("Size of serialized array: %zu", serializedMessage.size());
        ASDVGateway_Client_publishMessages(sdv_gateway_client_, serializedMessage.data(),
                                           serializedMessage.size(),
                                           service_area_mapping.handle.publicationId,
                                           &status_with_error_msg);
    }

    return results;
}

VhalResult<void> VhalProxy::Subscribe(PropertyChangeCallback callback) {
    if (callback == nullptr) {
        return StatusError(StatusCode::INVALID_ARG)
                << android::base::StringPrintf("Callback cannot be nullptr!");
    }

    {
        std::unique_lock<std::mutex> lck(sub_work_mtx_);
        if (!subscriptions_done_) {
            sub_work_cv_.wait(lck, [this] { return subscriptions_done_; });
        }
    }

    property_change_callback_ = std::move(callback);

    StatusWithErrorMsg status_with_error_msg;
    ALOGI("Setting notification handler for all sdv subscribers");
    for (auto& [property_id, subscriber_unit] : subscribers_by_prop_id_) {
        const auto map_copy = subscriber_unit->copyMapping();

        for (auto& [area_id, service_area_mapping] : map_copy) {
            auto metadata = service_area_mapping.handle;

            SubscriptionNotificationCb notification_callback =
                    [property_id, area_id,
                     this](const ASDVGateway_SubscriptionNotificationData_t& notification) {
                        if (notification.notificationType ==
                            ASDVGateway_SubscriptionNotificationType_DataAvailable) {
                            property_change_callback_(property_id, area_id);
                        } else {
                            ALOGD("Received ASDVGateway_SubscriptionNotificationData_t: %d",
                                  notification.notificationType);
                        }
                        return;
                    };

            auto callbackPtr = std::make_unique<SubscriptionNotificationCb>();
            *callbackPtr = std::move(notification_callback);

            ASDVGateway_Client_setNotificationCallbackForPublicationId(
                    sdv_gateway_client_, metadata.publicationId, SubscriptionNotificationCallback,
                    reinterpret_cast<void*>(callbackPtr.get()), &status_with_error_msg);

            if (status_with_error_msg.statusCode == ASDVGateway_StatusCode_OK) {
                std::lock_guard<std::mutex> lock(subscription_callbacks_mutex_);
                // Store the callback in a map to ensure the memory backing it is available when
                // notifications are fired.
                subscription_callbacks_[metadata.publicationId] = std::move(callbackPtr);
            }
        }
    }

    return {};
}

VhalResult<void> VhalProxy::Unsubscribe() {
    ALOGI("Unsubscribing from all publishers");

    StatusWithErrorMsg status_with_error_msg;
    for (auto& [property_id, subscriber_unit] : subscribers_by_prop_id_) {
        const auto map_copy = subscriber_unit->copyMapping();

        for (auto& [area_id, service_area_mapping] : map_copy) {
            ASDVGateway_Client_unsubscribeFromPublication(sdv_gateway_client_,
                                                          service_area_mapping.handle.publicationId,
                                                          &status_with_error_msg);
        }
        printStatus("ASDVGateway_Client_unsubscribeFromPublication", status_with_error_msg);
    }

    for (const auto& [key, value] : callback_contexts_and_handles_) {
        ASDVGateway_Client_unregisterListenerForServiceUnitChangeByName(sdv_gateway_client_,
                                                                        value.handle,
                                                                        &status_with_error_msg);
    }

    subscribers_by_prop_id_.clear();
    callback_contexts_and_handles_.clear();
    {
        std::lock_guard<std::mutex> lock(subscription_callbacks_mutex_);
        subscription_callbacks_.clear();
    }

    return {};
}

}  // namespace android::sdv::vhal_proxy
