#!/usr/bin/env bash
# Exercise the built simulator: exact pixels, motion, every screen, navigation,
# the recording tour and a short soak. Build it first:
#   platformio run -d firmware -e simulator
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."
if [[ ! -x .pio/build/simulator/program ]]; then
  echo "Build the simulator first: platformio run -d firmware -e simulator" >&2
  exit 1
fi

test_dir="$(mktemp -d "${TMPDIR:-/tmp}/lilyshark-simulator-tests.XXXXXX")"
cleanup() {
  rm -rf -- "${test_dir}"
}
trap cleanup EXIT

if command -v timeout >/dev/null 2>&1; then
  timeout_command="$(command -v timeout)"
elif command -v gtimeout >/dev/null 2>&1; then
  timeout_command="$(command -v gtimeout)"
else
  echo "timeout or gtimeout is required for simulator smoke tests" >&2
  exit 1
fi

# Exercise the map from local tiles and test fixtures. A missing tile must not
# make interaction, demo, or soak checks wait on an external map service.
export LILYSHARK_SATELLITE_FETCH=0

echo "Testing deterministic pixels for all analyzer and shell screens"
render_log="${test_dir}/simulator-render.log"
render_result=0
"${timeout_command}" 10 .pio/build/simulator/program --render-test >"${render_log}" 2>&1 || render_result=$?
if [[ ${render_result} -ne 0 ]] || \
   ! grep -q '^Lilyshark simulator render test passed$' "${render_log}"; then
  if [[ ${render_result} -eq 124 ]]; then
    echo "Simulator pixel-output test timed out after 10 seconds" >&2
  elif grep -q '^Simulator render failed: .* expected ' "${render_log}"; then
    echo "Simulator pixel-output test failed: golden pixel mismatch" >&2
  elif [[ ${render_result} -ne 0 ]]; then
    echo "Simulator pixel-output test failed (exit ${render_result})" >&2
  else
    echo "Simulator pixel-output test exited without its success marker" >&2
  fi
  cat "${render_log}" >&2
  exit 1
fi

echo "Testing visible motion across every live analyzer screen"
animation_log="${test_dir}/simulator-animation.log"
if ! "${timeout_command}" 10 .pio/build/simulator/program --animation-test >"${animation_log}" 2>&1 || \
   ! grep -q '^Lilyshark simulator animation test passed$' "${animation_log}"; then
  echo "Simulator animation test did not complete" >&2
  cat "${animation_log}" >&2
  exit 1
fi

echo "Testing deterministic README animation frames"
readme_frame_dir="${test_dir}/readme-live-frames"
mkdir -p "${readme_frame_dir}"
readme_frame_log="${test_dir}/readme-live-frames.log"
if ! "${timeout_command}" 10 \
     .pio/build/simulator/program --readme-frames "${readme_frame_dir}" \
     >"${readme_frame_log}" 2>&1 || \
   ! grep -q '^Lilyshark README live frames written: 118$' "${readme_frame_log}" || \
   [[ "$(find "${readme_frame_dir}" -type f -name 'live-*.ppm' | wc -l | tr -d ' ')" -ne 118 ]]; then
  echo "Simulator README animation frames were incomplete" >&2
  cat "${readme_frame_log}" >&2
  exit 1
fi

echo "Smoke testing all fifteen simulator screens"
for screen in $(seq 1 15); do
  log="${test_dir}/simulator-screen-${screen}.log"
  set +e
  SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
    "${timeout_command}" 1 .pio/build/simulator/program "${screen}" >"${log}" 2>&1
  result=$?
  set -e
  if [[ ${result} -ne 124 ]]; then
    echo "Simulator screen ${screen} exited unexpectedly (${result})" >&2
    cat "${log}" >&2
    exit 1
  fi
  if grep -Eiq 'assert|abort|sanitizer|segmentation|fatal error' "${log}"; then
    echo "Simulator screen ${screen} logged a fatal diagnostic" >&2
    cat "${log}" >&2
    exit 1
  fi
done

echo "Testing simulator navigation and state transitions"
interaction_log="${test_dir}/simulator-interaction.log"
set +e
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  "${timeout_command}" 10 .pio/build/simulator/program --interaction-test >"${interaction_log}" 2>&1
interaction_result=$?
set -e
if [[ ${interaction_result} -ne 0 ]] || \
   ! grep -q '^Lilyshark simulator interaction test passed$' "${interaction_log}"; then
  echo "Simulator interaction test failed (exit ${interaction_result})" >&2
  cat "${interaction_log}" >&2
  exit 1
