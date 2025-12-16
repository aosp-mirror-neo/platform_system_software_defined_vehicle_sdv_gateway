// Copyright 2023 Google LLC

#include "libsdvgatewayclient.h"

#include <android-base/file.h>
#include <gtest/gtest.h>

#include <string>

namespace android::sdv::gateway {
namespace test {

class VhalProxyUnitTest : public virtual ::testing::Test {
protected:
    void SetUp() override;

    void TearDown() override;

    void setupSuccessfulCallForCreatePublication(const std::string& unit_name,
                                                 const int publicationId,
                                                 const uint32_t messageSize,
                                                 const uint32_t messageCount);

    void setupFailedCallsForCreatePublication(const std::string& unit_name);

    void setupSuccessfulCallForSubscribeToPublication(std::string sdv_vm_name,
                                                      std::string package_name,
                                                      std::string service_bundle_name,
                                                      std::string service_unit_name);

    void setupFailedCallsForSubscribeToPublication(std::string sdv_vm_name,
                                                   std::string package_name,
                                                   std::string service_bundle_name,
                                                   std::string service_unit_name);

    void setupSuccessfulCallForPublishMessages(const int publicationId);

    void setupSuccessfulCallForRegisterListenerForServiceUnitChangeByName(
            std::string sdv_vm_name, std::string package_name, std::string service_bundle_name,
            std::string service_unit_name);

    static void SetField(char* dest_field, const std::string& value, size_t N);

    ASDVGateway_Client* client;

    static const bool kForTesting = true;
    static const bool kIsDebug = true;
    // Property Id found in Publisher config
    static const int32_t kPropertyId1 = 12345;
    // Property Id found in Dummy Publisher and Subscriber configs
    static const int32_t kPropertyId2 = 54321;
    // Property Id found in Publisher config 2 and subscriber config
    static const int32_t kPropertyId3 = 98765;
    static const int32_t kAreaId = 1;

    static constexpr char kFqinStr[] = "vm-name:com.google.sdv.vhal_tests.VHALUnitTest/instance";

    static const std::string kDefaultConfigDir;

    static const std::string kSdvVmName;
    static const std::string kPackageName;
    static const std::string kServiceBundleName;
    static const std::string kServiceUnitName;
    static const std::string kServiceInstanceName;

    static const ASDVGateway_ServiceUnitIdentifier_t kServiceUnitIdentifier;
};
}  // namespace test
};  // namespace android::sdv::gateway