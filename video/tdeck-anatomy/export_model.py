"""Export a packed anatomy master to self-contained GLB, preserving Y-up."""
import argparse, bpy, hashlib, json, struct, sys
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument('model', type=Path)
a = p.parse_args(sys.argv[sys.argv.index('--')+1:])
model = a.model.resolve()
bpy.ops.wm.open_mainfile(filepath=str(model))
root = bpy.data.objects['Device']
bpy.ops.object.select_all(action='DESELECT')
selected = []
for ob in [root,*root.children_recursive]:
    if ob.type in {'MESH','CURVE','EMPTY'} and not ob.hide_render:
        ob.hide_set(False)
        ob.select_set(True)
        selected.append(ob.name)
target = model.with_suffix('.glb')
bpy.ops.export_scene.gltf(filepath=str(target),export_format='GLB',use_selection=True,
    export_apply=True,export_extras=True,export_yup=False,export_animations=False,
    export_cameras=False,export_lights=False)
blob = target.read_bytes()
magic,version,length = struct.unpack_from('<4sII',blob)
assert magic==b'glTF' and version==2 and length==len(blob)
json_length,kind = struct.unpack_from('<II',blob,12)
assert kind==0x4e4f534a
asset = json.loads(blob[20:20+json_length])
assert len(asset['buffers'])==1 and 'uri' not in asset['buffers'][0]
assert all('bufferView' in image and 'uri' not in image for image in asset['images'])
assert not asset.get('animations')
names = {node.get('name') for node in asset['nodes']}
assert {'Device','board','back_shell','battery','Rear speaker','GNSS · ceramic patch in rear bracket'} <= names
anchors = json.loads(asset['scenes'][0]['extras']['anatomy_anchors'])
for key in ['U1','U0','GPS','BAT','PATCH','SPK']:
    assert anchors[key]['group'] in names
report = {'file':target.name,'units':'meters','vertical_axis':'Y','pose':'assembled',
    'selected_objects':len(selected),'source':model.name,'animations':False,'textures':'embedded',
    'accuracy':'FCC M10Q variant; photo-derived internal geometry, not fabrication CAD.',
    'sha256':hashlib.sha256(blob).hexdigest(),'bytes':len(blob),'nodes':len(asset['nodes']),
    'source_blend_sha256':hashlib.sha256(model.read_bytes()).hexdigest(),
    'meshes':len(asset['meshes']),'embedded_images':len(asset['images']),
    'structural_validation_passed':True}
(target.parent/'glb-export.json').write_text(json.dumps(report,indent=2)+'\n')
print('GLB EXPORTED',target,len(blob),flush=True)
