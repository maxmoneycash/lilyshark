#!/usr/bin/env bash
# Compile and run every C++ host test under AddressSanitizer and UBSan.
# Needs only a C++17 compiler. `host_tests.sh NAME...` runs just those tests.
set -euo pipefail

firmware_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cxx="${CXX:-c++}"
only=("$@")
ran=0

if ! command -v "${cxx}" >/dev/null 2>&1; then
  echo "C++ compiler not found: ${cxx}" >&2
  exit 1
fi

test_dir="$(mktemp -d "${TMPDIR:-/tmp}/lilyshark-host-tests.XXXXXX")"
cleanup() {
  rm -rf -- "${test_dir}"
}
trap cleanup EXIT

common_flags=(
  -std=c++17
  -O1
  -g
  -Wall
  -Wextra
  -Wpedantic
  -Werror
  -fno-omit-frame-pointer
  -fsanitize=address,undefined
  -fno-sanitize-recover=all
  -Iinclude
)

build_and_run() {
  local name="$1"
  shift
  if [[ ${#only[@]} -gt 0 ]]; then
    local wanted=false candidate
    for candidate in "${only[@]}"; do [[ "${candidate}" == "${name}" ]] && wanted=true; done
    [[ "${wanted}" == true ]] || return 0
  fi
  local binary="${test_dir}/${name}"

  echo "Testing ${name}"
  "${cxx}" "${common_flags[@]}" "$@" -o "${binary}"
  "${binary}"
  ran=$((ran + 1))
}

cd "${firmware_dir}"

build_and_run core_runtime \
  src/core/decoder_registry.cpp \
  src/core/meshtastic_decoder.cpp \
  src/core/meshtastic_payload.cpp \
  src/crypto/aes128.cpp \
  src/core/meshcore_decoder.cpp \
  src/core/reticulum_decoder.cpp \
  test/core_runtime/test_core_runtime.cpp

build_and_run lsk_line_assembler \
  test/lsk_line_assembler/test_lsk_line_assembler.cpp

build_and_run lsk_tx_line_framer \
  test/lsk_line_assembler/test_lsk_tx_line_framer.cpp

build_and_run decoder_stress \
  src/core/decoder_registry.cpp \
  src/core/meshtastic_decoder.cpp \
  src/core/meshtastic_payload.cpp \
  src/crypto/aes128.cpp \
  src/core/meshcore_decoder.cpp \
  src/core/reticulum_decoder.cpp \
  test/decoder_stress/test_decoder_stress.cpp

build_and_run reticulum_announce \
  src/core/decoder_registry.cpp \
  src/core/reticulum_decoder.cpp \
  test/reticulum_announce/test_reticulum_announce.cpp

build_and_run meshtastic_api \
  src/core/meshtastic_api.cpp \
  src/core/mesh_identity.cpp \
  src/core/builtin_profiles.cpp \
  src/core/profile_tuning.cpp \
  test/meshtastic_api/test_meshtastic_api.cpp

build_and_run sha256 \
  src/crypto/sha256.cpp \
  test/sha256/test_sha256.cpp

build_and_run witness_key \
  src/crypto/sha256.cpp \
  src/shelby/witness_key.cpp \
  test/witness_key/test_witness_key.cpp

build_and_run witness_sidecar \
  src/crypto/sha256.cpp \
  src/shelby/witness_key.cpp \
  src/export/witness_sidecar.cpp \
  test/witness_sidecar/test_witness_sidecar.cpp

build_and_run lxmf \
  src/core/lxmf_decoder.cpp \
  test/lxmf/test_lxmf.cpp

build_and_run lxmf_fuzz \
  src/core/lxmf_decoder.cpp \
  test/lxmf/test_lxmf_fuzz.cpp

build_and_run profile_tuning \
  src/core/builtin_profiles.cpp \
  src/core/profile_tuning.cpp \
  test/profile_tuning/test_profile_tuning.cpp

build_and_run profile_settings \
  src/core/builtin_profiles.cpp \
  src/core/profile_tuning.cpp \
  src/core/profile_settings.cpp \
  test/profile_settings/test_profile_settings.cpp

build_and_run app_settings \
  src/core/app_settings.cpp \
  test/app_settings/test_app_settings.cpp

# Quiet by default: no position on the air unless SHARE POSITION is on, and
# then stock Meshtastic's 13-bit cell centre, no more often than stock.
build_and_run position_sharing \
  src/core/position_sharing.cpp \
  src/core/meshtastic_encode.cpp \
  src/core/meshtastic_payload.cpp \
  src/core/meshtastic_pkc.cpp \
  src/core/mesh_identity.cpp \
  src/crypto/aes128.cpp \
  src/crypto/aes_ccm.cpp \
  src/crypto/curve25519.cpp \
  src/crypto/sha256.cpp \
  test/position_sharing/test_position_sharing.cpp

build_and_run app_shell \
  src/ui/app_shell.cpp \
  test/app_shell/test_app_shell.cpp

build_and_run runtime_event_history \
  src/core/runtime_event_history.cpp \
  test/runtime_event_history/test_runtime_event_history.cpp

build_and_run rolling_diagnostics \
  src/core/rolling_diagnostics.cpp \
  test/rolling_diagnostics/test_rolling_diagnostics.cpp

build_and_run live_telemetry \
  -DLILYSHARK_LIVE_TELEMETRY_DECODER_CROSSCHECK=1 \
  src/simulator/live_telemetry.cpp \
  src/core/meshtastic_decoder.cpp \
  src/core/meshtastic_payload.cpp \
  src/crypto/aes128.cpp \
  src/core/meshcore_decoder.cpp \
  src/core/reticulum_decoder.cpp \
  test/live_telemetry/test_live_telemetry.cpp

build_and_run diagnostic_tools \
  src/core/diagnostic_tools.cpp \
  test/diagnostic_tools/test_diagnostic_tools.cpp

build_and_run survey_accumulator \
  src/core/survey_accumulator.cpp \
  test/survey_accumulator/test_survey_accumulator.cpp

build_and_run packet_presentation \
  src/core/meshtastic_decoder.cpp \
  src/core/meshtastic_payload.cpp \
  src/crypto/aes128.cpp \
  src/core/meshcore_decoder.cpp \
  src/core/reticulum_decoder.cpp \
  src/ui/packet_presentation.cpp \
  test/packet_presentation/test_packet_presentation.cpp

build_and_run battery_model \
  src/device/battery_model.cpp \
  test/hardware_status/test_battery_model.cpp

build_and_run gps_session \
  -DLILYSHARK_DEVICE=1 \
  -Itest/hardware_status/fakes \
  src/device/battery_model.cpp \
  src/device/hardware_status.cpp \
  test/hardware_status/test_gps_session.cpp

build_and_run lilyshark_capture \
  src/export/lilyshark_capture.cpp \
  test/lilyshark_capture/test_lilyshark_capture.cpp

build_and_run pcap_export \
  src/export/pcap_loratap.cpp \
  test/pcap_export/test_pcap_export.cpp

build_and_run simulate_source \
  src/device/simulate_source.cpp \
  src/shelby/shelby_pointer.cpp \
  test/simulate_source/test_simulate_source.cpp

build_and_run meshtastic_payload \
  src/crypto/aes128.cpp \
  src/crypto/aes_ccm.cpp \
  src/crypto/curve25519.cpp \
  src/crypto/sha256.cpp \
  src/core/meshtastic_pkc.cpp \
  src/core/meshtastic_payload.cpp \
  src/core/meshtastic_encode.cpp \
  src/core/mesh_identity.cpp \
  test/meshtastic_payload/test_meshtastic_payload.cpp

build_and_run identity_watch \
  src/core/identity_watch.cpp \
  src/core/meshtastic_signature.cpp \
  src/core/meshtastic_payload.cpp \
  src/core/meshtastic_decoder.cpp \
  src/core/builtin_profiles.cpp \
  src/core/profile_tuning.cpp \
  src/core/lora_airtime.cpp \
  src/crypto/aes128.cpp \
  src/crypto/ed25519.cpp \
  src/crypto/curve25519.cpp \
  test/identity_watch/test_identity_watch.cpp \
  -pthread

build_and_run shelby_pointer \
  src/shelby/shelby_pointer.cpp \
  src/shelby/shelby_pointer_decoder.cpp \
  test/shelby_pointer/test_shelby_pointer.cpp

build_and_run shelby_registry \
  src/core/decoder_registry.cpp \
  src/core/meshtastic_decoder.cpp \
  src/core/meshtastic_payload.cpp \
  src/crypto/aes128.cpp \
  src/core/meshcore_decoder.cpp \
  src/core/reticulum_decoder.cpp \
  src/shelby/shelby_pointer.cpp \
  src/shelby/shelby_pointer_decoder.cpp \
  test/shelby_registry/test_shelby_registry.cpp

build_and_run capture_storage \
  src/export/capture_storage.cpp \
  test/capture_storage/test_capture_storage.cpp

build_and_run posix_capture_sink \
  src/export/posix_capture_sink.cpp \
  src/export/capture_storage.cpp \
  src/export/lilyshark_capture.cpp \
  test/posix_capture_sink/test_posix_capture_sink.cpp

build_and_run lora_airtime \
  src/core/lora_airtime.cpp \
  src/core/builtin_profiles.cpp \
  src/core/profile_tuning.cpp \
  src/core/meshcore_encode.cpp \
  src/core/meshtastic_encode.cpp \
  src/core/meshtastic_payload.cpp \
  src/core/meshtastic_pkc.cpp \
  src/core/mesh_identity.cpp \
  src/crypto/aes128.cpp \
  src/crypto/aes_ccm.cpp \
  src/crypto/curve25519.cpp \
  src/crypto/sha256.cpp \
  src/crypto/ed25519.cpp \
  test/lora_airtime/test_lora_airtime.cpp

build_and_run spectrum \
  src/core/spectrum.cpp \
  test/spectrum/test_spectrum.cpp

build_and_run radio_service_integration \
  -DLILYSHARK_DEVICE=1 \
  -Itest/radio_service_integration/fakes \
  src/core/spectrum.cpp \
  src/core/lora_airtime.cpp \
  src/device/radio_service.cpp \
  test/radio_service_integration/test_radio_service_integration.cpp

build_and_run radio_recovery \
  test/radio_recovery/test_radio_recovery.cpp

build_and_run monotonic_time \
  test/monotonic_time/test_monotonic_time.cpp

build_and_run radio_metadata \
  test/radio_metadata/test_radio_metadata.cpp

build_and_run touch_mapping \
  src/device/touch.cpp \
  test/touch/test_touch_mapping.cpp

build_and_run screenshot \
  src/device/screenshot.cpp \
  test/screenshot/test_screenshot.cpp

build_and_run tdeck_display_init \
  test/tdeck_display_init/test_tdeck_display_init.cpp

build_and_run curve25519 \
  src/crypto/curve25519.cpp \
  test/curve25519/test_curve25519.cpp

build_and_run aes_ccm \
  src/crypto/aes128.cpp \
  src/crypto/aes_ccm.cpp \
  test/aes_ccm/test_aes_ccm.cpp

build_and_run meshtastic_pkc \
  src/crypto/aes128.cpp \
  src/crypto/aes_ccm.cpp \
  src/crypto/curve25519.cpp \
  src/crypto/sha256.cpp \
  src/core/meshtastic_pkc.cpp \
  test/meshtastic_pkc/test_meshtastic_pkc.cpp

build_and_run channel_keys \
  src/core/channel_keys.cpp \
  src/core/meshtastic_decoder.cpp \
  src/core/meshtastic_encode.cpp \
  src/core/meshtastic_payload.cpp \
  src/core/meshtastic_pkc.cpp \
  src/core/mesh_identity.cpp \
  src/crypto/aes128.cpp \
  src/crypto/aes_ccm.cpp \
  src/crypto/curve25519.cpp \
  src/crypto/sha256.cpp \
  src/export/lilyshark_capture.cpp \
  test/channel_keys/test_channel_keys.cpp

build_and_run meshcore_ed25519 \
  src/crypto/ed25519.cpp \
  test/meshcore_tx/test_ed25519.cpp

build_and_run meshcore_advert \
  src/crypto/ed25519.cpp \
  src/core/meshcore_encode.cpp \
  src/core/meshcore_decoder.cpp \
  test/meshcore_tx/test_meshcore_advert.cpp

build_and_run meshcore_chat \
  src/crypto/aes128.cpp \
  src/crypto/curve25519.cpp \
  src/crypto/ed25519.cpp \
  src/crypto/sha256.cpp \
  src/core/meshcore_encode.cpp \
  src/core/meshcore_decoder.cpp \
  src/core/meshcore_chat.cpp \
  test/meshcore_chat/test_meshcore_chat.cpp

if [[ ${ran} -eq 0 ]]; then
  echo "No host test is named: ${only[*]}" >&2
  exit 2
fi
echo "${ran} C++ host tests passed"
