"""Render deterministic anatomy shots. Invoke with Blender; see README."""
import argparse, json, math, sys
from pathlib import Path
import bpy
from mathutils import Vector, Matrix
from bpy_extras.object_utils import world_to_camera_view

HERE=Path(__file__).resolve().parent
p=argparse.ArgumentParser();p.add_argument('shot',choices=['assembly','board','plus','macro']);p.add_argument('aspect',choices=['16x9','9x16'])
p.add_argument('--scale',type=float,default=1);p.add_argument('--stills');p.add_argument('--samples',type=int,default=32)
p.add_argument('--engine',choices=['eevee','cycles'],default='eevee');p.add_argument('--out',type=Path,default=HERE/'out')
a=p.parse_args(sys.argv[sys.argv.index('--')+1:])
a.out.mkdir(parents=True,exist_ok=True)
D=bpy.data;scene=bpy.context.scene;cam=scene.camera;rig=D.objects['Device'];portrait=a.aspect=='9x16'
w,h=(1080,1920) if portrait else (1920,1080);w=int(w*a.scale/2)*2;h=int(h*a.scale/2)*2
scene.render.resolution_x=w;scene.render.resolution_y=h;scene.render.resolution_percentage=100
scene.render.engine='CYCLES' if a.engine=='cycles' else 'BLENDER_EEVEE_NEXT'
if a.engine=='eevee':
 scene.eevee.taa_render_samples=a.samples;scene.eevee.use_raytracing=True
else:
 scene.cycles.samples=a.samples;scene.cycles.use_denoising=True
 try:
  cp=bpy.context.preferences.addons['cycles'].preferences;cp.compute_device_type='METAL';cp.refresh_devices()
  for d in cp.devices:d.use=d.type=='METAL'
  scene.cycles.device='GPU'
 except Exception:scene.cycles.device='CPU'
scene.render.use_persistent_data=True;scene.render.film_transparent=False
scene.render.use_motion_blur=True;scene.render.motion_blur_shutter=.35
frame_count=450 if a.shot=='macro' else 360
scene.render.fps=30;scene.frame_start=1;scene.frame_end=frame_count
cam.data.sensor_fit='HORIZONTAL';cam.data.sensor_width=36;cam.data.lens=65
cam.data.shift_x=0 if portrait else -.10
cam.data.shift_y=0
# Rebuild pure transforms at any time; no accumulated rotations or render-order dependence.
offsets={
 'back_shell':(.100,-.005,-.035), 'front_frame':(-.035,.004,.065),
 'acrylic':(-.010,.009,.095), 'display':(-.005,.003,.043),
 'keyboard':(-.005,-.012,.023), 'trackball':(-.005,0,.025),
 'board':(0,0,0), 'antenna':(0,.025,0),
}
delays={'acrylic':0,'back_shell':.06,'front_frame':.12,'display':.18,'trackball':.24,'keyboard':.30,'antenna':.36,'board':0}
if 'battery' in D.objects:offsets['battery']=(0,0,0)
def clamp(v):return max(0,min(1,v))
def smooth(v):v=clamp(v);return v*v*(3-2*v)
def power(v):return 1-(1-clamp(v))**4
def lerp(a,b,t):return a+(b-a)*t

def channel(keys,t):
 if t<=keys[0][0]:return keys[0][1]
 for (ta,va),(tb,vb) in zip(keys,keys[1:]):
  if t<=tb:return lerp(va,vb,smooth((t-ta)/(tb-ta)))
 return keys[-1][1]

def aim(target,yaw,pitch,span):
 yaw,pitch=math.radians(yaw),math.radians(pitch)
 direction=Vector((math.sin(yaw)*math.cos(pitch),math.sin(pitch),math.cos(yaw)*math.cos(pitch)))
 distance=span*(w/h)/(36/65)
 cam.location=Vector(target)+direction*distance
 f=(Vector(target)-cam.location).normalized();r=f.cross(Vector((0,1,0))).normalized();u=r.cross(f)
 cam.rotation_euler=Matrix(((r.x,u.x,-f.x),(r.y,u.y,-f.y),(r.z,u.z,-f.z))).to_euler()

