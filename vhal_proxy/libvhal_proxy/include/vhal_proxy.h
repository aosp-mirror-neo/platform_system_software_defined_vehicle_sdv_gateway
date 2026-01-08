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

#include "libsdvgatewayclient.h"

#include <google/protobuf/descriptor.h>
#include <google/protobuf/dynamic_message.h>
#include <google/protobuf/message.h>

#include <VehicleUtils.h>
#include <message_mapping.h>
#include <vhal_property.h>
#include <vhal_proxy_config_loader.h>

#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <google/protobuf/descriptor.pb.h>

namespace android::sdv::vhal_proxy {

class VhalProxy;

struct LockedIntPairSet {
private:
    std::set<std::pair<int32_t, int32_t>> data_set_;

    // Mutex to protect concurrent access to the set
    mutable std::mutex set_mutex_;

public:
    bool add(int32_t first_int, int32_t second_int) {
        std::lock_guard<std::mutex> lock(set_mutex_);
        auto [iterator, success] = data_set_.emplace(first_int, second_int);
        return success;
    }

    bool remove(int32_t first_int, int32_t second_int) {
        std::lock_guard<std::mutex> lock(set_mutex_);
        // Erase the specific pair by value
        size_t num_removed = data_set_.erase({first_int, second_int});
        return (num_removed > 0);
    }

    bool contains(int32_t first_int, int32_t second_int) const {
        std::lock_guard<std::mutex> lock(set_mutex_);
        // Use count (0 or 1 for set) or find
        return data_set_.count({first_int, second_int}) > 0;
    }

    std::vector<std::pair<int32_t, int32_t>> getAll() const {
        std::lock_guard<std::mutex> lock(set_mutex_);
        std::vector<std::pair<int32_t, int32_t>> result(data_set_.begin(), data_set_.end());
        return result;
    }

    size_t size() const {
        std::lock_guard<std::mutex> lock(set_mutex_);
        return data_set_.size();
    }

    void clear() {
        std::lock_guard<std::mutex> lock(set_mutex_);
        data_set_.clear();
    }
};

// Handles tracking the proto mapping information for each area ID.
struct ServiceAreaMapping {
    int32_t area_id;
    SdvServiceUnit sdv_service_unit;
    ASDVGateway_PublicationMetadata_t handle;
};

struct VhalServiceUnit {
private:
    std::unordered_map<int32_t, ServiceAreaMapping> service_area_mapping_by_area_id;
    // Synchronization primitive - one mutex per instance
    mutable std::mutex instance_mutex;

public:
    VhalProperty vhal_property;

    explicit VhalServiceUnit(const VhalProperty& prop) : vhal_property(prop) {}

    void addOrUpdateMapping(int32_t area_id, const ServiceAreaMapping& mapping) {
        std::lock_guard<std::mutex> lock(instance_mutex);
        service_area_mapping_by_area_id.emplace(area_id, mapping);
    }

    bool contains(int32_t area_id) const {
        std::lock_guard<std::mutex> lock(instance_mutex);
        return service_area_mapping_by_area_id.contains(area_id);
    }

    std::optional<ServiceAreaMapping> getMapping(int32_t area_id) const {
        std::lock_guard<std::mutex> lock(instance_mutex);
        auto it = service_area_mapping_by_area_id.find(area_id);
        if (it != service_area_mapping_by_area_id.end()) {
            return it->second;
        }
        return std::nullopt;
    }

    bool removeMapping(int32_t area_id) {
        std::lock_guard<std::mutex> lock(instance_mutex);
        return service_area_mapping_by_area_id.erase(area_id);
    }

    std::unordered_map<int32_t, ServiceAreaMapping> copyMapping() {
        std::lock_guard<std::mutex> lock(instance_mutex);
        return service_area_mapping_by_area_id;
    }
};

struct CallbackContext {
    android::sdv::vhal_proxy::VhalProxy* proxyInstance;
    int32_t property_id;
    int32_t area_id;

