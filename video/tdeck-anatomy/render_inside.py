"""Render the enclosure study with deterministic poses and projected anchors."""
import argparse, json, math, sys
from pathlib import Path
import bpy
from mathutils import Vector, Matrix
from bpy_extras.object_utils import world_to_camera_view

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from inside_motion import DURATION, FPS, amount_at, assembly_pose, channel, antenna_pose, antenna_amount_at, smooth

p = argparse.ArgumentParser()
p.add_argument('aspect', choices=['16x9','9x16'])
p.add_argument('--scale', type=float, default=1)
p.add_argument('--stills')
p.add_argument('--samples', type=int, default=48)
p.add_argument('--engine', choices=['eevee','cycles'], default='eevee')
p.add_argument('--out', type=Path, default=HERE/'out/inside')
p.add_argument('--bake-only', action='store_true')
a = p.parse_args(sys.argv[sys.argv.index('--')+1:])
a.out.mkdir(parents=True, exist_ok=True)
D = bpy.data
scene = bpy.context.scene
cam = scene.camera
portrait = a.aspect=='9x16'
w,h = (1080,1920) if portrait else (1920,1080)
w,h = int(w*a.scale/2)*2,int(h*a.scale/2)*2
scene.render.resolution_x = w
scene.render.resolution_y = h
scene.render.resolution_percentage = 100
scene.render.engine = 'CYCLES' if a.engine=='cycles' else 'BLENDER_EEVEE_NEXT'
devices = []
if a.engine=='eevee':
    scene.eevee.taa_render_samples = a.samples
    scene.eevee.use_raytracing = True
else:
    scene.cycles.samples = a.samples
    scene.cycles.use_denoising = True
    try:
        cp = bpy.context.preferences.addons['cycles'].preferences
        cp.compute_device_type = 'METAL'
        cp.refresh_devices()
        for device in cp.devices:
            device.use = device.type=='METAL'
            if device.use:
                devices.append({'name':device.name,'type':device.type})
        if not devices:
            raise RuntimeError('No Metal device available')
        scene.cycles.device = 'GPU'
    except Exception:
        scene.cycles.device = 'CPU'
scene.render.use_persistent_data = True
scene.render.film_transparent = False
scene.render.use_motion_blur = True
scene.render.motion_blur_shutter = .30
# A little more rear fill keeps the black speaker surround legible in the cover.
# This belongs to the shot lighting; the reusable hardware master is unchanged.
D.objects['Rear fill'].data.energy = .70
scene.render.fps = FPS
scene.frame_start = 1
scene.frame_end = DURATION*FPS
cam.data.sensor_fit = 'HORIZONTAL'
cam.data.sensor_width = 36
cam.data.lens = 65
cam.data.shift_x = 0 if portrait else -.16
cam.data.shift_y = 0
(a.out/f'inside-{a.aspect}-render.settings.json').write_text(json.dumps({
    'engine':scene.render.engine,'samples':a.samples,'width':w,'height':h,
    'blender_version':bpy.app.version_string,'cycles_device':scene.cycles.device if a.engine=='cycles' else None,
    'devices':devices,'motion_blur_shutter':scene.render.motion_blur_shutter,
    'view_transform':scene.view_settings.view_transform,'look':scene.view_settings.look,
},indent=2)+'\n')
print('RENDER SETTINGS',a.engine,a.samples,devices,flush=True)
anchors = json.loads(scene['anatomy_anchors'])
groups = ['back_shell','antenna','battery','GNSS · ceramic patch in rear bracket']

def apply(amount):
    for name, pose in assembly_pose(amount,portrait=portrait).items():
        D.objects[name].location = pose['location']
        D.objects[name].rotation_euler = pose['rotation']
    bpy.context.view_layer.update()

def anchor(key):
    record = anchors[key]
    return D.objects[record['group']].matrix_world @ Vector(record['point'])

def aim(target, yaw, pitch, span):
    yaw,pitch = math.radians(yaw),math.radians(pitch)
    direction = Vector((math.sin(yaw)*math.cos(pitch),math.sin(pitch),math.cos(yaw)*math.cos(pitch)))
    distance = span*(w/h)/(36/65)
    cam.location = Vector(target)+direction*distance
    f = (Vector(target)-cam.location).normalized()
    r = f.cross(Vector((0,1,0))).normalized()
    u = r.cross(f)
    cam.rotation_euler = Matrix(((r.x,u.x,-f.x),(r.y,u.y,-f.y),(r.z,u.z,-f.z))).to_euler()

# Frame the actual visible handset mesh bounds, excluding only the long whip.
fit_meshes = []
for ob in D.objects:
    if ob.type!='MESH' or ob.hide_render:
        continue
    parent = ob
    ancestors = []
    while parent:
        ancestors.append(parent.name)
        parent = parent.parent
    if 'Device' in ancestors and 'antenna' not in ancestors:
        fit_meshes.append(ob)

def overview():
    pts = [ob.matrix_world @ Vector(v) for ob in fit_meshes for v in ob.bound_box]
    lo = Vector([min(v[i] for v in pts) for i in range(3)])
    hi = Vector([max(v[i] for v in pts) for i in range(3)])
    target = (lo+hi)/2
    span = .24 if portrait else .18
    for _ in range(4):
        aim(target,-160,16,span)
        bpy.context.view_layer.update()
        pp = [world_to_camera_view(scene,cam,v) for v in pts]
        cx = .5 if portrait else .66
        ratio = max(max(abs(v.x-cx)/(.43 if portrait else .30) for v in pp),
                    max(abs(v.y-.5)/(.28 if portrait else .30) for v in pp))
        if ratio <= 1:
            break
        span *= ratio*1.02
    return target,span

