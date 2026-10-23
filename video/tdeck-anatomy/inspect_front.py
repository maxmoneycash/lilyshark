"""Read-only inventory of the current master for front-side reconstruction."""
import json
from pathlib import Path
import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
OUT = HERE/'out/front'
OUT.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=str(HERE/'out/inside/tdeck-plus-v4.blend'))
bpy.context.view_layer.update()
records = []
for name in ['front_frame', 'acrylic', 'display', 'keyboard', 'trackball', 'board']:
    root = bpy.data.objects[name]
    for ob in root.children_recursive:
        if ob.type not in {'MESH', 'CURVE'}:
            continue
        if name == 'board' and ob.name not in ['PCB · Plus photographed substrate', 'USB-C port', 'PCB mechanical envelope']:
            continue
        points = [ob.matrix_world @ Vector(v) for v in ob.bound_box]
        records.append({'group': name, 'name': ob.name, 'hidden': ob.hide_render,
                        'min_mm': [min(v[i] for v in points)*1000 for i in range(3)],
                        'max_mm': [max(v[i] for v in points)*1000 for i in range(3)],
                        'vertices': len(ob.data.vertices) if ob.type == 'MESH' else None})
(OUT/'source-inventory.json').write_text(json.dumps(records, indent=2)+'\n')
print('FRONT INVENTORY', len(records), flush=True)