    CallbackContext(android::sdv::vhal_proxy::VhalProxy* proxy, int32_t property_id,
                    int32_t area_id) :
          proxyInstance(proxy), property_id(property_id), area_id(area_id) {}
};

struct CallbackContextAndHandle {
    std::unique_ptr<CallbackContext> context_unique_ptr;
    ASDVGateway_ServiceUnitChangeByNameListenerHandle* handle;
};

// Custom class for hashing a pair of 32-bit integers (std::pair<int32_t, int32_t>)
// Since std::pair does not have a built-in hash specialization this custom hasher
// allows pairs of int32_t to be used as keys.
struct PairInt32Hash {
    std::size_t operator()(const std::pair<int32_t, int32_t>& p) const {
        auto hash1 = std::hash<int32_t>{}(p.first);
        auto hash2 = std::hash<int32_t>{}(p.second);

        std::size_t seed = 0;
        seed ^= hash1 + 0x9e3779b9 + (seed << 6) + (seed >> 2);
        seed ^= hash2 + 0x9e3779b9 + (seed << 6) + (seed >> 2);
        return seed;
    }
};

// Handles parsing VHAL proxy config files, subscribing to publications and reading from
// publications. Note: Currently ONLY supports mapping to DT Publications. Support for RPC mapping
// will be added later.
class VhalProxy {
public:
    using PropertyChangeCallback = std::function<void(int32_t property_id, int32_t area_id)>;

    // Directories containing VHAL proxy config JSONs.
    VhalProxy(const std::vector<std::string>& config_dirs, std::string service_fqin, bool is_debug);
    VhalProxy(const std::vector<std::string>& config_dirs, std::string service_fqin,
              bool for_testing, bool is_debug, ASDVGateway_Client* sdv_gateway_client = nullptr);
    virtual ~VhalProxy();

    // Returns the list of property_id, area_id pairs that were not registered as publishers
    // successfully.
    hardware::automotive::vehicle::VhalResult<std::vector<std::pair<int32_t, int32_t>>>
    ListInactivePublishers() {
        return unavailable_publishers_.getAll();
    };
    // Returns the list of property_id, area_id pairs that were not subscribed to successfully.
    hardware::automotive::vehicle::VhalResult<std::vector<std::pair<int32_t, int32_t>>>
    ListInactiveSubscribers() {
        return unavailable_subscribers_.getAll();
    };

    // For a particular prop_id and areaId, check if there are proto messages available,
    // convert them to VehiclePropValues, and return.
    hardware::automotive::vehicle::VhalResult<
            std::vector<aidl::android::hardware::automotive::vehicle::VehiclePropValue>>
    ReadMessages(int32_t prop_id, int32_t area_id);

    // Convert VehiclePropValues to proto messages and publish the messages.
    std::vector<hardware::automotive::vehicle::VhalResult<void>> WriteMessages(
            const std::vector<aidl::android::hardware::automotive::vehicle::VehiclePropValue>&
                    vehicle_prop_values);

    // Register a callback to all the subscriber registered during init that is invoked when new
    // messages arrive.
    hardware::automotive::vehicle::VhalResult<void> Subscribe(PropertyChangeCallback callback);
    // Removes the previously set notification handler and unsubscribes from all subscribers.
    hardware::automotive::vehicle::VhalResult<void> Unsubscribe();

private:
    // Callback for receiving notifications for a specific publication.
    using SubscriptionNotificationCb =
            std::function<void(const ASDVGateway_SubscriptionNotificationData_t& notification)>;

    // ASDVGateway_client required to interface with the comm stack apis
    ASDVGateway_Client* sdv_gateway_client_ = nullptr;

