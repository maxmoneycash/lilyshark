"""Render front-board geometry proofs without changing the packed master."""
import json, math
from pathlib import Path
import bpy
from mathutils import Matrix, Vector

HERE = Path(__file__).resolve().parent
OUT = HERE/'out/front/proof'
OUT.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=str(HERE/'out/front/tdeck-plus-v5.blend'))
scene=bpy.context.scene
D=bpy.data
cam=scene.camera
for ob in D.objects:
    if ob.type not in {'MESH','CURVE'}:continue
    parents=[]
    p=ob
    while p:
        parents.append(p.name);p=p.parent
    if 'Device' in parents and 'board' not in parents:ob.hide_render=True
scene.render.engine='BLENDER_EEVEE_NEXT'
scene.eevee.taa_render_samples=24
scene.eevee.use_raytracing=True
scene.render.use_motion_blur=False
scene.render.resolution_x=1200
scene.render.resolution_y=1500
scene.render.resolution_percentage=100
scene.render.image_settings.file_format='PNG'
cam.data.type='ORTHO'
cam.data.shift_x=cam.data.shift_y=0
D.objects['Rear fill'].data.energy=.7

def aim(point,yaw,pitch,span):
    yaw,pitch=math.radians(yaw),math.radians(pitch)
    direction=Vector((math.sin(yaw)*math.cos(pitch),math.sin(pitch),math.cos(yaw)*math.cos(pitch)))
    cam.location=Vector(point)+direction*.35
    f=(Vector(point)-cam.location).normalized()
    r=f.cross(Vector((0,1,0))).normalized();u=r.cross(f)
    cam.rotation_euler=Matrix(((r.x,u.x,-f.x),(r.y,u.y,-f.y),(r.z,u.z,-f.z))).to_euler()
    cam.data.ortho_scale=span

anchors=json.loads(scene['anatomy_anchors'])
for name,target,yaw,pitch,span in [
    ('board',(0,-.005,.004),0,0,.145),
    ('display',anchors['LCD_FPC']['point'],18,15,.034),
    ('touch',anchors['TOUCH_FPC']['point'],18,15,.028),
    ('trackball',anchors['TRACKBALL_INPUT']['point'],18,15,.033)]:
    aim(target,yaw,pitch,span)
    scene.render.filepath=str(OUT/f'front-{name}.png')
    bpy.ops.render.render(write_still=True)
print('FRONT SURFACE PROOFS COMPLETE',flush=True)