fi

echo "Testing the complete screen-recording tour"
demo_log="${test_dir}/simulator-demo.log"
if ! SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
     LILYSHARK_DEMO_LEAD_MS=0 LILYSHARK_DEMO_STEP_MS=5 LILYSHARK_DEMO_ONCE=1 \
     "${timeout_command}" 10 .pio/build/simulator/program --demo >"${demo_log}" 2>&1 || \
   ! grep -q '^Lilyshark UI tour test passed$' "${demo_log}" || \
   [[ "$(grep -c '^UI tour [0-9][0-9]/[0-9][0-9]:' "${demo_log}")" -ne 87 ]]; then
  echo "Simulator screen-recording tour did not complete every step" >&2
  cat "${demo_log}" >&2
  exit 1
fi

echo "Testing screen-recording start and completion synchronization"
demo_signal_dir="${test_dir}/simulator-demo-signals"
mkdir -p "${demo_signal_dir}"
demo_start_signal="${demo_signal_dir}/start"
demo_done_signal="${demo_signal_dir}/done"
demo_sync_log="${test_dir}/simulator-demo-sync.log"
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  LILYSHARK_DEMO_LEAD_MS=0 LILYSHARK_DEMO_STEP_MS=5 LILYSHARK_DEMO_ONCE=1 \
  LILYSHARK_DEMO_START_FILE="${demo_start_signal}" \
  LILYSHARK_DEMO_DONE_FILE="${demo_done_signal}" \
  "${timeout_command}" 10 .pio/build/simulator/program --demo >"${demo_sync_log}" 2>&1 &
demo_sync_pid=$!
sleep 0.1
if grep -q '^UI tour 01/' "${demo_sync_log}"; then
  echo "Synchronized UI tour started before the recording signal" >&2
  kill "${demo_sync_pid}" 2>/dev/null || true
  wait "${demo_sync_pid}" 2>/dev/null || true
  cat "${demo_sync_log}" >&2
  exit 1
fi
touch "${demo_start_signal}"
for _ in $(seq 1 100); do
  [[ -f "${demo_done_signal}" ]] && break
  sleep 0.05
done
if [[ ! -f "${demo_done_signal}" ]] || \
   ! grep -q '^UI tour ready: waiting for recording signal$' "${demo_sync_log}" || \
   ! grep -q '^UI tour recording synchronized; starts in 0.0 seconds$' "${demo_sync_log}" || \
   ! grep -q '^Lilyshark UI tour complete; holding final frame$' "${demo_sync_log}" || \
   [[ "$(grep -c '^UI tour [0-9][0-9]/[0-9][0-9]:' "${demo_sync_log}")" -ne 87 ]]; then
  echo "Simulator recording synchronization did not complete every step" >&2
  kill "${demo_sync_pid}" 2>/dev/null || true
  wait "${demo_sync_pid}" 2>/dev/null || true
  cat "${demo_sync_log}" >&2
  exit 1
fi
kill "${demo_sync_pid}" 2>/dev/null || true
wait "${demo_sync_pid}" 2>/dev/null || true

echo "Smoke testing continuous simulator cycling"
soak_log="${test_dir}/simulator-soak.log"
set +e
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  "${timeout_command}" 11 .pio/build/simulator/program --soak >"${soak_log}" 2>&1
soak_result=$?
set -e
if [[ ${soak_result} -ne 124 ]]; then
  echo "Continuous simulator soak exited unexpectedly (${soak_result})" >&2
  cat "${soak_log}" >&2
  exit 1
fi
if grep -Eiq 'assert|abort|sanitizer|segmentation|fatal error' "${soak_log}"; then
  echo "Continuous simulator soak logged a fatal diagnostic" >&2
  cat "${soak_log}" >&2
  exit 1
fi
if ! grep -q '^Lilyshark soak cycle 1 passed:' "${soak_log}"; then
  echo "Continuous simulator soak did not complete all analyzer and shell views" >&2
  cat "${soak_log}" >&2
  exit 1
fi

echo "Simulator checks passed"