for group in offsets:
 if a.shot=='board' and group!='board':
  for o in D.objects[group].children_recursive:o.hide_render=True
# Camera targets sit on the actual registered packages, with y-up matching the photograph.
sx=.069592/406;sy=.100907/594
anchor=lambda px,py,z:(.03545-(px-526)*sx,.045441-(py-255)*sy,z)
anchors={'U1':anchor(721,350,-.001),'U5':anchor(790,468,.0005),'U0':anchor(826,764,-.0008),'PCB':anchor(730,555,.002)}
assembly_anchors=json.loads(scene.get('anatomy_anchors','{}'))
fit_meshes=[o for o in D.objects if o.type=='MESH' and not o.hide_render and o.parent!=D.objects['antenna']
            and (o.get('source')=='Approved v5 CAD/photo reconstruction' or o.name.startswith(('PCB ·','LCD ·','Battery ·','Battery lead')))]

def fit_assembly(yaw,pitch,span):
 bpy.context.view_layer.update()
 pts=[o.matrix_world @ Vector(v) for o in fit_meshes for v in o.bound_box]
 lo=Vector([min(p[i] for p in pts) for i in range(3)]);hi=Vector([max(p[i] for p in pts) for i in range(3)])
 target=(lo+hi)/2
 aim(target,yaw,pitch,span)
 # Frame handset assemblies, deliberately allowing the long antenna tip to leave frame.
 for _ in range(3):
  bpy.context.view_layer.update()
  pp=[world_to_camera_view(scene,cam,v) for v in pts]
  cx=.5 if portrait else .6
  ratio=max(max(abs(v.x-cx)/(.42 if portrait else .34) for v in pp),max(abs(v.y-.5)/.30 for v in pp))
  if ratio<=1:break
  cam.location=target+(cam.location-target)*(ratio*1.025)

