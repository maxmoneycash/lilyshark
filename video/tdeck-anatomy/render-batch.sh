#!/bin/sh
set -eu
project_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
for shot in assembly board; do
  for aspect in 16x9 9x16; do
    render_stem="$shot-$aspect-render"
    blender -b "$project_dir/out/tdeck-anatomy-v1.blend" --python "$project_dir/render.py" -- "$shot" "$aspect" --samples 32 > "$project_dir/out/$render_stem.log" 2>&1
    python3 "$project_dir/finish.py" "$project_dir/out/$render_stem.timeline.json"
  done
done
