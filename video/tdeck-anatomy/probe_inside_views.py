"""Measure which camera elevations expose the patch's center feed."""
import bpy, json, math, sys
from pathlib import Path
from mathutils import Vector
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from inside_motion import assembly_pose
bpy.ops.wm.open_mainfile(filepath=str(HERE/'out/inside/tdeck-plus-v4.blend'))
for name,pose in assembly_pose(1).items():
    bpy.data.objects[name].location=pose['location']
    bpy.data.objects[name].rotation_euler=pose['rotation']
bpy.context.view_layer.update()
anchors=json.loads(bpy.context.scene['anatomy_anchors'])
record=anchors['PATCH']
target=bpy.data.objects[record['group']].matrix_world @ Vector(record['point'])
depsgraph=bpy.context.evaluated_depsgraph_get()
rows=[]
for yaw in [-155,-158,-163]:
    for pitch in range(10,61,2):
        y,p=math.radians(yaw),math.radians(pitch)
        direction=Vector((math.sin(y)*math.cos(p),math.sin(p),math.cos(y)*math.cos(p)))
        origin=target+direction*.18
        hit,location,normal,index,ob,matrix=bpy.context.scene.ray_cast(depsgraph,origin,-direction,distance=.182)
        distance=(location-origin).length if hit else None
        visible=not hit or ob.name.startswith('GNSS patch') or distance>=.1799
        rows.append({'yaw':yaw,'pitch':pitch,'visible':visible,'first_hit':ob.name if hit else None,
                     'distance_before_anchor_mm':round((.18-distance)*1000,3) if hit else None})
(HERE/'out/inside/view-probe.json').write_text(json.dumps(rows,indent=2)+'\n')
for yaw in [-155,-158,-163]:
    print('PATCH VISIBLE PITCHES',yaw,[r['pitch'] for r in rows if r['yaw']==yaw and r['visible']],flush=True)
