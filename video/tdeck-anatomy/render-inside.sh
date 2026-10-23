#!/bin/sh
set -eu
cd "$(dirname "$0")"
render_blender=${BLENDER_BIN:-blender}
render_python=${PYTHON_BIN:-python3}
native_blender="$HOME/.cache/lilyshark-tools/Blender-4.5.13-arm64.app/Contents/MacOS/Blender"
if [ -z "${BLENDER_BIN:-}" ] && [ -x "$native_blender" ]; then render_blender=$native_blender; fi
if [ -z "${PYTHON_BIN:-}" ] && [ -x .venv/bin/python ]; then render_python=.venv/bin/python; fi
"$render_blender" --factory-startup -noaudio -b -t 4 --python-exit-code 1 --python inside_pipeline.py -- --engine "${RENDER_ENGINE:-cycles}" --samples "${RENDER_SAMPLES:-64}"
"$render_python" finish_inside.py out/inside/inside-16x9-render.timeline.json
"$render_python" finish_inside.py out/inside/inside-9x16-render.timeline.json
"$render_python" review.py --out out/inside --shots inside
"$render_python" catalog.py
