"""A ten-second, full-assembly loop using the verified v4 hardware and motion."""
import argparse, hashlib, json, math, sys
from pathlib import Path
import bpy
from mathutils import Matrix, Vector
from bpy_extras.object_utils import world_to_camera_view

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from inside_motion import assembly_pose, channel

p = argparse.ArgumentParser()
p.add_argument('aspect', choices=['16x9', '9x16'])
p.add_argument('--source', type=Path, default=HERE/'out/inside/tdeck-plus-v4.blend')
p.add_argument('--out', type=Path, default=HERE/'out/teardown')
p.add_argument('--scale', type=float, default=1)
p.add_argument('--samples', type=int, default=64)
p.add_argument('--engine', choices=['cycles', 'eevee'], default='cycles')
p.add_argument('--stills')
p.add_argument('--bake-only', action='store_true')
a = p.parse_args(sys.argv[sys.argv.index('--')+1:])
assert a.source.exists(), 'Build the v4 master with inside_pipeline.py first.'
bpy.ops.wm.open_mainfile(filepath=str(a.source.resolve()))
a.out.mkdir(parents=True, exist_ok=True)
D = bpy.data
scene = bpy.context.scene
cam = scene.camera
portrait = a.aspect == '9x16'
w, h = (1080, 1920) if portrait else (1920, 1080)
w, h = int(w*a.scale/2)*2, int(h*a.scale/2)*2
scene.render.resolution_x, scene.render.resolution_y = w, h
scene.render.resolution_percentage = 100
scene.render.engine = 'CYCLES' if a.engine == 'cycles' else 'BLENDER_EEVEE_NEXT'
devices = []
if a.engine == 'cycles':
    scene.cycles.samples = a.samples
    scene.cycles.use_denoising = True
    try:
        cp = bpy.context.preferences.addons['cycles'].preferences
        cp.compute_device_type = 'METAL'
        cp.refresh_devices()
        for device in cp.devices:
            device.use = device.type == 'METAL'
            if device.use:
                devices.append({'name': device.name, 'type': device.type})
        scene.cycles.device = 'GPU' if devices else 'CPU'
    except Exception:
        scene.cycles.device = 'CPU'
    scene.cycles.denoiser = 'OPENIMAGEDENOISE'
    scene.cycles.denoising_use_gpu = bool(devices)
else:
    scene.eevee.taa_render_samples = a.samples
    scene.eevee.use_raytracing = True
scene.render.use_persistent_data = True
scene.render.use_motion_blur = True
scene.render.motion_blur_shutter = .30
scene.render.film_transparent = False
scene.render.fps = 30
scene.frame_start, scene.frame_end = 1, 300
D.objects['Rear fill'].data.energy = .70
cam.data.sensor_fit = 'HORIZONTAL'
cam.data.sensor_width = 36
cam.data.lens = 65
cam.data.shift_x = 0
cam.data.shift_y = -.025/(w/h) if portrait else 0
stem = f'teardown-{a.aspect}-render'
groups = ['back_shell', 'antenna', 'battery']

# Three rigid bounds cover the handset, rear enclosure and pouch. Using bounds
# in each assembly's local coordinates avoids projecting thousands of repeated
# mesh vertices on every frame, while conservatively including their leads.
buckets = {name: [] for name in ['Device', 'back_shell', 'battery']}
for ob in D.objects:
    if ob.type not in {'MESH', 'CURVE'} or ob.hide_render:
        continue
    ancestors = []
    parent = ob
    while parent:
        ancestors.append(parent.name)
        parent = parent.parent
    if 'Device' not in ancestors or 'antenna' in ancestors:
        continue
    name = next((name for name in ['battery', 'back_shell'] if name in ancestors), 'Device')
    local = D.objects[name].matrix_world.inverted() @ ob.matrix_world
    buckets[name].extend(local @ Vector(v) for v in ob.bound_box)
bounds = {}
for name, points in buckets.items():
    low = [min(v[i] for v in points) for i in range(3)]
    high = [max(v[i] for v in points) for i in range(3)]
    bounds[name] = [Vector((x, y, z)) for x in (low[0], high[0])
                    for y in (low[1], high[1]) for z in (low[2], high[2])]

def amount_at(t):
    opening = max(0, min(1, (t-.35)/3))
    closing = channel([(6.85, 1), (7.70, .70), (8.30, .50), (8.75, .17), (9.2, 0)], t)
    return opening*closing

def aim(target, yaw, pitch, span):
    yaw, pitch = math.radians(yaw), math.radians(pitch)
    direction = Vector((math.sin(yaw)*math.cos(pitch), math.sin(pitch), math.cos(yaw)*math.cos(pitch)))
    cam.location = target+direction*span*(w/h)/(36/65)
    f = (target-cam.location).normalized()
    r = f.cross(Vector((0, 1, 0))).normalized()
    u = r.cross(f)
    cam.rotation_euler = Matrix(((r.x, u.x, -f.x), (r.y, u.y, -f.y), (r.z, u.z, -f.z))).to_euler()