    // Map of vhal properties this client has registered as a subscriber type publication
    std::unordered_map<int32_t, std::unique_ptr<VhalServiceUnit>> subscribers_by_prop_id_;
    // Map of vhal properties this client has registered as a publisher type publication
    std::unordered_map<int32_t, std::unique_ptr<VhalServiceUnit>> publishers_by_prop_id_;
    // Map of service unit change callback context keyed by <property_id, area_id>.
    std::unordered_map<std::pair<int32_t, int32_t>, CallbackContextAndHandle, PairInt32Hash>
            callback_contexts_and_handles_;
    // Map of subscription notification callbacks keyed by publication id.
    std::unordered_map<int32_t, std::unique_ptr<SubscriptionNotificationCb>>
            subscription_callbacks_;
    std::mutex subscription_callbacks_mutex_;

    // Is Debug Mode
    bool debug;

    // Sync primitives for subscriber thread
    std::mutex sub_work_mtx_;
    std::condition_variable sub_work_cv_;
    bool subscriptions_done_;

    PropertyChangeCallback property_change_callback_;

    // Thread used for initializing sdv gateway
    std::thread sdv_gateway_thread_;
    // Thread used for subscribing to property services
    std::thread sub_worker_thread_;
    // Thread used for creating property service publishers
    std::thread pub_worker_thread_;
    // Thread for setting service unit change listeners to all subscribed service units
    std::thread service_unit_listener_worker_thread_;
    std::string service_fqin_;
    // Vector of vhal properties that were not registered successfully
    LockedIntPairSet unavailable_publishers_;
    // Vector of vhal properties that were not subscribed to successfully
    LockedIntPairSet unavailable_subscribers_;

    // Initializes the communication with the SDV Gateway
    bool InitComms();
    // Parse VHAL proxy JSON files and subscribe to services
    void Init(const std::vector<std::string>& config_dirs);
    // Initializes vhal proxy object and waits for threads registering publishers and subscribing to
    // publications to finish
    void InitForTesting(const std::vector<std::string>& config_dirs);
    void HandleServiceUnitChangeCallback(
            const ASDVGateway_ServiceUnitChangeEventType eventType,
            const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition, int32_t property_id,
            int32_t area_id);
    // Subscribe to property services
    void RegisterSubscribers();
    void RegisterSubscribersHelper();
    std::optional<ASDVGateway_PublicationMetadata_t> subscribeToPublicationByName(
            const ASDVGateway_SubscribeToPublicationByNameParams_t& params,
            const ASDVGateway_Subscriber_Options_t& options);
    // Register property services
    std::optional<ASDVGateway_PublicationMetadata_t> CreatePublication(
            const ASDVGateway_CreatePublicationParams_t& params);
    void RegisterPublishers();
    void RegisterPublishersHelper();

    void RegisterServiceUnitChangeListeners();

    static void SubscriptionNotificationCallback(
            const ASDVGateway_SubscriptionNotificationData_t* notification, void* userData) {
        // The SDV Gateway client simply passes back the userData pointer without knowing if the
        // pointer is valid or not. We ensure the pointer is valid by keeping the memory it points
        // to valid while notifications can be fired. The SDV Gateway client is disposed before the
        // the memory it points to is deleted, causing all subscriptions to be unsubscribed and
        // ensuring that this method does not get called anymore.
        SubscriptionNotificationCb* cppCallback =
                reinterpret_cast<SubscriptionNotificationCb*>(userData);
        (*cppCallback)(*notification);
    }

    static void OnServiceUnitChangeListenerCallback(
            const ASDVGateway_ServiceUnitChangeEventType eventType,
            const ASDVGateway_ServiceUnitDefinition* serviceUnitDefinition, void* userData) {
        CallbackContext* context = static_cast<CallbackContext*>(userData);

        context->proxyInstance->HandleServiceUnitChangeCallback(eventType, serviceUnitDefinition,
                                                                context->property_id,
                                                                context->area_id);
    }
};

}  // namespace android::sdv::vhal_proxy
