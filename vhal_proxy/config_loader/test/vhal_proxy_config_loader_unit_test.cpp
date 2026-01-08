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

#include <android-base/file.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <vhal_proxy_config_loader.h>

#include <sstream>

namespace android::sdv::vhal_proxy {

static std::string kDefaultConfigPath =
        android::base::GetExecutableDirectory() + "/TestVhalProxyParser.json";

class VhalProxyConfigLoaderUnitTest : public ::testing::Test {
protected:
    VhalProxyConfigLoader loader_;
};

TEST_F(VhalProxyConfigLoaderUnitTest, LoadVhalProxyConfigFailsWhenANonObjectRootIsPassed) {
    std::istringstream iss(R"(
    []
    )");

    auto result = loader_.LoadVhalProxyConfig(iss);
    ASSERT_THAT(result.error().message(), testing::HasSubstr("root element must be an object"));
}

TEST_F(VhalProxyConfigLoaderUnitTest, LoadVhalProxyConfigFailsWhenFileDescriptorsFieldIsMissing) {
    std::istringstream iss(R"(
    {
        "abcd": 1234
    }
    )");

    auto result = loader_.LoadVhalProxyConfig(iss);
    ASSERT_THAT(result.error().message(),
                testing::HasSubstr(
                        "Missing 'fileDescriptors' field in root or the field is not an object"));
}

TEST_F(VhalProxyConfigLoaderUnitTest, LoadVhalProxyConfigFailsWhenPropertiesFieldIsMissing) {
    std::istringstream iss(R"(
    {
        "fileDescriptors": {},
        "abcd": 1234
    }
    )");

    auto result = loader_.LoadVhalProxyConfig(iss);
    ASSERT_THAT(result.error().message(),
                testing::HasSubstr(
                        "Missing 'properties' field in root or the field is not an array"));
}

TEST_F(VhalProxyConfigLoaderUnitTest, LoadVhalProxyConfigFailsWhenInvalidJsonIsPassed) {
    std::istringstream iss(R"(
    {
        "properties": [{
    }
    )");

    auto result = loader_.LoadVhalProxyConfig(iss);
    ASSERT_THAT(result.error().message(),
                testing::HasSubstr("Failed to parse property config file as JSON"));
}

TEST_F(VhalProxyConfigLoaderUnitTest, LoadVhalProxyConfigFailsWhenPropFieldIsMissing) {
    std::istringstream iss(R"(
    {
        "apiVersion": 1,
        "fileDescriptors": {
            "file": [
            {
                "name": "range_remaining.proto",
                "package": "sdv.sample.vsidl.vhal_proxy_integration",
                "messageType": [
                {
                    "name": "RangeRemainingFloat",
                    "field": [
                    {
                        "name": "range_remaining",
                        "number": 1,
                        "label": "LABEL_OPTIONAL",
                        "type": "TYPE_FLOAT",
                        "jsonName": "range_remaining"
                    }
                    ],
                    "options": {}
                }
                ],
                "syntax": "proto3"
            }
            ]
        },
        "properties": [
            {
                "property": {
                    "access": "READ",
                    "changeMode": "ON_CHANGE",
                    "configArray": [
                        1,
                        2,
                        3
                    ],
                    "configString": "YW55",
                    "minSampleRate": 1.0,
                    "maxSampleRate": 2.0
                },
                "defaultValue": {
                    "floatValues": [
                        200.0
                    ]
                },
                "messageMapping": {
                    "unitType": "sdv.sample.vsidl.vhal_proxy_integration.RangeRemainingPublisher#RangeRemainingFloat",
                    "fieldPath": "range_remaining",
                    "messageSize": 6,
                    "messageCount": 8,
                    "dtAction": "ACTION_PUBLISH"
                },
                "areas": [
                    {
                    "area": {
                        "areaId": 1,
                        "minFloatValue": 193.0,
                        "maxFloatValue": 300.0,
                        "supportedEnumValues": [
                            "1"
                        ],
                        "access": "READ"
                    },
                    "unitName": "sdv-sample-vhal-proxy-proxy-range-remaining",
                    "packageName": "com.google.sdv.vhal_tests",
                    "serviceBundleName": "VHALUnitTest"
                    }
                ]
            }
        ]
    }
    )");

    auto result = loader_.LoadVhalProxyConfig(iss);
    ASSERT_THAT(result.error().message(),
                testing::HasSubstr("Missing required field: prop in node"));
}

TEST_F(VhalProxyConfigLoaderUnitTest, LoadVhalProxyConfigFailsWhenUnitNameFieldIsMissing) {
    std::istringstream iss(R"(
    {
        "fileDescriptors": {
            "file": [
            {
                "name": "range_remaining.proto",
                "package": "sdv.sample.vsidl.vhal_proxy_integration",
                "messageType": [
                {
                    "name": "RangeRemainingFloat",
                    "field": [
                    {
                        "name": "range_remaining",
                        "number": 1,
                        "label": "LABEL_OPTIONAL",
                        "type": "TYPE_FLOAT",
                        "jsonName": "range_remaining"
                    }
                    ],
                    "options": {}
                }
                ],
                "syntax": "proto3"
            }
            ]
        },
        "properties": [{
            "property": {
                "prop": 392168201,
                "access": "READ",
                "changeMode": "ON_CHANGE",
                "configArray": [
                    1,
                    2,
                    3
                ],
                "configString": "YW55",
                "minSampleRate": 1.0,
                "maxSampleRate": 2.0
            },
            "defaultValue": {
                "floatValues": [
                    200.0
                ]
            },
            "messageMapping": {
                "unitType": "sdv.sample.vsidl.vhal_proxy_integration.TirePressurePublisher#TirePressure",
                "fieldPath": "pressure",
                "messageSize": 5,
                "messageCount": 8,
                "dtAction": "ACTION_SUBSCRIBE"
            },
            "areas": [{
                    "area": {
                        "areaId": 1,
                        "minFloatValue": 193.0,
                        "maxFloatValue": 300.0,
                        "supportedEnumValues": [
                            "1"
                        ],
                        "access": "READ"
                    },
                    "defaultValue": {
                        "floatValues": [
                            100.0
                        ]
                    },
                    "packageName": "sdv.sample.vsidl.vhal_proxy_integration",
                    "serviceBundleName": "TirePressurePublisher"
                }]
            }]
    }
    )");

    auto result = loader_.LoadVhalProxyConfig(iss);
    ASSERT_THAT(result.error().message(),
                testing::HasSubstr("Missing required field: unitName in node"));
}

TEST_F(VhalProxyConfigLoaderUnitTest, LoadVhalProxyConfigFailsWhenAnUnknownDtActionIsPassed) {
    std::istringstream iss(R"(
    {
        "apiVersion": 1,
        "fileDescriptors": {
            "file": [
            {
                "name": "range_remaining.proto",
                "package": "sdv.sample.vsidl.vhal_proxy_integration",
                "messageType": [
                {
                    "name": "RangeRemainingFloat",
                    "field": [
                    {
                        "name": "range_remaining",
                        "number": 1,
                        "label": "LABEL_OPTIONAL",
                        "type": "TYPE_FLOAT",
                        "jsonName": "range_remaining"
                    }
                    ],
                    "options": {}
                }
                ],
                "syntax": "proto3"
            }
            ]
        },
        "properties": [
            {
                "property": {
                    "prop": 98765,
                    "access": "READ",
                    "changeMode": "ON_CHANGE",
                    "configArray": [
                        1,
                        2,
                        3
                    ],
                    "configString": "YW55",
                    "minSampleRate": 1.0,
                    "maxSampleRate": 2.0
                },
                "defaultValue": {
                    "floatValues": [
                        200.0
                    ]
                },
                "messageMapping": {
                    "unitType": "sdv.sample.vsidl.vhal_proxy_integration.RangeRemainingPublisher#RangeRemainingFloat",
                    "fieldPath": "range_remaining",
                    "messageSize": 6,
                    "messageCount": 8,
                    "dtAction": "ACTION_UNKNOWN"
                },
                "areas": [
                    {
                    "area": {
                        "areaId": 1,
                        "minFloatValue": 193.0,
                        "maxFloatValue": 300.0,
                        "supportedEnumValues": [
                            "1"
                        ],
                        "access": "READ"
                    },
                    "unitName": "sdv-sample-vhal-proxy-proxy-range-remaining",
                    "packageName": "com.google.sdv.vhal_tests",
                    "serviceBundleName": "VHALUnitTest"
                    }
                ]
            }
        ]
    }
    )");

    auto result = loader_.LoadVhalProxyConfig(iss);
    ASSERT_THAT(result.error().message(),
                testing::HasSubstr("Invalid 'action' for 'service_unit'"));
}

TEST_F(VhalProxyConfigLoaderUnitTest, LoadVhalProxyConfigFailsWhenNameFieldHasInvalidType) {
    // Note: the "name" field in the 6th line should be a string, not a number
    std::istringstream iss(R"(
    {
        "apiVersion": 1,
        "fileDescriptors": {
            "file": [
            {
                "name": 123,
                "package": "sdv.sample.vsidl.vhal_proxy_integration",
                "messageType": [
                {
                    "name": "RangeRemainingFloat",
                    "field": [
                    {
                        "name": "range_remaining",
                        "number": 1,
                        "label": "LABEL_OPTIONAL",
                        "type": "TYPE_FLOAT",
                        "jsonName": "range_remaining"
                    }
                    ],
                    "options": {}
                }
                ],
                "syntax": "proto3"
            }
            ]
        },
        "properties": [
            {
                "property": {
                    "prop": 98765,
                    "access": "READ",
                    "changeMode": "ON_CHANGE",
                    "configArray": [
                        1,
                        2,
                        3,
                        "a"
                    ],
                    "configString": "YW55",
                    "minSampleRate": 1.0,
                    "maxSampleRate": 2.0
                },
                "defaultValue": {
                    "floatValues": [
                        200.0,
                        "abc"
                    ]
                },
                "messageMapping": {
                    "unitType": "sdv.sample.vsidl.vhal_proxy_integration.RangeRemainingPublisher#RangeRemainingFloat",
                    "fieldPath": "range_remaining",
                    "messageSize": 6,
                    "messageCount": 8,
                    "dtAction": "ACTION_PUBLISH"
                },
                "areas": [
                    {
                    "area": {
                        "areaId": 1,
                        "minFloatValue": 193.0,
                        "maxFloatValue": 300.0,
                        "supportedEnumValues": [
                            "1"
                        ],
                        "access": "READ"
                    },
                    "unitName": "sdv-sample-vhal-proxy-proxy-range-remaining",
                    "packageName": "com.google.sdv.vhal_tests",
                    "serviceBundleName": "VHALUnitTest"
                    }
                ]
            }
        ]
    }
    )");

    auto result = loader_.LoadVhalProxyConfig(iss);
    ASSERT_THAT(result.error().message(),
                testing::HasSubstr("Unable to parse FileDescriptor string to protobuf message"));
}

TEST_F(VhalProxyConfigLoaderUnitTest, LoadVhalProxyConfigFailsWhenACyclicDependencyExists) {
    std::istringstream iss(R"(
    {
        "apiVersion": 1,
        "fileDescriptors": {
            "file": [
            {
                "name": "a.proto",
                "dependency": [
                    "b.proto"
                ],
                "package": "sdv.sample.vsidl.vhal_proxy_integration",
                "messageType": [
                {
                    "name": "RangeRemainingFloat",
                    "field": [
                    {
                        "name": "range_remaining",
                        "number": 1,
                        "label": "LABEL_OPTIONAL",
                        "type": "TYPE_FLOAT",
                        "jsonName": "range_remaining"
                    }
                    ],
                    "options": {}
                }
                ],
                "syntax": "proto3"
            },
            {
                "name": "b.proto",
                "package": "sdv.sample.vsidl.vhal_proxy_integration",
                "dependency": [
                    "a.proto"
                ]
            }
            ]
        },
        "properties": [
            {
                "property": {
                    "prop": 98765,
                    "access": "READ",
                    "changeMode": "ON_CHANGE",
                    "configArray": [
                        1,
                        2,
                        3,
                        "a"
                    ],
                    "configString": "YW55",
                    "minSampleRate": 1.0,
                    "maxSampleRate": 2.0
                },
                "defaultValue": {
                    "floatValues": [
                        200.0,
                        "abc"
                    ]
                },
                "messageMapping": {
                    "unitType": "sdv.sample.vsidl.vhal_proxy_integration.RangeRemainingPublisher#RangeRemainingFloat",
                    "fieldPath": "range_remaining",
                    "messageSize": 6,
                    "messageCount": 8,
                    "dtAction": "ACTION_PUBLISH"
                },
                "areas": [
                    {
                    "area": {
                        "areaId": 1,
                        "minFloatValue": 193.0,
                        "maxFloatValue": 300.0,
                        "supportedEnumValues": [
                            "1"
                        ],
                        "access": "READ"
                    },
                    "unitName": "sdv-sample-vhal-proxy-proxy-range-remaining",
                    "packageName": "com.google.sdv.vhal_tests",
                    "serviceBundleName": "VHALUnitTest"
                    }
                ]
            }
        ]
    }
    )");

    auto result = loader_.LoadVhalProxyConfig(iss);
    ASSERT_THAT(result.error().message(),
                testing::HasSubstr(
                        "FileDescriptor set has a cyclic dependency or unresolved dependencies"));
}

TEST_F(VhalProxyConfigLoaderUnitTest, LoadVhalProxyConfigFailsWhenAreasFieldIsEmpty) {
    std::istringstream iss(R"(
    {
        "apiVersion": 1,
        "fileDescriptors": {
            "file": [
            {
                "name": "range_remaining.proto",
                "package": "sdv.sample.vsidl.vhal_proxy_integration",
                "messageType": [
                {
                    "name": "RangeRemainingFloat",
                    "field": [
                    {
                        "name": "range_remaining",
                        "number": 1,
                        "label": "LABEL_OPTIONAL",
                        "type": "TYPE_FLOAT",
                        "jsonName": "range_remaining"
                    }
                    ],
                    "options": {}
                }
                ],
                "syntax": "proto3"
            }
            ]
        },
        "properties": [
            {
                "property": {
                    "prop": 98765,
                    "access": "READ",
                    "changeMode": "ON_CHANGE",
                    "configArray": [
                        1,
                        2,
                        3
                    ],
                    "configString": "YW55",
                    "minSampleRate": 1.0,
                    "maxSampleRate": 2.0
                },
                "defaultValue": {
                    "floatValues": [
                        200.0
                    ]
                },
                "messageMapping": {
                    "unitType": "sdv.sample.vsidl.vhal_proxy_integration.RangeRemainingPublisher#RangeRemainingFloat",
                    "fieldPath": "range_remaining",
                    "messageSize": 6,
                    "messageCount": 8,
                    "dtAction": "ACTION_PUBLISH"
                },
                "areas": []
            }
        ]
    }
    )");

    auto result = loader_.LoadVhalProxyConfig(iss);
    ASSERT_THAT(result.error().message(),
                testing::HasSubstr("Field: areas is not an array or is empty"));
}

TEST_F(VhalProxyConfigLoaderUnitTest, LoadVhalProxyConfigFailsWhenAreaIdFieldIsMissing) {
    std::istringstream iss(R"(
    {
        "apiVersion": 1,
        "fileDescriptors": {
            "file": [
            {
                "name": "range_remaining.proto",
                "package": "sdv.sample.vsidl.vhal_proxy_integration",
                "messageType": [
                {
                    "name": "RangeRemainingFloat",
                    "field": [
                    {
                        "name": "range_remaining",
                        "number": 1,
                        "label": "LABEL_OPTIONAL",
                        "type": "TYPE_FLOAT",
                        "jsonName": "range_remaining"
                    }
                    ],
                    "options": {}
                }
                ],
                "syntax": "proto3"
            }
            ]
        },
        "properties": [
            {
                "property": {
                    "prop": 98765,
                    "access": "READ",
                    "changeMode": "ON_CHANGE",
                    "configArray": [
                        1,
                        2,
                        3
                    ],
                    "configString": "YW55",
                    "minSampleRate": 1.0,
                    "maxSampleRate": 2.0
                },
                "defaultValue": {
                    "floatValues": [
                        200.0
                    ]
                },
                "messageMapping": {
                    "unitType": "sdv.sample.vsidl.vhal_proxy_integration.RangeRemainingPublisher#RangeRemainingFloat",
                    "fieldPath": "range_remaining",
                    "messageSize": 6,
                    "messageCount": 8,
                    "dtAction": "ACTION_PUBLISH"
                },
                "areas": [
                    {
                    "area": {
                        "minFloatValue": 193.0,
                        "maxFloatValue": 300.0,
                        "supportedEnumValues": [
                            "1"
                        ],
                        "access": "READ"
                    },
                    "unitName": "sdv-sample-vhal-proxy-proxy-range-remaining",
                    "packageName": "com.google.sdv.vhal_tests",
                    "serviceBundleName": "VHALUnitTest"
                    }
                ]
            }
        ]
    }
    )");

    auto result = loader_.LoadVhalProxyConfig(iss);
    ASSERT_THAT(result.error().message(),
                testing::HasSubstr("Missing required field: areaId in node"));
}

TEST_F(VhalProxyConfigLoaderUnitTest, LoadVhalProxyConfigFailsWhenMessageMappingFieldIsMissing) {
    std::istringstream iss(R"(
    {
        "apiVersion": 1,
        "fileDescriptors": {
            "file": [
            {
                "name": "range_remaining.proto",
                "package": "sdv.sample.vsidl.vhal_proxy_integration",
                "messageType": [
                {
                    "name": "RangeRemainingFloat",
                    "field": [
                    {
                        "name": "range_remaining",
                        "number": 1,
                        "label": "LABEL_OPTIONAL",
                        "type": "TYPE_FLOAT",
                        "jsonName": "range_remaining"
                    }
                    ],
                    "options": {}
                }
                ],
                "syntax": "proto3"
            }
            ]
        },
        "properties": [
            {
                "property": {
                    "prop": 98765,
                    "access": "READ",
                    "changeMode": "ON_CHANGE",
                    "configArray": [
                        1,
                        2,
                        3
                    ],
                    "configString": "YW55",
                    "minSampleRate": 1.0,
                    "maxSampleRate": 2.0
                },
                "defaultValue": {
                    "floatValues": [
                        200.0
                    ]
                },
                "areas": [
                    {
                    "area": {
                        "minFloatValue": 193.0,
                        "maxFloatValue": 300.0,
                        "supportedEnumValues": [
                            "1"
                        ],
                        "access": "READ"
                    },
                    "unitName": "sdv-sample-vhal-proxy-proxy-range-remaining",
                    "packageName": "com.google.sdv.vhal_tests",
                    "serviceBundleName": "VHALUnitTest"
                    }
                ]
            }
        ]
    }
    )");

    auto result = loader_.LoadVhalProxyConfig(iss);
    ASSERT_THAT(result.error().message(),
                testing::HasSubstr("Missing required field: MessageMapping in node"));
}

TEST_F(VhalProxyConfigLoaderUnitTest, LoadVhalProxyConfigWhenUnitTypeIsMalformed) {
    std::istringstream iss(R"(
    {
        "apiVersion": 1,
        "fileDescriptors": {
            "file": [
            {
                "name": "range_remaining.proto",
                "package": "sdv.sample.vsidl.vhal_proxy_integration",
                "messageType": [
                {
                    "name": "RangeRemainingFloat",
                    "field": [
                    {
                        "name": "range_remaining",
                        "number": 1,
                        "label": "LABEL_OPTIONAL",
                        "type": "TYPE_FLOAT",
                        "jsonName": "range_remaining"
                    }
                    ],
                    "options": {}
                }
                ],
                "syntax": "proto3"
            }
            ]
        },
        "properties": [
            {
                "property": {
                    "prop": 98765,
                    "access": "READ",
                    "changeMode": "ON_CHANGE",
                    "configArray": [
                        1,
                        2,
                        3
                    ],
                    "configString": "YW55",
                    "minSampleRate": 1.0,
                    "maxSampleRate": 2.0
                },
                "defaultValue": {
                    "floatValues": [
                        200.0
                    ]
                },
                "messageMapping": {
                    "unitType": "sdv.sample.vsidl.vhal_proxy_integration.RangeRemaining#Publisher#RangeRemainingFloat",
                    "fieldPath": "range_remaining",
                    "messageSize": 6,
                    "messageCount": 8,
                    "dtAction": "ACTION_PUBLISH"
                },
                "areas": [
                    {
                    "area": {
                        "areaId": 1,
                        "minFloatValue": 193.0,
                        "maxFloatValue": 300.0,
                        "supportedEnumValues": [
                            "1"
                        ],
                        "access": "READ"
                    },
                    "unitName": "sdv-sample-vhal-proxy-proxy-range-remaining",
                    "packageName": "com.google.sdv.vhal_tests",
                    "serviceBundleName": "VHALUnitTest"
                    }
                ]
            }
        ]
    }
    )");

    auto result = loader_.LoadVhalProxyConfig(iss);
    ASSERT_THAT(result.error().message(), testing::HasSubstr("badly formed"));
}

TEST_F(VhalProxyConfigLoaderUnitTest, LoadVhalProxyConfigSucceedsWhenMessageMappingIsValid) {
    auto result = loader_.LoadVhalProxyConfig(kDefaultConfigPath);
    ASSERT_TRUE(result.ok()) << result.error().message();

    auto& configs = result.value();
    ASSERT_EQ(configs.size(), 1u);
    ASSERT_EQ(configs.begin()->second.property_id, 392168201);
    auto& message_mapping = configs.begin()->second.message_mapping;

    ASSERT_EQ(message_mapping.action, MessageMapping::Action::Subscribe);
    ASSERT_EQ(message_mapping.unit_type_opt->ToString(),
              "sdv.sample.vsidl.vhal_proxy_integration.TirePressure");
    ASSERT_EQ(message_mapping.field_path, "pressure");
    ASSERT_EQ(message_mapping.message_size, 5);
    ASSERT_EQ(message_mapping.message_count, 8);
}

TEST_F(VhalProxyConfigLoaderUnitTest, LoadVhalProxyConfigSucceedsWhenAValidServiceUnitIsPassed) {
    auto result = loader_.LoadVhalProxyConfig(kDefaultConfigPath);
    ASSERT_TRUE(result.ok()) << result.error().message();

    auto& configs = result.value();
    ASSERT_EQ(configs.size(), 1u);
    auto& service_units_by_area_id = configs.begin()->second.service_units_by_area_id;
    ASSERT_EQ(service_units_by_area_id.size(), 4u);

    ASSERT_EQ(service_units_by_area_id[1].unit_name,
              "sdv-sample-vsidl-vhal-proxy-integration-tire-pressure-front-left");
    ASSERT_EQ(service_units_by_area_id[1].package_name, "sdv.sample.vsidl.vhal_proxy_integration");
    ASSERT_EQ(service_units_by_area_id[1].service_bundle_name, "TirePressurePublisher");
}

}  // namespace android::sdv::vhal_proxy