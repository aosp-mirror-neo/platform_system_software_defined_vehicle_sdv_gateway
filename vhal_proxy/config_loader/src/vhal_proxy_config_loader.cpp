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

#define LOG_TAG "VhalProxyConfigLoader"

#include "vhal_proxy_config_loader.h"

#include <android-base/file.h>
#include <android-base/strings.h>
#include <log/log.h>

#include <queue>
#include <sstream>

// Sorts the `FileDescriptorProto`s contained in "file_descriptor_set" in topological order.
// @return nullopt if there is dependency cycle among the `FileDescriptorProto`s.
std::optional<std::vector<const google::protobuf::FileDescriptorProto*>> topologicalSort(
        const google::protobuf::FileDescriptorSet& file_descriptor_set) {
    std::queue<const google::protobuf::FileDescriptorProto*> queue;

    std::unordered_map<std::string, int> dep_count;
    std::unordered_map<std::string, std::vector<std::string>> dependant_list;
    std::unordered_map<std::string, const google::protobuf::FileDescriptorProto*>
            file_descriptor_map;
    std::vector<const google::protobuf::FileDescriptorProto*> sorted_files;

    // Iterate through all FileDescriptorProtos and build the dependency graph.
    for (const auto& file : file_descriptor_set.file()) {
        file_descriptor_map[file.name()] = &file;
        for (const auto& dep : file.dependency()) {
            dependant_list[dep].push_back(file.name());
            dep_count[file.name()]++;
        }
    }

    // Find the FileDescriptorProtos with no dependencies and add them to the queue.
    for (const auto& file : file_descriptor_set.file()) {
        if (dep_count[file.name()] == 0) {
            queue.push(&file);
        }
    }

    // Perform topological sort using Kahn's algorithm.
    while (!queue.empty()) {
        const auto* file = queue.front();
        queue.pop();
        sorted_files.push_back(file);

        for (const auto& dep : dependant_list[file->name()]) {
            dep_count[dep]--;
            if (dep_count[dep] == 0) {
                queue.push(const_cast<google::protobuf::FileDescriptorProto*>(
                        file_descriptor_map[dep]));
            }
        }
    }

    if (sorted_files.size() < file_descriptor_map.size()) {
        ALOGE("Dependency cycle exists in fileDescriptorSet");
        return std::nullopt;
    }

    return sorted_files;
}

