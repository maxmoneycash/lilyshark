#!/bin/sh
set -eu
script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
render_blender=${BLENDER_BIN:-blender}
native_blender="$HOME/.cache/lilyshark-tools/Blender-4.5.13-arm64.app/Contents/MacOS/Blender"
if [ -z "${BLENDER_BIN:-}" ] && [ -x "$native_blender" ]; then render_blender=$native_blender; fi
exec "$render_blender" --factory-startup -noaudio -b -t 4 --python-exit-code 1 --python "$script_dir/resume_render.py" -- "$@"
