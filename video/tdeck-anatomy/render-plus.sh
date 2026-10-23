#!/bin/sh
set -eu
project_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
output_dir="$project_dir/out/plus"
python3 "$project_dir/extract_fcc.py"
blender -noaudio -b --python-exit-code 1 --python "$project_dir/plus_pipeline.py" > "$output_dir/pipeline.log" 2>&1
for aspect in 16x9 9x16; do
  render_stem="plus-$aspect-render"
  python3 "$project_dir/finish.py" "$output_dir/$render_stem.timeline.json"
done
python3 "$project_dir/review.py" --out "$output_dir" --shots plus
