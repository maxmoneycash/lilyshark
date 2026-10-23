"""Render a packed, animated Lilyshark .blend to recoverable PNG checkpoints.

Run through resume-render.sh. Never edits the input scene or its existing MP4.
The output directory gets render.raw.mp4 only after every frame is verified.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
from fractions import Fraction
from pathlib import Path

import bpy

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from frame_store import FrameStore, atomic_json, digest

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('scene', type=Path)
p.add_argument('out', type=Path)
p.add_argument('--scale', type=float, default=1)
p.add_argument('--samples', type=int)
p.add_argument('--limit', type=int, help='Render at most this many missing frames; do not encode an incomplete sequence')
p.add_argument('--min-free-gib', type=float, default=2)
p.add_argument('--ffmpeg', default='ffmpeg')
p.add_argument('--ffprobe', default='ffprobe')
a = p.parse_args(sys.argv[sys.argv.index('--') + 1:])
if not 0 < a.scale <= 1 or (a.samples is not None and a.samples < 1):
    p.error('Scale must be in (0, 1]; samples must be positive')
if a.limit is not None and a.limit < 1:
    p.error('Limit must be positive')
if a.min_free_gib < 0:
    p.error('Minimum free space must not be negative')
source = a.scene.resolve(strict=True)
out = a.out.resolve()
if source.parent == out:
    p.error('Use a separate checkpoint directory, not the source asset directory')
source_hash = digest(source)
bpy.ops.wm.open_mainfile(filepath=str(source))
scene = bpy.context.scene
if scene.render.engine != 'CYCLES':
    raise ValueError('This recovery path is validated for the baked Cycles scenes')
if scene.render.fps_base != 1 or scene.frame_step != 1:
    raise ValueError('This recovery path requires an integer frame rate and frame step 1')
if bpy.data.libraries:
    raise ValueError('Linked libraries must be made local and packed before rendering')
for image in bpy.data.images:
    if image.source == 'FILE' and not image.packed_file:
        raise ValueError(f'Unpacked image: {image.name}. Pack the scene before rendering.')
    if image.source in {'MOVIE', 'SEQUENCE', 'TILED'}:
        raise ValueError(f'Unsupported external image source: {image.name}')
for font in bpy.data.fonts:
    if font.filepath != '<builtin>' and not font.packed_file:
        raise ValueError(f'Unpacked font: {font.name}')

width = max(2, int(scene.render.resolution_x * scene.render.resolution_percentage / 100 * a.scale / 2) * 2)
height = max(2, int(scene.render.resolution_y * scene.render.resolution_percentage / 100 * a.scale / 2) * 2)
scene.render.resolution_x, scene.render.resolution_y = width, height
scene.render.resolution_percentage = 100
if a.samples is not None:
    scene.cycles.samples = a.samples
devices = []
cp = bpy.context.preferences.addons['cycles'].preferences
try:
    cp.compute_device_type = 'METAL'
    cp.refresh_devices()
    for device in cp.devices:
        device.use = device.type == 'METAL'
        if device.use:
            devices.append(device.name)
except (TypeError, RuntimeError):
    pass
scene.cycles.device = 'GPU' if devices else 'CPU'
scene.cycles.denoising_use_gpu = bool(devices)
scene.render.use_persistent_data = True
scene.render.image_settings.file_format = 'PNG'
scene.render.image_settings.color_mode = 'RGB'
scene.render.image_settings.color_depth = '8'
scene.render.image_settings.compression = 15
scene.render.use_file_extension = True
scene.render.use_overwrite = True
scene.render.use_placeholder = False
start, end = scene.frame_start, scene.frame_end
signature = {
    'source_sha256': source_hash, 'renderer_sha256': digest(__file__),
    'blender': bpy.app.version_string, 'build': bpy.app.build_hash.decode(),
    'width': width, 'height': height, 'start': start, 'end': end,
    'fps': scene.render.fps, 'samples': scene.cycles.samples,
    'devices': devices or ['CPU'], 'format': 'PNG RGB8 scene color transform',
}
rendered = []
with FrameStore(out, signature) as store:
    expected = list(range(start, end + 1))
    reused = [frame for frame in expected if store.valid(frame)]
    missing = [frame for frame in expected if frame not in reused]
    planned = missing[:a.limit] if a.limit is not None else missing
    print(f'CHECKPOINTS: {len(reused)} reusable, {len(missing)} missing, {len(planned)} scheduled', flush=True)

    # Bound runs to a single frame so disk reserve is checked before each.
    # Cycles persistent data keeps the expensive scene data between calls.
    for frame in planned:
        if shutil.disk_usage(out).free < a.min_free_gib * 1024**3:
            raise RuntimeError('Free disk space is below the configured reserve')
        scene.frame_set(frame)
        pending = out / f'.pending_{os.getpid()}_{frame:06d}.png'
        scene.render.filepath = str(pending)
        result = bpy.ops.render.render(write_still=True)
        if 'CANCELLED' in result:
            raise RuntimeError(f'Render did not complete frame {frame}')
        store.commit(frame, pending)
        rendered.append(frame)
        print(f'CHECKPOINT SAVED {frame}/{end}', flush=True)
    complete = all(store.valid(frame) for frame in expected)
    report = {'complete': complete, 'reused': reused, 'rendered': rendered,
              'missing': [frame for frame in expected if not store.valid(frame)],
              'source_sha256': source_hash, 'signature': signature}
    if complete:
        temporary = out / f'.render.{os.getpid()}.encoding.mp4'
        try:
            subprocess.run([
                a.ffmpeg, '-hide_banner', '-loglevel', 'error', '-y',
                '-threads', '4', '-filter_threads', '1', '-framerate', str(scene.render.fps),
                '-start_number', str(start), '-i', str(out / 'frame_%06d.png'),
                '-frames:v', str(len(expected)), '-an',
                '-vf', 'scale=out_color_matrix=bt709:out_range=tv,format=yuv420p',
                '-c:v', 'libx264', '-preset', 'medium', '-crf', '14', '-threads', '4',
                '-color_primaries', 'bt709', '-color_trc', 'iec61966-2-1',
                '-colorspace', 'bt709', '-movflags', '+faststart', '-map_metadata', '-1',
                str(temporary),
            ], check=True)
            probe = json.loads(subprocess.check_output([
                a.ffprobe, '-v', 'error', '-threads', '2', '-count_frames',
                '-show_streams', '-show_format', '-of', 'json', str(temporary),
            ]))
            video = probe['streams'][0]
            if (len(probe['streams']) != 1 or int(video['nb_read_frames']) != len(expected)
                    or Fraction(video['avg_frame_rate']) != scene.render.fps
                    or (video['width'], video['height']) != (width, height)
                    or abs(float(probe['format']['duration']) - len(expected) / scene.render.fps) > 0.01):
                raise ValueError('Encoded sequence does not match the frame ledger')
            os.replace(temporary, out / 'render.raw.mp4')
        finally:
            temporary.unlink(missing_ok=True)
        report['video_sha256'] = digest(out / 'render.raw.mp4')
        report['video'] = 'render.raw.mp4'
    atomic_json(out / 'recovery-report.json', report)
print('RECOVERY COMPLETE' if complete else 'CHECKPOINT BATCH COMPLETE; sequence remains incomplete', flush=True)