def at(t):
 if a.shot=='macro':
  for name in offsets:
   D.objects[name].location=(0,0,0);D.objects[name].rotation_euler=(0,0,0)
  shell=power((t-.35)/1.10)*(1-smooth((t-13.35)/1.05))
  pack=power((t-.55)/1.10)*(1-smooth((t-13.1)/1.05))
  # Withdraw the occluding assemblies beyond the macro field, keeping the
  # original front chassis behind the board as a spatial reference.
  # Lift normal to the board before any lateral travel. On return the
  # battery seats first, then the cover. Avoid diagonal travel through rims.
  shell_slide=smooth((shell-.35)/.65);pack_slide=smooth((pack-.35)/.65)
  D.objects['back_shell'].location=(.16*shell_slide,-.025*shell_slide,-.050*clamp(shell/.35))
  D.objects['antenna'].location=D.objects['back_shell'].location
  D.objects['battery'].location=(-.12*pack_slide,-.015*pack_slide,-.026*clamp(pack/.35))
  # Check the measured rear-floor plane while the two X envelopes overlap.
  # This is a plane/envelope check, not a full swept-mesh collision audit.
  if abs(D.objects['battery'].location.x-D.objects['back_shell'].location.x)<.0616:
   gap=.00138+D.objects['battery'].location.z-D.objects['back_shell'].location.z
   assert gap>=.001379, ('Battery crosses rear floor',t,gap)
  points={k:Vector(v['point']) for k,v in assembly_anchors.items()}
  overall=Vector((0,.002,0))
  targets=[(0,overall),(.75,overall),(2.05,points['U1']),(5.75,points['U1']),
           (6.6,points['U0']),(9.65,points['U0']),(10.4,points['GPS']),
           (12.9,points['GPS']),(14.4,overall),(15,overall)]
  target=channel(targets,t)
  spans=([(0,.245),(.75,.245),(2.05,.074),(5.75,.071),(6.6,.068),(9.65,.065),
          (10.4,.053),(12.9,.051),(14.4,.245),(15,.245)] if portrait else
         [(0,.170),(.75,.170),(2.05,.046),(5.75,.043),(6.6,.043),(9.65,.041),
          (10.4,.032),(12.9,.030),(14.4,.170),(15,.170)])
  yaw=channel([(0,-156),(.75,-156),(2.05,-165),(5.75,-170),(6.6,-168),(9.65,-174),
               (10.4,-162),(12.9,-167),(14.4,-156),(15,-156)],t)
  pitch=channel([(0,13),(2.05,11),(5.75,9),(6.6,10),(9.65,7),(10.4,14),(12.9,11),(14.4,13)],t)
  cam.data.shift_x=0 if portrait else -.16
  aim(target,yaw,pitch,channel(spans,t))
  phase=0 if t<2.05 else 1 if t<6 else 2 if t<10 else 3 if t<13 else 4
 elif a.shot=='plus':
  for name in offsets:
   D.objects[name].location=(0,0,0);D.objects[name].rotation_euler=(0,0,0)
  close=1-smooth((t-9)/2.25)
  shell=power((t-1)/1.35)*close;power_pack=power((t-1.35)/1.5)*close
  shell_offset=Vector((.012,-.145,-.045) if portrait else (.145,0,-.045))
  battery_offset=Vector((-.052,-.050,-.065) if portrait else (.073,.004,-.055))
  D.objects['back_shell'].location=shell_offset*shell
  D.objects['antenna'].location=shell_offset*shell
  shell_turn=math.radians(205)*smooth((t-1.65)/1.5)*close
  D.objects['back_shell'].rotation_euler.y=shell_turn
  D.objects['antenna'].rotation_euler.y=shell_turn
  # Splay the long whip away from the board in the stacked portrait layout.
  shell_tilt=math.radians(-18)*smooth((t-1.65)/1.5)*close if portrait else 0
  D.objects['back_shell'].rotation_euler.z=shell_tilt
  D.objects['antenna'].rotation_euler.z=shell_tilt
  D.objects['battery'].location=battery_offset*power_pack
  D.objects['battery'].rotation_euler.y=math.pi*power_pack
  yaw=channel([(0,-155),(1,-155),(3,-162),(5.5,-162),(8.8,-145),(11.3,-155)],t)
  pitch=channel([(0,14),(3,18),(5.5,18),(8.8,12),(11.3,14)],t)
  span=channel([(0,.175),(1,.175),(3,.205),(9,.205),(11.3,.175)],t)
  fit_assembly(yaw,pitch,span*(1.65 if portrait else .85))
  phase=0 if t<1 else 1 if t<2.2 else 2 if t<5.5 else 3 if t<9 else 4
 elif a.shot=='assembly':
  for name,offset in offsets.items():
   e=power((t-1-delays[name])/1.35)*(1-smooth((t-9)/2.1))
   if name=='back_shell':
    offset=(.015,-.120,-.035) if portrait else (channel([(0,-.090),(4.2,-.090),(7,.100)],t),-.005,-.035)
   D.objects[name].location=Vector(offset)*e
  yaw=channel([(0,-31),(1,-35),(4.2,-46),(7,-149),(9,-157),(11.1,-31),(11.5,-29),(12,-29)],t)
  pitch=channel([(0,15),(4,18),(7,13),(9,12),(11.1,15)],t)
  span=channel([(0,.175),(1,.175),(2.8,.240),(4.2,.240),(7,.230),(9,.230),(11.1,.175)],t)
  if portrait:span*=1.75
  else:span*=.82
  fit_assembly(yaw,pitch,span)
  # Stable phase captions are composited later, outside the 3D render.
  phase=0 if t<1 else 1 if t<4.2 else 2 if t<7 else 3 if t<9 else 4
 else:
  for name in offsets:D.objects[name].location=(0,0,0)
  fy=channel([(0,-.005),(2.0,-.005),(3.2,.025),(5.2,.025),(6.6,-.031),(9,-.031),(10.5,-.005)],t)
  fx=channel([(0,0),(2,0),(3.2,.002),(5.2,.002),(6.6,-.012),(9,-.012),(10.5,0)],t)
  span=channel([(0,.140),(2,.136),(3.2,.078),(5.2,.075),(6.6,.075),(9,.072),(10.5,.140)],t)
  if portrait:span*=1.7
  yaw=channel([(0,194),(2,192),(5,188),(8,182),(10.5,194),(12,194)],t)
  aim((fx,fy,0),yaw,channel([(0,10),(6,5),(11.4,10),(12,10)],t),span)
  phase=0 if t<2.6 else 1 if t<5.8 else 2 if t<9.7 else 3
 bpy.context.view_layer.update()
 pts={key:world_to_camera_view(scene,cam,Vector(pos)) for key,pos in anchors.items()}
 for key,record in assembly_anchors.items():
  pts[key]=world_to_camera_view(scene,cam,D.objects[record['group']].matrix_world @ Vector(record['point']))
 return {'t':round(t,6),'phase':phase,'anchors':{k:[round(v.x*w,3),round((1-v.y)*h,3)] for k,v in pts.items()}}

