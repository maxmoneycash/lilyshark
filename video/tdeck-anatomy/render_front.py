"""Render the front-board study with projected, visibility-checked annotations."""
import argparse,hashlib,json,math,sys
from pathlib import Path
import bpy
from mathutils import Matrix,Vector
from bpy_extras.object_utils import world_to_camera_view

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from front_motion import DURATION,FPS,GROUPS,assembly_pose
from inside_motion import channel

p=argparse.ArgumentParser()
p.add_argument('aspect',choices=['16x9','9x16'])
p.add_argument('--out',type=Path,default=HERE/'out/front')
p.add_argument('--scale',type=float,default=1)
p.add_argument('--samples',type=int,default=64)
p.add_argument('--engine',choices=['cycles','eevee'],default='cycles')
p.add_argument('--stills')
p.add_argument('--bake-only',action='store_true')
a=p.parse_args(sys.argv[sys.argv.index('--')+1:])
SOURCE=HERE/'out/front/tdeck-plus-v5.blend'
bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
a.out.mkdir(parents=True,exist_ok=True)
D=bpy.data;scene=bpy.context.scene;cam=scene.camera
portrait=a.aspect=='9x16'
w,h=(1080,1920) if portrait else (1920,1080)
w,h=int(w*a.scale/2)*2,int(h*a.scale/2)*2
scene.render.resolution_x=w;scene.render.resolution_y=h
scene.render.resolution_percentage=100
scene.render.engine='CYCLES' if a.engine=='cycles' else 'BLENDER_EEVEE_NEXT'
devices=[]
if a.engine=='cycles':
    scene.cycles.samples=a.samples
    scene.cycles.use_denoising=True
    scene.cycles.denoiser='OPENIMAGEDENOISE'
    cp=bpy.context.preferences.addons['cycles'].preferences
    try:
        cp.compute_device_type='METAL';cp.refresh_devices()
        for device in cp.devices:
            device.use=device.type=='METAL'
            if device.use:devices.append({'name':device.name,'type':device.type})
    except Exception:
        pass
    scene.cycles.device='GPU' if devices else 'CPU'
    scene.cycles.denoising_use_gpu=bool(devices)
else:
    scene.eevee.taa_render_samples=a.samples
    scene.eevee.use_raytracing=True
scene.render.use_persistent_data=True
scene.render.use_motion_blur=True
scene.render.motion_blur_shutter=.30
scene.render.fps=FPS
scene.frame_start=1;scene.frame_end=DURATION*FPS
D.objects['Rear fill'].data.energy=.70
cam.data.type='PERSP'
cam.data.sensor_fit='HORIZONTAL';cam.data.sensor_width=36;cam.data.lens=65
cam.data.shift_x=0 if portrait else -.16
cam.data.shift_y=0
anchors=json.loads(scene['anatomy_anchors'])
focuses=[('LCD_FPC',3.7,6.5,'Display socket'),
         ('TOUCH_FPC',7.2,9.9,'Touch socket'),
         ('TRACKBALL_INPUT',10.5,13.2,'Trackball')]

# Rigid assembly bounds keep framing inexpensive and deterministic.
buckets={name:[] for name in ['Device',*GROUPS]}
for ob in D.objects:
    if ob.type not in {'MESH','CURVE'} or ob.hide_render:continue
    names=[];parent=ob
    while parent:names.append(parent.name);parent=parent.parent
    if 'Device' not in names or 'antenna' in names:continue
    group=next((name for name in GROUPS if name in names),'Device')
    local=D.objects[group].matrix_world.inverted() @ ob.matrix_world
    buckets[group].extend(local @ Vector(v) for v in ob.bound_box)
bounds={}
for name,points in buckets.items():
    low=[min(v[i] for v in points) for i in range(3)]
    high=[max(v[i] for v in points) for i in range(3)]
    bounds[name]=[Vector((x,y,z)) for x in (low[0],high[0])
                  for y in (low[1],high[1]) for z in (low[2],high[2])]

def anchor(key):
    record=anchors[key]
    return D.objects[record['group']].matrix_world @ Vector(record['point'])

def aim(point,yaw,pitch,span):
    point=Vector(point);yaw=math.radians(yaw);pitch=math.radians(pitch)
    direction=Vector((math.sin(yaw)*math.cos(pitch),math.sin(pitch),math.cos(yaw)*math.cos(pitch)))
    cam.location=point+direction*span*(w/h)/(36/65)
    f=(point-cam.location).normalized();r=f.cross(Vector((0,1,0))).normalized();u=r.cross(f)
    cam.rotation_euler=Matrix(((r.x,u.x,-f.x),(r.y,u.y,-f.y),(r.z,u.z,-f.z))).to_euler()

def overview():
    points=[D.objects[name].matrix_world @ v for name,values in bounds.items() for v in values]
    low=Vector([min(v[i] for v in points) for i in range(3)])
    high=Vector([max(v[i] for v in points) for i in range(3)])
    target=(low+high)/2
    span=.25 if portrait else .18
    for _ in range(6):
        aim(target,24,14,span)
        bpy.context.view_layer.update()
        projected=[world_to_camera_view(scene,cam,v) for v in points]
        cx=.5 if portrait else .66
        ratio=max(max(abs(v.x-cx)/(.43 if portrait else .30) for v in projected),
                  max(abs(v.y-.5)/(.28 if portrait else .30) for v in projected))
        if ratio<=1:break
        span*=ratio*1.02
    assert ratio<=1.001,('Assembly framing',ratio)
    return target,span

