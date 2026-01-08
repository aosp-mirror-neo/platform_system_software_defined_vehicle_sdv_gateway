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

#include "message_mapping.h"
#include "sdv_service_unit.h"
#include "vhal_property.h"

#include <android-base/result.h>
#include <google/protobuf/util/json_util.h>
#include <json/json.h>

#include <JsonConfigLoader.h>

#include <iostream>
#include <unordered_map>
#include <vector>

#include <google/protobuf/descriptor.pb.h>

namespace android::sdv::vhal_proxy {

// Handles parsing a VHAL proxy config file in JSON format.
class VhalProxyConfigParser {
public:
    ::android::base::Result<std::unordered_map<int32_t, VhalProperty>> ParseVhalProxyConfig(
            std::istream& is);

private:
    ::android::hardware::automotive::vehicle::jsonconfigloader_impl::JsonValueParser
            json_value_parser_;

    template <typename T>
    android::base::Result<std::vector<T>> ParseArray(const std::string& field_name,
                                                     const Json::Value& value) const;

    // Tries to parse a JSON value to a specific type.
    //
    // If field_is_optional is True, then if the field specified by "field_name" does not exist,
    // this method will return true without doing anything, otherwise, it will return false.
    //
    // @param parent_json_node The parent node of the field you are going to parse.
    // @param field_name The name for the field.
    // @param field_is_optional Whether the field is optional.
    // @param out_ptr The pointer to output to if the field exists and parsing succeeded.
    // @param errors The error array to append error to if errors are found.
    // @return true if the field is optional and does not exist or parsed successfully.
    template <typename T>
    bool TryParseJsonValueToVariable(const Json::Value& parent_json_node,
                                     const std::string& field_name, bool field_is_optional,
                                     T& out_ptr, std::vector<std::string>& errors);

    // Tries to parse a JSON value to an array of specific type.
    //
    // If field_is_optional is True, then if the field specified by "field_name" does not exist,
    // this method will return true without doing anything, otherwise, it will return false.
    //
    // @param parent_json_node The parent node of the field you are going to parse.
    // @param field_name The name for the field.
    // @param field_is_optional Whether the field is optional.
    // @param out_ptr The pointer to output to if the field exists and parsing succeeded.
    // @param errors The error array to append error to if errors are found.
    // @return true if the field is optional and does not exist or parsed successfully.
    template <typename T>
    bool TryParseJsonArrayToVariable(const Json::Value& parent_json_node,
                                     const std::string& field_name, bool field_is_optional,
                                     std::vector<T>& out_ptr, std::vector<std::string>& errors);

    // Parses configuration for each property.
    std::optional<VhalProperty> ParseEachProperty(const Json::Value& prop_json_value,
                                                  std::vector<std::string>& errors);

    // Parse a MessageMapping field if it exists.
    //
    // @return true if it is parsed correctly.
    bool TryParseMessageMapping(const Json::Value& proto_mapping_json_value,
                                MessageMapping& out_ptr, std::vector<std::string>& errors);

    // Parses a JSON field to SdvServiceUnit.
    //
    // @return true if the field exist and can be parsed to a SdvServiceUnit.
    bool ParseSdvServiceUnit(const Json::Value& parent_json_node, SdvServiceUnit& out_ptr,
                             MessageMapping::Action& action, std::vector<std::string>& errors);

    // Parse the area IDs JSON field for SdvServiceUnit.
    bool ParseAreaIdToSdvServiceUnit(const Json::Value& parent_json_node,
                                     const std::string& field_name,
                                     std::unordered_map<int32_t, SdvServiceUnit>& out_ptr,
                                     MessageMapping::Action& action,
                                     std::vector<std::string>& errors);
};

// A class to load VHAL proxy configs in JSON format.
class VhalProxyConfigLoader final {
public:
    VhalProxyConfigLoader();

    // Loads a JSON file stream and parses it to a map from propId to VhalPropertys.
    ::android::base::Result<std::unordered_map<int32_t, VhalProperty>> LoadVhalProxyConfig(
            std::istream& is);

    // Loads a JSON config file and parses it to a map from propId to VhalPropertys.
    ::android::base::Result<std::unordered_map<int32_t, VhalProperty>> LoadVhalProxyConfig(
            const std::string& config_path);

private:
    std::unique_ptr<VhalProxyConfigParser> vhal_proxy_config_parser_;
};

}  // namespace android::sdv::vhal_proxy
