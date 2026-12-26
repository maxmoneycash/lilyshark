#!/usr/bin/env bash
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_dir="$(cd "${script_dir}/.." && pwd)"
platformio_version="6.1.19"
intelhex_version="2.3.0"
pip_version="25.2"

usage() {
  cat <<'EOF'
Usage: scripts/test_all.sh [--host-only]

Runs the sanitizer-backed host test suite. With no option, it also builds the
simulator and T-Deck firmware using the pinned PlatformIO toolchain.
EOF
}

host_only=false
case "${1:-}" in
  "") ;;
  --host-only) host_only=true ;;
  -h|--help)
    usage
    exit 0
    ;;
  *)
    usage >&2
    exit 2
    ;;
esac

if [[ $# -gt 1 ]]; then
  usage >&2
  exit 2
fi

test_dir="$(mktemp -d "${TMPDIR:-/tmp}/lilyshark-tests.XXXXXX")"
cleanup() {
  rm -rf -- "${test_dir}"
}
trap cleanup EXIT

cd "${repo_dir}"

# ── Firmware logic, on this machine ─────────────────────────────────────────
firmware/test/host_tests.sh

# ── Checks that no compiler makes ───────────────────────────────────────────
# The deck, the web app and the iOS app must name the same Bluetooth services.
python3 scripts/checks/check_ble_uuids.py
python3 scripts/checks/check_baked_tile_fallbacks.py

# Links, headings and file names in the documentation must lead somewhere.
python3 scripts/checks/check_links.py

# Sheet chrome is pure SwiftUI layout, so no unit test can see it. This is the
# only automated check that a sheet's title cannot slide under its own Done
# button. The macOS compilation below also catches an iOS-only modifier left
# reachable from a shared view.
python3 scripts/checks/check_sheet_chrome.py
python3 scripts/add_ios_source.py --check
python3 scripts/checks/check_ios_design.py

# The app icon is generated from the brand wordmark; this catches an icon that
# was edited by hand and no longer matches the logo the web app and the deck
# both draw.
python3 scripts/generate/generate_app_icon.py --check

# The macOS target, which nothing else builds.
#
# navigationBarTitleDisplayMode is @available(macOS, unavailable), so an
# unguarded call compiles fine for iOS and breaks only here -- and
# build_ios.sh builds the iOS simulator, while CI leaves macOS out to save
# 10x-billed runner minutes. Two unguarded lines already reached this tree
# that way. The sheet-chrome lint cannot catch them either: it only sees
# dismiss buttons declared inside a `.sheet` closure, and three of the
# affected views declare theirs in their own body.
#
# Skipped with a reason where Xcode is absent, rather than silently.
if command -v xcodebuild >/dev/null 2>&1 && [[ "$(uname -s)" == "Darwin" ]]; then
  echo "Building the macOS target"
  xcodebuild -project ios/PommeCore.xcodeproj -scheme PommeCore-macOS \
    -destination 'platform=macOS' CODE_SIGNING_ALLOWED=NO build \
    >"${test_dir}/macos-build.log" 2>&1 || {
      echo "macOS target failed to build. Errors:" >&2
      grep -E "error:" "${test_dir}/macos-build.log" | sort -u | head -10 >&2
      exit 1
    }
else
  echo "SKIPPING the macOS target build: xcodebuild is not available here." >&2
fi

# Only meaningful where Xcode exists; elsewhere there is no toolchain to judge.
if command -v xcodebuild >/dev/null 2>&1; then
  python3 scripts/checks/check_ios_toolchain.py
fi

# ── Python tools and research models ────────────────────────────────────────
for suite in scripts/tests/*/ research/tests/; do
  echo "Testing ${suite%/}"
  python3 -m unittest discover -s "${suite}" -p 'test_*.py'
done

# ── Web app ─────────────────────────────────────────────────────────────────
# The webapp. This gate ran none of it until now -- not its tests and not its
# typecheck -- so `./scripts/test_all.sh` passed while lilyshark.com carried
# eighteen compile errors, one of which drew an empty activity heatmap for
# every node. The build uses esbuild, which strips types without checking
# them, so nothing else was ever going to catch them.
#
# tsc runs FIRST and separately from the tests, because the two find different
# things: the tests would not have noticed a field renamed on one side of an
# assignment, and tsc will not notice a wrong answer. Skipped with a stated
# reason rather than silently when node_modules is absent, since a gate that
# quietly covers less than it appears to is the failure this is fixing.
if [[ -d webapp/node_modules ]]; then
  echo "Typechecking webapp"
  (cd webapp && ./node_modules/.bin/tsc --noEmit -p tsconfig.json)

  echo "Testing webapp"
  (cd webapp && npm test --silent)
else
  echo "SKIPPING webapp tests and typecheck: webapp/node_modules is absent." >&2
  echo "  Run 'npm install --prefix webapp' to include them in this gate." >&2
fi

if [[ "${host_only}" == true ]]; then
  echo "All host tests passed"
  exit 0
fi

# ── Simulator and firmware builds ───────────────────────────────────────────
# Keep compiler-provided date/time macros stable across clean firmware builds.
# The release script uses the same commit-derived epoch. Host-only tests above
# remain runnable from a source archive without Git metadata.
if [[ -z "${SOURCE_DATE_EPOCH:-}" ]]; then
  if ! SOURCE_DATE_EPOCH="$(git -C "${repo_dir}" log -1 --format=%ct 2>/dev/null)" || \
     [[ -z "${SOURCE_DATE_EPOCH}" ]]; then
    echo "SOURCE_DATE_EPOCH is required when building outside a Git checkout" >&2
    exit 1
  fi
fi
if [[ ! "${SOURCE_DATE_EPOCH}" =~ ^[0-9]+$ ]]; then
  echo "SOURCE_DATE_EPOCH must be an integer Unix timestamp" >&2
  exit 1
fi
export SOURCE_DATE_EPOCH

if ! command -v uvx >/dev/null 2>&1; then
  echo "uvx is required to run the pinned PlatformIO toolchain" >&2
  exit 1
fi

pio=(
  uvx
  --with "pip==${pip_version}"
  --with "intelhex==${intelhex_version}"
  --from "platformio==${platformio_version}"
  platformio
)

echo "Building simulator"
"${pio[@]}" run -d firmware -e simulator

echo "Testing the real T-Deck setup and loop under native hardware fakes"
"${pio[@]}" test -d firmware -e device-shell-test -f test_device_shell

firmware/test/simulator_tests.sh

echo "Building T-Deck firmware"
"${pio[@]}" run -d firmware -e t-deck

build_dir="firmware/.pio/build/t-deck"
python3 scripts/checks/validate_factory.py \
  --factory "${build_dir}/firmware.factory.bin" \
  --app "${build_dir}/firmware.bin" \
  --bootloader "${build_dir}/bootloader.bin" \
  --partitions "${build_dir}/partitions.bin" \
  --boot-app "${build_dir}/boot_app0.bin"

echo "All tests and builds passed"