def at(t):
    for name,pose in assembly_pose(t,portrait).items():
        D.objects[name].location=pose['location']
        D.objects[name].rotation_euler=pose['rotation']
    bpy.context.view_layer.update()
    overall,full_span=overview()
    display,touch,trackball=[anchor(key) for key in ['LCD_FPC','TOUCH_FPC','TRACKBALL_INPUT']]
    targets=[(0,tuple(overall)),(2.9,tuple(overall)),(3.7,tuple(display)),(6.5,tuple(display)),
             (7.2,tuple(touch)),(9.9,tuple(touch)),(10.5,tuple(trackball)),(13.2,tuple(trackball)),
             (14.2,tuple(overall)),(15,tuple(overall))]
    # Enough of the real board remains around each component to retain context.
    ds,ts,bs=(.069,.058,.070) if portrait else (.045,.036,.045)
    spans=[(0,full_span),(2.9,full_span),(3.7,ds),(6.5,ds*.98),
           (7.2,ts),(9.9,ts*.98),(10.5,bs),(13.2,bs*.98),
           (14.2,full_span),(15,full_span)]
    yaw=channel([(0,24),(3.7,16),(6.5,12),(7.2,16),(9.9,12),(10.5,16),(13.2,12),(14.2,24)],t)
    pitch=channel([(0,14),(3.7,16),(6.5,13),(7.2,17),(9.9,14),(10.5,16),(13.2,13),(14.2,14)],t)
    aim(channel(targets,t),yaw,pitch,channel(spans,t))
    bpy.context.view_layer.update()
    projected={key:world_to_camera_view(scene,cam,anchor(key)) for key,_,_,_ in focuses}
    sightlines={}
    for key,start,end,prefix in focuses:
        if not start<=t<end:continue
        point=anchor(key);ray=point-cam.location;distance=ray.length
        hit,location,normal,index,ob,matrix=scene.ray_cast(
            bpy.context.evaluated_depsgraph_get(),cam.location,ray.normalized(),distance=distance)
        visible=not hit or ob.name.startswith(prefix) or (location-cam.location).length>=distance-.0001
        sightlines[key]={'visible':visible,'first_hit':ob.name if hit else None}
    return {'t':round(t,6),'pose':assembly_pose(t,portrait),'sightlines':sightlines,
            'anchors':{k:[round(v.x*w,3),round((1-v.y)*h,3)] for k,v in projected.items()}}

stem=f'front-{a.aspect}-render'
(a.out/f'{stem}.settings.json').write_text(json.dumps({
    'engine':scene.render.engine,'samples':a.samples,'width':w,'height':h,'fps':FPS,'duration':DURATION,
    'blender_version':bpy.app.version_string,'devices':devices,
    'denoising_use_gpu':scene.cycles.denoising_use_gpu if a.engine=='cycles' else None,
    'source_sha256':hashlib.sha256(SOURCE.read_bytes()).hexdigest(),
    'view_transform':scene.view_settings.view_transform,'look':scene.view_settings.look,
    'motion_blur_shutter':scene.render.motion_blur_shutter},indent=2)+'\n')
if a.stills:
    scene.render.use_motion_blur=False
    scene.render.image_settings.file_format='PNG'
    frames=[]
    for t in map(float,a.stills.split(',')):
        frames.append(at(t));scene.render.filepath=str(a.out/f'{stem}-{t:05.2f}.png')
        bpy.ops.render.render(write_still=True)
    suffix='stills'
else:
    frames=[]
    for frame in range(1,DURATION*FPS+1):
        frames.append(at((frame-1)/FPS))
        for ob in [cam,*[D.objects[name] for name in GROUPS]]:
            ob.keyframe_insert('location',frame=frame);ob.keyframe_insert('rotation_euler',frame=frame)
    for ob in [cam,*[D.objects[name] for name in GROUPS]]:
        for curve in ob.animation_data.action.fcurves:
            for key in curve.keyframe_points:key.interpolation='LINEAR'
    checks={}
    for fr in frames:
        for key,check in fr['sightlines'].items():
            assert check['visible'],('Occluded annotation',key,fr['t'],check)
            x,y=fr['anchors'][key]
            assert .08*w<x<.92*w and .20*h<y<.75*h,('Annotation framing',key,fr['t'],x,y)
            checks[key]=checks.get(key,0)+1
    (a.out/f'{stem}.view-verification.json').write_text(json.dumps({
        'passed':True,'frames':len(frames),'clear_sightline_frames':checks,
        'scope':'Camera-to-anchor rays on every active annotation frame; full-assembly bounds at the overview camera.'},indent=2)+'\n')
    scene.frame_set(1)
    scene.render.image_settings.file_format='FFMPEG'
    ff=scene.render.ffmpeg;ff.format='MPEG4';ff.codec='H264'
    ff.constant_rate_factor='PERC_LOSSLESS';ff.ffmpeg_preset='GOOD';ff.audio_codec='NONE'
    scene.render.filepath=str(a.out/f'{stem}.raw.mp4');scene.render.use_file_extension=False
    bpy.ops.wm.save_as_mainfile(filepath=str(a.out/f'{stem}.blend'),compress=True)
    suffix='timeline'
(a.out/f'{stem}.{suffix}.json').write_text(json.dumps({
    'shot':'front','aspect':a.aspect,'width':w,'height':h,'fps':FPS,'frames':frames}))
if not a.stills and not a.bake_only:
    result=bpy.ops.render.render(animation=True)
    if 'CANCELLED' in result:
        raise RuntimeError('Front render cancelled; do not finish a partial film.')
print('FRONT RENDER COMPLETE',stem,flush=True)