namespace android::sdv::vhal_proxy {

const std::string kArea = "area";
const std::string kAreaId = "areaId";
const std::string kAreas = "areas";
const std::string kDtAction = "dtAction";
const std::string kFieldPath = "fieldPath";
const std::string kFileDescriptors = "fileDescriptors";
const std::string kMessageCount = "messageCount";
const std::string kMessageSize = "messageSize";
const std::string kPackageName = "packageName";
const std::string kProp = "prop";
const std::string kProperties = "properties";
const std::string kServiceBundleName = "serviceBundleName";
const std::string kUnitName = "unitName";
const std::string kUnitType = "unitType";

using ::android::base::Error;
using ::android::base::Result;

bool VhalProxyConfigParser::ParseAreaIdToSdvServiceUnit(
        const Json::Value& parent_json_node, const std::string& field_name,
        std::unordered_map<int32_t, SdvServiceUnit>& out_ptr, MessageMapping::Action& action,
        std::vector<std::string>& errors) {
    if (!parent_json_node.isObject()) {
        errors.emplace_back("Node: " + parent_json_node.toStyledString() + " is not an object");
        return false;
    }
    if (!parent_json_node.isMember(field_name)) {
        return true;
    }
    const Json::Value& areas = parent_json_node[field_name];

    if (!areas.isArray() || areas.empty()) {
        errors.emplace_back("Field: " + field_name + " is not an array or is empty");
        return false;
    }

    for (unsigned int i = 0; i < areas.size(); i++) {
        int32_t area_id;
        const Json::Value& json_area_config = areas[i];
        if (!TryParseJsonValueToVariable(json_area_config[kArea], kAreaId, /*optional=*/false,
                                         area_id, errors)) {
            errors.emplace_back("areaId not specified");
            return false;
        }

        SdvServiceUnit area_id_sdv_binding = {};
        if (!ParseSdvServiceUnit(json_area_config, area_id_sdv_binding, action, errors)) {
            return false;
        }
        out_ptr[area_id] = std::move(area_id_sdv_binding);
    }
    return true;
}

bool VhalProxyConfigParser::TryParseMessageMapping(const Json::Value& parent_json_node,
                                                   MessageMapping& out_ptr,
                                                   std::vector<std::string>& errors) {
    if (!parent_json_node.isMember("messageMapping")) {
        errors.emplace_back("Missing required field: MessageMapping in node: " +
                            parent_json_node.toStyledString());
        return false;
    }

    const Json::Value& message_mapping = parent_json_node["messageMapping"];

    std::string actionString = "";
    bool success = true;
    success &= TryParseJsonValueToVariable(message_mapping, kDtAction,
                                           /*optional=*/false, actionString, errors);
    if (!MessageMapping::GetActionFromString(actionString, out_ptr.action)) {
        std::stringstream ss;
        ss << "Invalid 'action' for 'service_unit' in [";
        ss << message_mapping.toStyledString();
        ss << "]";
        errors.emplace_back(ss.str());
        return false;
    }

    std::string unitType = "";
    success &= TryParseJsonValueToVariable(message_mapping, kUnitType, /*field_is_optional=*/false,
                                           unitType, errors);

    auto result = UnitType::FromString(unitType);
    if (result.has_value()) {
        out_ptr.unit_type_opt = result.value();
    } else {
        errors.emplace_back("UnitType string: '" + unitType + "' is badly formed.");
        return false;
    }

    success &= TryParseJsonValueToVariable(message_mapping, kFieldPath,
                                           /*field_is_optional=*/false, out_ptr.field_path, errors);
    success &=
            TryParseJsonValueToVariable(message_mapping, kMessageSize, /*field_is_optional=*/false,
                                        out_ptr.message_size, errors);
    success &=
            TryParseJsonValueToVariable(message_mapping, kMessageCount,
                                        /*field_is_optional=*/false, out_ptr.message_count, errors);
    return success;
}

bool VhalProxyConfigParser::ParseSdvServiceUnit(const Json::Value& parent_json_node,
                                                SdvServiceUnit& out_ptr,
                                                MessageMapping::Action& action,
                                                std::vector<std::string>& errors) {
    if (!parent_json_node.isObject()) {
        errors.emplace_back("Node: " + parent_json_node.toStyledString() + " is not an object");
        return false;
    }
    bool success = true;
    success &= TryParseJsonValueToVariable(parent_json_node[kArea], kAreaId,
                                           /*field_is_optional=*/false, out_ptr.area_id, errors);
    success &= TryParseJsonValueToVariable(parent_json_node, kUnitName,
                                           /*field_is_optional=*/false, out_ptr.unit_name, errors);
    success &= TryParseJsonValueToVariable(parent_json_node, kPackageName,
                                           /*field_is_optional=*/action ==
                                                   MessageMapping::Action::Publish,
                                           out_ptr.package_name, errors);
    success &= TryParseJsonValueToVariable(parent_json_node, kServiceBundleName,
                                           /*field_is_optional=*/action ==
                                                   MessageMapping::Action::Publish,
                                           out_ptr.service_bundle_name, errors);
    return success;
}

std::optional<VhalProperty> VhalProxyConfigParser::ParseEachProperty(
        const Json::Value& prop_json_value, std::vector<std::string>& errors) {
    VhalProperty vhal_proxy_property_decl = {};
    if (!TryParseJsonValueToVariable(prop_json_value["property"], kProp,
                                     /*field_is_optional=*/false,
                                     vhal_proxy_property_decl.property_id, errors)) {
        return std::nullopt;
    }

    if (!TryParseMessageMapping(prop_json_value, vhal_proxy_property_decl.message_mapping,
                                errors)) {
        return std::nullopt;
    }

    bool success = false;
    if (prop_json_value.isMember(kAreas)) {
        success = ParseAreaIdToSdvServiceUnit(prop_json_value, kAreas,
                                              vhal_proxy_property_decl.service_units_by_area_id,
                                              vhal_proxy_property_decl.message_mapping.action,
                                              errors);
    }

    if (!success) {
        return std::nullopt;
    }

    return vhal_proxy_property_decl;
}

template <typename T>
bool VhalProxyConfigParser::TryParseJsonValueToVariable(const Json::Value& parent_json_node,
                                                        const std::string& field_name,
                                                        bool fieldIsOptional, T& out_ptr,
                                                        std::vector<std::string>& errors) {
    if (!parent_json_node.isObject()) {
        errors.emplace_back("Node: " + parent_json_node.toStyledString() + " is not an object");
        return false;
    }
    if (!parent_json_node.isMember(field_name)) {
        if (!fieldIsOptional) {
            errors.emplace_back("Missing required field: " + field_name +
                                " in node: " + parent_json_node.toStyledString());
            return false;
        }
        return true;
    }
    auto result = json_value_parser_.parseValue<T>(field_name, parent_json_node[field_name]);
    if (!result.ok()) {
        errors.emplace_back("parent_json_node: " + parent_json_node.toStyledString() + " " +
                            result.error().message());
        return false;
    }
    out_ptr = std::move(result.value());
    return true;
}

template <typename T>
Result<std::vector<T>> VhalProxyConfigParser::ParseArray(const std::string& field_name,
                                                         const Json::Value& value) const {
    if (!value.isArray()) {
        return Error() << "The value: " << value << " for field: " << field_name
                       << " is not in correct type, expect array";
    }
    std::vector<T> parsed_values;
    for (unsigned int i = 0; i < value.size(); i++) {
        auto result = json_value_parser_.parseValue<T>(field_name, value[i]);
        if (!result.ok()) {
            return result.error();
        }
        parsed_values.push_back(result.value());
    }
    return parsed_values;
}

template <typename T>
bool VhalProxyConfigParser::TryParseJsonArrayToVariable(const Json::Value& parent_json_node,
                                                        const std::string& field_name,
                                                        bool fieldIsOptional,
                                                        std::vector<T>& out_ptr,
                                                        std::vector<std::string>& errors) {
    if (!parent_json_node.isObject()) {
        errors.emplace_back("Node: " + parent_json_node.toStyledString() + " is not an object");
        return false;
    }
    if (!parent_json_node.isMember(field_name)) {
        if (!fieldIsOptional) {
            errors.emplace_back("Missing required field: " + field_name +
                                " in node: " + parent_json_node.toStyledString());
            return false;
        }
        return true;
    }
    auto result = ParseArray<T>(field_name, parent_json_node[field_name]);
    if (!result.ok()) {
        errors.emplace_back(result.error().message());
        return false;
    }
    out_ptr = std::move(result.value());
    return true;
}

Result<std::unordered_map<int32_t, VhalProperty>> VhalProxyConfigParser::ParseVhalProxyConfig(
        std::istream& is) {
    Json::CharReaderBuilder builder;
    Json::Value root;
    std::unordered_map<int32_t, VhalProperty> vhal_proxy_properties_by_prop_id;
    std::string errs;

    if (!Json::parseFromStream(builder, is, &root, &errs)) {
        return Error() << "Failed to parse property config file as JSON, error: " << errs;
    }
    if (!root.isObject()) {
        return Error() << "root element must be an object";
    }
    if (!root.isMember(kFileDescriptors) || !root[kFileDescriptors].isObject()) {
        return Error() << "Missing 'fileDescriptors' field in root or the field is not an object";
    }
    if (!root.isMember(kProperties) || !root[kProperties].isArray()) {
        return Error() << "Missing 'properties' field in root or the field is not an array";
    }

    std::vector<std::string> errors;
    Json::Value properties = root[kProperties];
    std::string fileDescriptorsString = root[kFileDescriptors].toStyledString();

    // Parse the fileDescriptors JSON string using protobuf
    google::protobuf::util::JsonParseOptions options;
    google::protobuf::FileDescriptorSet fileDescriptorSet;
    auto status = google::protobuf::util::JsonStringToMessage(fileDescriptorsString,
                                                              &fileDescriptorSet, options);
    if (!status.ok()) {
        ALOGE("Failed to parse file descriptors string to protobuf message");
        return Error() << "Unable to parse FileDescriptor string to protobuf message";
    }
    auto file_descriptor_protos = topologicalSort(fileDescriptorSet);
    if (!file_descriptor_protos.has_value()) {
        return Error() << "FileDescriptor set has a cyclic dependency or unresolved dependencies";
    }

    std::shared_ptr<google::protobuf::DescriptorPool> sharedPool =
            std::make_shared<google::protobuf::DescriptorPool>();
    for (const auto& file_descriptor_proto : file_descriptor_protos.value()) {
        sharedPool->BuildFile(*file_descriptor_proto);
    }

    for (unsigned int i = 0; i < properties.size(); i++) {
        auto maybe_vhal_property = ParseEachProperty(properties[i], errors);
        if (!maybe_vhal_property.has_value()) {
            continue;
        }

        maybe_vhal_property->descriptor_pool = sharedPool;
        int32_t property_id = maybe_vhal_property->property_id;
        vhal_proxy_properties_by_prop_id.emplace(property_id,
                                                 std::move(maybe_vhal_property.value()));
    }
    if (!errors.empty()) {
        return Error() << ::android::base::Join(errors, '\n');
    }

    return vhal_proxy_properties_by_prop_id;
}

VhalProxyConfigLoader::VhalProxyConfigLoader() :
      vhal_proxy_config_parser_(std::make_unique<VhalProxyConfigParser>()) {}

Result<std::unordered_map<int32_t, VhalProperty>> VhalProxyConfigLoader::LoadVhalProxyConfig(
        std::istream& is) {
    return vhal_proxy_config_parser_->ParseVhalProxyConfig(is);
}

Result<std::unordered_map<int32_t, VhalProperty>> VhalProxyConfigLoader::LoadVhalProxyConfig(
        const std::string& config_path) {
    std::ifstream ifs(config_path.c_str());
    if (!ifs) {
        return Error() << "couldn't open " << config_path << " for parsing";
    }

    return LoadVhalProxyConfig(ifs);
}

}  // namespace android::sdv::vhal_proxy
