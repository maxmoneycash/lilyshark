#!/usr/bin/env bash
# Build the desktop simulator and open it. Anything you add is passed on:
#   scripts/run_simulator.sh --screen spectrum
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/../firmware"
uvx --from platformio==6.1.19 platformio run --silent -e simulator
exec .pio/build/simulator/program "$@"
