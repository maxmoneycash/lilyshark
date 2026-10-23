"""Check staged front-layer clearance using conservative assembly bounds."""
import json,sys
from pathlib import Path
import bpy
from mathutils import Vector

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from front_motion import assembly_pose
OUT=HERE/'out/front'
bpy.ops.wm.open_mainfile(filepath=str(OUT/'tdeck-plus-v5.blend'))
D=bpy.data
buckets={name:[] for name in ['front_controls','display','stationary']}
for ob in D.objects:
    if ob.type not in {'MESH','CURVE'} or ob.hide_render:continue
    names=[];parent=ob
    while parent:names.append(parent.name);parent=parent.parent
    if 'Device' not in names or 'antenna' in names:continue
    group=next((name for name in ['front_controls','display'] if name in names),'stationary')
    buckets[group].extend(ob.matrix_world @ Vector(v) for v in ob.bound_box)
bounds={name:([min(v[i] for v in points) for i in range(3)],
              [max(v[i] for v in points) for i in range(3)]) for name,points in buckets.items()}
records=[]
for portrait in [False,True]:
    front_gap=[];display_gap=[];between=[]
    for i in range(1501):
        t=i/100
        poses=assembly_pose(t,portrait)
        fz=poses['front_controls']['location'][2]
        dz=poses['display']['location'][2]
        if t>=1.2:
            gap=bounds['front_controls'][0][2]+fz-bounds['stationary'][1][2]
            assert gap>.001,('Front layer lateral clearance',t,gap)
            front_gap.append(gap)
        if t>=2:
            gap=bounds['display'][0][2]+dz-bounds['stationary'][1][2]
            assert gap>.001,('Display lateral clearance',t,gap)
            display_gap.append(gap)
        if t>=1.25:
            gap=bounds['front_controls'][0][2]+fz-bounds['display'][1][2]-dz
            assert gap>.001,('Moving layers',t,gap)
            between.append(gap)
    records.append({'format':'9x16' if portrait else '16x9','poses_checked':1501,
                    'front_lateral_clearance_mm':min(front_gap)*1000,
                    'display_lateral_clearance_mm':min(display_gap)*1000,
                    'moving_layer_separation_mm':min(between)*1000})
report={'passed':True,'checks':records,'rest_bounds_m':bounds,
        'scope':'Conservative Z envelopes after each initial axial withdrawal. Original seated/interlocking geometry is preserved; this is not a full swept-triangle collision audit.'}
(OUT/'motion-verification.json').write_text(json.dumps(report,indent=2)+'\n')
print('FRONT MOTION',json.dumps(records),flush=True)
