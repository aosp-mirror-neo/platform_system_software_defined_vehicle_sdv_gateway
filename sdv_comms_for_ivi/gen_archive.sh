#!/bin/bash
# Copyright (C) 2026 The Android Open Source Project
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

set -euo pipefail

# The following environment variables must be set:
#
# SOONG_ZIP: path to the `soong_zip` tool
# OUT: name of the archive to be created
# ASSEMBLE_VINTF: path to the `assemble_vintf` tool

# Directory that will be archived (it will be the root of the archive)
ARCHIVE_DIR=$(mktemp --directory --tmpdir=.)

# Files listed here are in the `srcs` field of the `genrule` module of the
# Android.bp file in this directory. Those will be copied into the generated
# archive. The keys are the globs to be copied over while the value indicates
# whether the entry is a (f)ile or a (d)irectory
declare -rA INPUTS=(
  ["*.xml"]="f" # ":dt_agent_vintf_fragments", ":rpc_agent_vintf_fragments", ":sdv_gateway_vintf_fragments", ":sdv_sd_agent_vintf_fragments", ":sdv_privileged_gatewaynetworking_vintf_fragments"
  ["Android.bp.in"]="f" # "Android.bp.in"
  ["com.android.sdv.comms_samples.apex"]="f" # ":com.android.sdv.comms_samples"
  ["com.android.sdv.comms.apex"]="f" # ":com.android.sdv.comms"
  ["com.android.sdv.comms.init_open_dice.apex"]="f" # ":com.android.sdv.comms.init_open_dice"
  ["com.android.sdv.gateway.client.apex"]="f" # ":com.android.sdv.gateway.client"]
  ["sdv_comms_prebuilt.mk.in"]="f" # "sdv_comms_prebuilt.mk.in"
  ["vvmconfig.example"]="f" # ":vvmconfig.example"
  ["sample_dice_handover_file_vendor"]="f" # ":sample_dice_handover_file_vendor"
  ["dice_handover_instance1_vendor"]="f" # ":dice_handover_instance1_vendor"
  ["dice_handover_instance2_vendor"]="f" # ":dice_handover_instance2_vendor"
  ["dice_handover_instance3_vendor"]="f" # ":dice_handover_instance3_vendor"
  ["sdv_dt_agent_acl_textproto"]="d" # ":sdv_dt_agent_acl_textproto"
  ["com.android.sdv.comms.init_open_dice.rc"]="f" # ":com.android.sdv.comms.init_open_dice.rc"
  ["sdv_car_monitor_test_app_acl_policy_vendor"]="d" # ":sdv_car_monitor_test_app_acl_policy_vendor"
  ["sunroof_server_acl_policy"]="d" # ":sunroof_server_acl_policy"
  ["native_test_app_acl_policy"]="d" # ":native_test_app_acl_policy"
  ["README.selinux.md"]="f" # "README.selinux.md"
  ["sepolicy"]="d" # "sepolicy/**/*"
  ["etc"]="d" # "etc/**/*"
)

find_by_type() {
  local file=$1
  local type=$2
  local file_path=
  file_path=$(find . -type "${type}" -name "${file}")

  if [ -n "${file_path}" ]; then
    echo "${file_path}"
  else
    echo "ERROR: Cannot find ${file}"
    exit 1
  fi
}

function gen_compatibility_matrix() {
  local output=$1
  local vintf_manifests=
  vintf_manifests=$(find_by_type '*.xml' f | tr '\n' ':')

  echo "Generating compatibility matrix"
  "${ASSEMBLE_VINTF}" -i "${vintf_manifests%:}" -o "${output}" --hals-only -m

  echo "Patching the version of the compatibility matrix from 9.0 to 8.0"
  sed -i 's/<compatibility-matrix version="9.0" type="framework">/<compatibility-matrix version="8.0" type="framework">/' "${output}"
}

function render_template() {
  local input_file=$1
  local output_file=${file%.in}

  echo "Rendering template ${input_file}"
  mv -v "${input_file}" "${output_file}"
}

function rename_vintf_manifests() {
  local postfix="$1"
  local vintf_manifests=""
  echo "Renaming vintf manifests to include '$postfix' as a postfix in their name to make the name unique."
  cd "${ARCHIVE_DIR}"
  vintf_manifests=$(find_by_type '*.xml' f)
  for vintf_manifest in ${vintf_manifests[@]}; do
    local manifest_name=$(basename "${vintf_manifest}")
    if [[ "${manifest_name}" != "product_comp_matrix.xml" ]]; then
      local prebuilt_name=${vintf_manifest%.xml}
      local postfixed_name="${prebuilt_name#./}${postfix}.xml"
      mv -v "${vintf_manifest}" "${postfixed_name}"
      sed -i "s/${vintf_manifest#./}/${postfixed_name#./}/" Android.bp
    fi
  done
  cd -
}

echo "Patching SDV VINTF framework to device manifests"
find_by_type '*.xml' f | xargs sed -i 's#type="framework"#type="device"#'

gen_compatibility_matrix "product_comp_matrix.xml"

for file in "${!INPUTS[@]}"; do
  echo "Copying ${file}"
  find_by_type "${file}" "${INPUTS[${file}]}" | xargs cp -v -R -t "${ARCHIVE_DIR}"
done

for file in "${ARCHIVE_DIR}"/*.in; do
  render_template "${file}"
done

rename_vintf_manifests "_prebuilt"

echo "Generating archive: ${OUT}"
"${SOONG_ZIP}" -o "${OUT}" -C "${ARCHIVE_DIR}" -D "${ARCHIVE_DIR}"