stem=f'{a.shot}-{a.aspect}-render'
if a.stills:
 scene.render.use_motion_blur=False;scene.render.image_settings.file_format='PNG'
 frames=[]
 for t in map(float,a.stills.split(',')):
  frames.append(at(t));scene.render.filepath=str(a.out/f'{stem}-{t:05.2f}.png');bpy.ops.render.render(write_still=True)
 (a.out/f'{stem}.stills.json').write_text(json.dumps({'shot':a.shot,'aspect':a.aspect,'width':w,'height':h,'fps':30,'frames':frames}))
 print('STILLS DONE',stem)
else:
 frames=[]
 for frame in range(1,frame_count+1):
  frames.append(at((frame-1)/30))
  for ob in (cam,*[D.objects[n] for n in offsets]):
   ob.keyframe_insert('location',frame=frame);ob.keyframe_insert('rotation_euler',frame=frame)
 for ob in (cam,*[D.objects[n] for n in offsets]):
  if ob.animation_data and ob.animation_data.action:
   for curve in ob.animation_data.action.fcurves:
    for key in curve.keyframe_points:key.interpolation='LINEAR'
 (a.out/f'{stem}.timeline.json').write_text(json.dumps({'shot':a.shot,'aspect':a.aspect,'width':w,'height':h,'fps':30,'frames':frames}))
 if a.shot=='macro':
  (a.out/f'{stem}.motion-validation.json').write_text(json.dumps({'passed':True,'frames_checked':len(frames),
   'scope':'Rear-floor plane separation while battery/case X envelopes overlap; normal lift before lateral travel. Not a full swept-mesh collision audit.',
   'minimum_allowed_plane_gap_mm':1.379,'shell_lift_mm':50,'battery_lift_mm':26,'battery_seats_before_cover':True},indent=2)+'\n')
 scene.frame_set(1);scene.render.image_settings.file_format='FFMPEG'
 ff=scene.render.ffmpeg;ff.format='MPEG4';ff.codec='H264';ff.constant_rate_factor='PERC_LOSSLESS';ff.ffmpeg_preset='GOOD';ff.audio_codec='NONE'
 scene.render.filepath=str(a.out/f'{stem}.raw.mp4');scene.render.use_file_extension=False
 # Save the fully animated variant for further editing and rendering without the script.
 bpy.ops.wm.save_as_mainfile(filepath=str(a.out/f'{stem}.blend'),compress=True)
 bpy.ops.render.render(animation=True)
 print('RENDER DONE',stem)
