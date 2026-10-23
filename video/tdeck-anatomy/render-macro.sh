#!/bin/sh
set -eu
cd "$(dirname "$0")"
blender -noaudio -b --python-exit-code 1 --python macro_pipeline.py
python3 finish_macro.py out/macro/macro-16x9-render.timeline.json
python3 finish_macro.py out/macro/macro-9x16-render.timeline.json
python3 review.py --out out/macro --shots macro