def at(t):
    amount = amount_at(t)
    for name, pose in assembly_pose(amount, portrait=portrait).items():
        D.objects[name].location = pose['location']
        D.objects[name].rotation_euler = pose['rotation']
    bpy.context.view_layer.update()
    points = [D.objects[name].matrix_world @ v for name, vertices in bounds.items() for v in vertices]
    low = Vector([min(v[i] for v in points) for i in range(3)])
    high = Vector([max(v[i] for v in points) for i in range(3)])
    target = (low+high)/2
    yaw = channel([(0, -160), (3.35, -160), (6.85, -154), (9.2, -160), (10, -160)], t)
    pitch = channel([(0, 16), (3.35, 16), (6.85, 18), (9.2, 16), (10, 16)], t)
    span = .22 if portrait else .16
    center_y, half_y = (.525, .29) if portrait else (.5, .275)
    for _ in range(6):
        aim(target, yaw, pitch, span)
        bpy.context.view_layer.update()
        projected = [world_to_camera_view(scene, cam, v) for v in points]
        ratio = max(max(abs(v.x-.5)/.43 for v in projected),
                    max(abs(v.y-center_y)/half_y for v in projected))
        if ratio <= 1:
            break
        span *= ratio*1.015
    assert ratio <= 1.001, ('Handset framing', t, ratio)
    assert all(v.z > 0 for v in projected), ('Behind camera', t)
    return {'t': round(t, 6), 'amount': round(amount, 6), 'anchors': {},
            'framing_ratio': round(ratio, 6),
            'camera': {'position': list(cam.location), 'rotation': list(cam.rotation_euler)},
            'pose': assembly_pose(amount, portrait=portrait)}

settings = {'engine': scene.render.engine, 'samples': a.samples, 'width': w, 'height': h,
            'fps': 30, 'duration': 10, 'devices': devices, 'blender_version': bpy.app.version_string,
            'source': str(a.source.resolve()), 'source_sha256': hashlib.sha256(a.source.read_bytes()).hexdigest(),
            'view_transform': scene.view_settings.view_transform, 'look': scene.view_settings.look,
            'denoising_use_gpu': scene.cycles.denoising_use_gpu if a.engine == 'cycles' else None,
            'motion_blur_shutter': scene.render.motion_blur_shutter}
(a.out/f'{stem}.settings.json').write_text(json.dumps(settings, indent=2)+'\n')
if a.stills:
    scene.render.use_motion_blur = False
    scene.render.image_settings.file_format = 'PNG'
    frames = []
    for t in map(float, a.stills.split(',')):
        frames.append(at(t))
        scene.render.filepath = str(a.out/f'{stem}-{t:05.2f}.png')
        bpy.ops.render.render(write_still=True)
    suffix = 'stills'
else:
    frames = []
    for frame in range(1, 301):
        frames.append(at((frame-1)/30))
        for ob in [cam, *[D.objects[name] for name in groups]]:
            ob.keyframe_insert('location', frame=frame)
            ob.keyframe_insert('rotation_euler', frame=frame)
    for ob in [cam, *[D.objects[name] for name in groups]]:
        for curve in ob.animation_data.action.fcurves:
            for key in curve.keyframe_points:
                key.interpolation = 'LINEAR'
    assert frames[0]['camera'] == frames[-1]['camera'], 'Loop camera does not match'
    assert frames[0]['pose'] == frames[-1]['pose'], 'Loop pose does not match'
    (a.out/f'{stem}.view-verification.json').write_text(json.dumps({
        'passed': True, 'frames_checked': 300, 'maximum_framing_ratio': max(f['framing_ratio'] for f in frames),
        'loop_pose_and_camera_match': True,
        'scope': 'Conservative rigid bounds of the complete handset and its leads; the long whip alone is excluded from framing.'
    }, indent=2)+'\n')
    scene.frame_set(1)
    scene.render.image_settings.file_format = 'FFMPEG'
    ff = scene.render.ffmpeg
    ff.format, ff.codec = 'MPEG4', 'H264'
    ff.constant_rate_factor = 'PERC_LOSSLESS'
    ff.ffmpeg_preset = 'GOOD'
    ff.audio_codec = 'NONE'
    scene.render.filepath = str(a.out/f'{stem}.raw.mp4')
    scene.render.use_file_extension = False
    bpy.ops.wm.save_as_mainfile(filepath=str(a.out/f'{stem}.blend'), compress=True)
    suffix = 'timeline'
(a.out/f'{stem}.{suffix}.json').write_text(json.dumps({
    'shot': 'teardown', 'aspect': a.aspect, 'width': w, 'height': h, 'fps': 30, 'frames': frames}))
if not a.stills and not a.bake_only:
    result = bpy.ops.render.render(animation=True)
    if 'CANCELLED' in result:
        raise RuntimeError('Teardown render cancelled; do not finish a partial film.')
print('TEARDOWN DONE', stem, flush=True)