def at(t):
    amount = amount_at(t)
    apply(amount)
    patch_pose = antenna_pose(antenna_amount_at(t))
    D.objects[groups[-1]].location = patch_pose['location']
    D.objects[groups[-1]].rotation_euler = patch_pose['rotation']
    bpy.context.view_layer.update()
    overall, full_span = overview()
    bat,patch,speaker = anchor('BAT'),anchor('PATCH'),anchor('SPK')
    # Targets are in moving assembly coordinates; annotations use the same data.
    targets = [(0,tuple(overall)),(2.7,tuple(overall)),(3.65,tuple(bat)),(6.25,tuple(bat)),
               (7.2,tuple(patch)),(9.7,tuple(patch)),(10.6,tuple(speaker)),(12.75,tuple(speaker)),
               (13.7,tuple(overall)),(15,tuple(overall))]
    bat_span,patch_span,speaker_span = (.17,.090,.085) if portrait else (.135,.055,.046)
    spans = [(0,full_span),(2.7,full_span),(3.65,bat_span),(6.25,bat_span*.98),
             (7.2,patch_span),(9.7,patch_span*.98),(10.6,speaker_span),(12.75,speaker_span*.98),
             (13.7,full_span),(15,full_span)]
    yaw = channel([(0,-160),(3.65,-162),(6.25,-165),(7.2,-155),(9.7,-158),
                   (10.6,-156),(12.75,-160),(13.7,-160)],t)
    pitch = channel([(0,16),(3.65,12),(6.25,10),(7.4,30),(9.7,28),
                     (10.6,20),(12.75,17),(13.7,16)],t)
    aim(channel(targets,t),yaw,pitch,channel(spans,t))
    bpy.context.view_layer.update()
    projected = {key:world_to_camera_view(scene,cam,anchor(key)) for key in anchors}
    sightlines = {}
    for key,start,end,prefix in [('BAT',3.85,6.25,'Battery'),('PATCH',7.45,9.7,'GNSS patch'),('SPK',10.65,12.75,'Speaker')]:
        if not start<=t<end:
            continue
        point = anchor(key)
        ray = point-cam.location
        distance = ray.length
        hit,location,normal,index,ob,matrix = scene.ray_cast(bpy.context.evaluated_depsgraph_get(),cam.location,ray.normalized(),distance=distance)
        visible = not hit or ob.name.startswith(prefix) or (location-cam.location).length>=distance-.0001
        sightlines[key] = {'visible':visible,'first_hit':ob.name if hit else None}
    return {'t':round(t,6),'amount':round(amount,6),
            'sightlines':sightlines,
            'anchors':{k:[round(v.x*w,3),round((1-v.y)*h,3)] for k,v in projected.items()}}

stem = f'inside-{a.aspect}-render'
if a.stills:
    scene.render.use_motion_blur = False
    scene.render.image_settings.file_format = 'PNG'
    frames = []
    for t in map(float,a.stills.split(',')):
        frames.append(at(t))
        scene.render.filepath = str(a.out/f'{stem}-{t:05.2f}.png')
        bpy.ops.render.render(write_still=True)
    (a.out/f'{stem}.stills.json').write_text(json.dumps({'shot':'inside','aspect':a.aspect,
        'width':w,'height':h,'fps':FPS,'frames':frames}))
else:
    frames = []
    for frame in range(1,DURATION*FPS+1):
        frames.append(at((frame-1)/FPS))
        for ob in [cam,*[D.objects[name] for name in groups]]:
            ob.keyframe_insert('location',frame=frame)
            ob.keyframe_insert('rotation_euler',frame=frame)
    for ob in [cam,*[D.objects[name] for name in groups]]:
        if ob.animation_data and ob.animation_data.action:
            for curve in ob.animation_data.action.fcurves:
                for key in curve.keyframe_points:
                    key.interpolation = 'LINEAR'
    view_checks = {}
    for fr in frames:
        for key,check in fr['sightlines'].items():
            assert check['visible'],('Occluded annotation',key,fr['t'],check)
            x,y = fr['anchors'][key]
            assert .08*w<x<.92*w and .20*h<y<.75*h,('Annotation outside clear area',key,fr['t'],x,y)
            view_checks[key] = view_checks.get(key,0)+1
    (a.out/f'{stem}.view-verification.json').write_text(json.dumps({
        'passed':True,'frames':len(frames),'clear_sightline_frames':view_checks,
        'scope':'Ray from camera to the annotation anchor and screen-space label region, for every active callout frame.',
    },indent=2)+'\n')
    (a.out/f'{stem}.timeline.json').write_text(json.dumps({'shot':'inside','aspect':a.aspect,
        'width':w,'height':h,'fps':FPS,'frames':frames}))
    scene.frame_set(1)
    scene.render.image_settings.file_format = 'FFMPEG'
    ff = scene.render.ffmpeg
    ff.format = 'MPEG4'
    ff.codec = 'H264'
    ff.constant_rate_factor = 'PERC_LOSSLESS'
    ff.ffmpeg_preset = 'GOOD'
    ff.audio_codec = 'NONE'
    scene.render.filepath = str(a.out/f'{stem}.raw.mp4')
    scene.render.use_file_extension = False
    bpy.ops.wm.save_as_mainfile(filepath=str(a.out/f'{stem}.blend'),compress=True)
    if not a.bake_only:
        bpy.ops.render.render(animation=True)
print('INSIDE DONE',stem,flush=True)
