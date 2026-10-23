"""Verify the approved 59 meshes survive the animation-master build unchanged."""
import bpy, hashlib, json, struct, argparse, sys
from pathlib import Path
from mathutils import Matrix
HERE=Path(__file__).resolve().parent
studio=Path.home()/'Downloads/lilyshark-assets/3d/tdeck_studio.blend'
p=argparse.ArgumentParser();p.add_argument('--model',type=Path,default=HERE/'out/tdeck-anatomy-v1.blend');p.add_argument('--studio',type=Path,default=studio)
a=p.parse_args(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else [])
studio=a.studio
def mesh_record(o):
 h=hashlib.sha256()
 for v in o.data.vertices:h.update(struct.pack('<3f',*v.co))
 for p in o.data.polygons:h.update(struct.pack('<I',len(p.vertices)));h.update(struct.pack('<'+'I'*len(p.vertices),*p.vertices))
 return {'geometry':h.hexdigest(),'matrix':[x for row in o.matrix_world for x in row],'materials':[m.name for m in o.data.materials]}
bpy.ops.wm.open_mainfile(filepath=str(studio));bpy.data.objects['TDECK'].matrix_world=Matrix.Identity(4);bpy.context.view_layer.update()
source={o.name:mesh_record(o) for o in bpy.data.collections['TDeck'].all_objects if o.type=='MESH'}
bpy.ops.wm.open_mainfile(filepath=str(a.model));bpy.context.view_layer.update()
errors=[]
for name,old in source.items():
 new=mesh_record(bpy.data.objects[name])
 if old['geometry']!=new['geometry']:errors.append(name+': geometry changed')
 if old['materials']!=new['materials']:errors.append(name+': material slots changed')
 if max(abs(a-b) for a,b in zip(old['matrix'],new['matrix']))>1e-7:errors.append(name+': placement changed')
report={'original_meshes_checked':len(source),'geometry_and_placement_unchanged':not errors,'errors':errors,'scope':'Original mesh positions/topology, material slot names and rest transforms. New illustrative components are not fabrication-verified.'}
(a.model.parent/'model-verification.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report))
if errors:raise RuntimeError(errors)
