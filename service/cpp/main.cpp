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

#include "SdvGatewayService.h"

#define LOG_TAG "SdvGateway"

#include <aidl/google/sdv/privileged/gatewaynetworking/CarPowerState.h>
#include <aidl/google/sdv/vpm/PowerStateReport.h>
#include <android/binder_process.h>
#include <log/log.h>
#include <netinet/in.h>

#include <CarPowerStateReportSupport.h>
#include <signal.h>

#include <condition_variable>
#include <csignal>
#include <cstdlib>
#include <fstream>
#include <mutex>

// Forward declare the Data Tunnel start/shutdown service functions to avoid having to refactor the
// Data Tunnel agent src code.
// TODO: b/374055280 - Refactor the Data Tunnel agent to export relevant includes.
namespace android::sdv::dt::agent {

int StartService();
int StartService(in_addr listenAddress);
int ShutdownService();
void HandlePowerStateChange(::aidl::google::sdv::vpm::PowerStateReport);

}  // namespace android::sdv::dt::agent

namespace {

using ::android::sdv::gateway::toVpmPowerStateReport;
using ::google::sdv::gateway::shutdownAllSdvGatewayServices;
using ::google::sdv::gateway::startAllSdvGatewayServices;

using ::aidl::google::sdv::privileged::gatewaynetworking::CarPowerState;

void handleCarPowerStateChange(CarPowerState newPowerState) {
    android::sdv::dt::agent::HandlePowerStateChange(toVpmPowerStateReport(newPowerState));
}

// TODO: b/453984640 - Replace with config or remove completely.
#ifdef SDV_USE_VENDOR_NETWORK_READY_PROPERTY
const char* NETWORK_READY_PROPERTY_NAME = "ro.vendor.sdv.ethernet.ready";
#else
const char* NETWORK_READY_PROPERTY_NAME = "ro.sdv.ethernet.ready";
#endif

}  // namespace

constexpr char kSdvGatewayConfigPath[] = "/vendor/etc/sdv_gateway_config.json";

int main(int /*argc*/, char** /*argv*/) {
    // Set up SIGTERM blocking before startup so that we don't terminate while in a
    // partially-initialized state, and so that all threads inherit mask.

    // Set up mask containing only SIGTERM.
    sigset_t sigterm_mask;
    sigemptyset(&sigterm_mask);
    sigaddset(&sigterm_mask, SIGTERM);

    // Block normal SIGTERM handler; all threads will inherit this.
    if (pthread_sigmask(SIG_BLOCK, &sigterm_mask, NULL) == -1) {
        ALOGE("Failed to block SIGTERM: %s", strerror(errno));
        return EXIT_FAILURE;
    }

    // Ignore SIGPIPE; needed to prevent gateway process being killed if
    // DT agent tries to send a notification to a client that has shut down.
    // TODO(b/355941932): Add proper handling for SIGPIPE
    signal(SIGPIPE, SIG_IGN);

    std::ifstream configFile(kSdvGatewayConfigPath);
    if (!configFile.is_open()) {
        ALOGE("Failed to read gateway config (%s)", kSdvGatewayConfigPath);
        exit(1);
    }

    // Read the full config file.
    std::string configText((std::istreambuf_iterator<char>(configFile)),
                           std::istreambuf_iterator<char>());
    configFile.close();

    // TODO: b/453984640 - Refactor android::sdv::dt::agent::StartService to start the thread pool
    // outside of the library code. Must be kept in sync with
    // system/software_defined_vehicle/core_services/data_tunnel/src/service.cpp
    ABinderProcess_setThreadPoolMaxThreadCount(1);
    ABinderProcess_startThreadPool();

    auto dtAgentStartFunc = [](in_addr listenAddress) {
        if (listenAddress.s_addr == INADDR_ANY) {
            android::sdv::dt::agent::StartService();
        } else {
            android::sdv::dt::agent::StartService(listenAddress);
        }
    };
    startAllSdvGatewayServices(handleCarPowerStateChange, configText, std::move(dtAgentStartFunc),
                               NETWORK_READY_PROPERTY_NAME);

    // Wait for SIGTERM
    while (true) {
        auto signum = sigwaitinfo(&sigterm_mask, nullptr);
        if (signum == SIGTERM) {
            break;
        } else if (signum < 0) {
            ALOGE("Error %d from sigwaitinfo: %s", errno, strerror(errno));
        } else {
            ALOGW("Got unexpected signal %d from sigwaitinfo; ignoring.", signum);
        }
    }

    // Do graceful shutdown
    shutdownAllSdvGatewayServices(
            /* dtAgentShutdownFunc */ []() { android::sdv::dt::agent::ShutdownService(); });

    return EXIT_FAILURE;
}
