"""Check the rear-shell penetration and mirrored text found in visual review.

Run in Blender with the unanimated Plus master loaded. This is a local envelope
check, not certification of component, harness, or moving-part clearances.
"""
import bpy, json
from pathlib import Path
from mathutils import Vector

scene=bpy.context.scene
bpy.context.view_layer.update()
case=bpy.data.objects['Case back']
pack=bpy.data.objects['Battery · pouch core']
inverse=case.matrix_world.inverted()
corners=[pack.matrix_world @ Vector(v) for v in pack.bound_box]
back=min(p.z for p in corners)
rows=[]
for x in (-.022,-.011,0,.011,.022):
 for y in (-.026,-.01,.005,.025,.039):
  hit,point,normal,_=case.ray_cast(inverse @ Vector((x,y,.025)),inverse.to_3x3() @ Vector((0,0,-1)))
  if hit:
   floor=(case.matrix_world @ point).z
   rows.append({'x_mm':x*1000,'y_mm':y*1000,'gap_mm':round((back-floor)*1000,4)})
insert=bpy.data.objects['Tripod_Insert_Blind_End']
insert_front=max((insert.matrix_world @ Vector(v)).z for v in insert.bound_box)
orientations=[]
for name,facing in [('Battery · photographed label',1),('Backup cell stamped face',-1),('MIA-M10Q original markings',-1)]:
 ob=bpy.data.objects[name];mesh=ob.data;polygon=mesh.polygons[0]
 loops=list(polygon.loop_indices)[:3]
 points=[ob.matrix_world @ mesh.vertices[mesh.loops[i].vertex_index].co for i in loops]
 uv=[mesh.uv_layers.active.data[i].uv for i in loops]
 e1,e2=points[1]-points[0],points[2]-points[0]
 d1,d2=uv[1]-uv[0],uv[2]-uv[0]
 determinant=d1.x*d2.y-d2.x*d1.y
 tangent_u=(e1*d2.y-e2*d1.y)/determinant
 tangent_v=(e2*d1.x-e1*d2.x)/determinant
 facing_dot=tangent_u.cross(tangent_v).normalized().dot(Vector((0,0,facing)))
 orientations.append({'surface':name,'unmirrored_from_visible_side':facing_dot>.99})
report={
 'scope':'Battery rear plane versus 25 case-floor rays and tripod insert end; visible label UV orientation. Not a full collision or manufacturing audit.',
 'case_floor_samples':rows,
 'minimum_sampled_gap_mm':min(r['gap_mm'] for r in rows),
 'tripod_insert_gap_mm':round((back-insert_front)*1000,4),
 'photo_uv_handedness':orientations,
}
report['passed']=len(rows)==25 and report['minimum_sampled_gap_mm']>0 and report['tripod_insert_gap_mm']>0 and all(r['unmirrored_from_visible_side'] for r in orientations)
target=Path(bpy.data.filepath).parent/'fit-verification.json'
target.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report))
assert report['passed'], 'Battery clearance or photographed label orientation failed'
