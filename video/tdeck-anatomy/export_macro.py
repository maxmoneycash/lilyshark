"""Export the unanimated v3 master as a portable, assembled GLB."""
import bpy, json, struct, hashlib
from pathlib import Path
HERE=Path(__file__).resolve().parent;OUT=HERE/'out/macro'
bpy.ops.wm.open_mainfile(filepath=str(OUT/'tdeck-plus-v3.blend'))
root=bpy.data.objects['Device']
bpy.ops.object.select_all(action='DESELECT')
selected=[]
for ob in [root,*root.children_recursive]:
 if ob.type in {'MESH','CURVE','EMPTY'} and not ob.hide_render:
  ob.hide_set(False);ob.select_set(True);selected.append(ob.name)
# The reconstructed handset already uses Y as its vertical axis. Retain that
# coordinate convention rather than applying Blender's usual Z-to-Y rotation.
bpy.ops.export_scene.gltf(filepath=str(OUT/'tdeck-plus-v3.glb'),export_format='GLB',
 use_selection=True,export_apply=True,export_extras=True,export_yup=False,
 export_animations=False,export_cameras=False,export_lights=False)
blob=(OUT/'tdeck-plus-v3.glb').read_bytes()
magic,version,length=struct.unpack_from('<4sII',blob)
assert magic==b'glTF' and version==2 and length==len(blob)
json_length,kind=struct.unpack_from('<II',blob,12);assert kind==0x4e4f534a
asset=json.loads(blob[20:20+json_length])
assert len(asset['buffers'])==1 and 'uri' not in asset['buffers'][0]
assert all('bufferView' in im and 'uri' not in im for im in asset['images'])
assert not asset.get('animations')
names={node.get('name') for node in asset['nodes']}
assert {'Device','board','back_shell','battery','GNSS · MIA-M10Q daughterboard','MIA-M10Q package'}<=names
(OUT/'glb-export.json').write_text(json.dumps({'file':'tdeck-plus-v3.glb',
 'units':'meters','vertical_axis':'Y','pose':'assembled','selected_objects':len(selected),
 'source':'tdeck-plus-v3.blend','animations':False,'textures':'embedded',
 'accuracy':'FCC M10Q variant; photo-derived internal geometry, not fabrication CAD.',
 'sha256':hashlib.sha256(blob).hexdigest(),'bytes':len(blob),'nodes':len(asset['nodes']),
 'source_blend_sha256':hashlib.sha256((OUT/'tdeck-plus-v3.blend').read_bytes()).hexdigest(),
 'meshes':len(asset['meshes']),'embedded_images':len(asset['images']),
 'structural_validation_passed':True},indent=2)+'\n')
print('GLB EXPORTED',len(selected),'selected objects',flush=True)
