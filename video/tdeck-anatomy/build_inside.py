"""Refine visible enclosure internals in a separate packed v4 master."""
import bpy, bmesh, hashlib, json, math
from pathlib import Path
from mathutils import Vector, Matrix

HERE = Path(__file__).resolve().parent
OUT = HERE/'out/inside'
OUT.mkdir(parents=True, exist_ok=True)
SOURCE = HERE/'out/macro/tdeck-plus-v3.blend'
bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
D = bpy.data
scene = bpy.context.scene
before = set(D.objects.keys())

def material(name, color, roughness, metallic=0):
    m = D.materials.new(name)
    m.use_nodes = True
    p = m.node_tree.nodes['Principled BSDF']
    p.inputs['Base Color'].default_value = (*color, 1)
    p.inputs['Roughness'].default_value = roughness
    p.inputs['Metallic'].default_value = metallic
    return m

def adopt(ob, parent):
    ob.parent = parent
    ob.matrix_parent_inverse = Matrix.Identity(4)
    ob['source'] = 'FCC internal photographs 8633124 / 8633125'
    ob['accuracy'] = 'Visible enclosure detail; small dimensions and radii estimated'
    return ob

def bevel(ob, radius):
    mod = ob.modifiers.new('Edge radius', 'BEVEL')
    mod.width = radius
    mod.segments = 4
    mod = ob.modifiers.new('Weighted normals', 'WEIGHTED_NORMAL')
    mod.keep_sharp = True

def box(name, center, size, mat, parent, radius=.00005):
    me = D.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1)
    for v in bm.verts:
        v.co = Vector(tuple(v.co[i]*size[i] for i in range(3)))
    bm.to_mesh(me)
    bm.free()
    ob = D.objects.new(name, me)
    scene.collection.objects.link(ob)
    ob.location = center
    me.materials.append(mat)
    adopt(ob, parent)
    if radius:
        bevel(ob, min(radius, min(size)*.2))
    return ob

def ring(name, center, width, height, radius, inset, depth, mat, parent):
    """Closed rounded rectangular ring, facing +Z, with no filled center."""
    def outline(w, h, r):
        pts = []
        for cx, cy, start in [(w/2-r,h/2-r,0),(-w/2+r,h/2-r,90),
                              (-w/2+r,-h/2+r,180),(w/2-r,-h/2+r,270)]:
            for i in range(12):
                angle = math.radians(start+i*90/12)
                pts.append((cx+r*math.cos(angle), cy+r*math.sin(angle)))
        return pts
    outer = outline(width, height, radius)
    inner = outline(width-2*inset, height-2*inset, max(.00005,radius-inset))
    n = len(outer)
    verts = [(x,y,z) for z in [-depth/2,depth/2] for path in [outer,inner] for x,y in path]
    faces = []
    for i in range(n):
        j = (i+1)%n
        faces.extend([(i,j,n+j,n+i),(2*n+i,3*n+i,3*n+j,2*n+j),
                      (i,2*n+i,2*n+j,j),(n+i,n+j,3*n+j,3*n+i)])
    me = D.meshes.new(name)
    me.from_pydata(verts, [], faces)
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    assert bm.calc_volume(signed=True) > 0
    bm.to_mesh(me)
    bm.free()
    ob = D.objects.new(name, me)
    scene.collection.objects.link(ob)
    ob.location = center
    me.materials.append(mat)
    adopt(ob, parent)
    bevel(ob, min(.000035, depth/4))
    return ob

foil = D.materials['Plus · pouch foil'] if 'Plus · pouch foil' in D.materials else D.objects['Battery · pouch core'].data.materials[0]
metal = D.materials['Plus · brushed nickel']
solder = D.materials['Plus · solder']
rubber = material('Inside · speaker surround', (.013,.017,.018), .62)
patch_metal = material('Inside · patch metallization', (.56,.56,.48), .54, .45)
patch_ceramic = material('Inside · terracotta ceramic', (.34,.15,.09), .72)
seam = material('Inside · pouch seal seam', (.36,.37,.34), .40, .75)
gold = D.materials['Plus · plated RF contact']
battery = D.objects['battery']
rear = D.objects['back_shell']
BC = Vector((.0005,.006,-.0029))

# Two folded seal lips per side; deterministic, subtle edge relief. The pouch's
# main envelope and photographed print stay unchanged.
for side in (-1,1):
    for face in (-1,1):
        box('Battery · rolled seal '+str(side)+' '+str(face),
            BC+Vector((side*.02525,0,face*.00155)), (.00040,.0695,.00030), foil, battery)
    box('Battery · seal compression '+str(side), BC+Vector((side*.02552,0,0)),
        (.00014,.0688,.0019), seam, battery, .000025)
box('Battery · lower crimp lip', BC+Vector((0,-.03522,.00158)),
    (.0495,.00032,.00028), foil, battery)

# Map the visible amber terminal film from the same source photo. This does
# not infer circuitry beneath it or alter the image's pixels.
corners = [(BC.x-.025,BC.y+.0375,BC.z+.00175),
           (BC.x+.025,BC.y+.0375,BC.z+.00175),
           (BC.x+.025,BC.y+.0345,BC.z+.00175),
           (BC.x-.025,BC.y+.0345,BC.z+.00175)]
me = D.meshes.new('Battery terminal film photograph')
me.from_pydata(corners, [], [(0,1,2,3)])
me.update()
ob = D.objects.new('Battery · terminal film surface', me)
scene.collection.objects.link(ob)
adopt(ob, battery)
photo = D.materials['FCC photograph · battery'].copy()
photo.name = 'Inside · photographed terminal film'
photo.node_tree.nodes['Principled BSDF'].inputs['Roughness'].default_value = .39
photo.node_tree.nodes['Principled BSDF'].inputs['Metallic'].default_value = .15
me.materials.append(photo)
im = next(n.image for n in photo.node_tree.nodes if n.type=='TEX_IMAGE')
pixels = [(568,771),(568,477),(598,477),(598,771)]
uv = me.uv_layers.new(name='Original FCC pixels')
for loop in me.loops:
    x,y = pixels[loop.vertex_index]
    uv.data[loop.index].uv = (x/im.size[0],1-y/im.size[1])
# +Z orientation, matching the existing printed face.
for poly in me.polygons:
    if poly.normal.z < 0:
        poly.flip()

# The photograph shows a metallic surround and a dark recessed diaphragm.
speaker = D.objects['Rear speaker']
SC = Vector((0,-.044,-.0057))
D.objects.remove(D.objects['Speaker · metal rim'], do_unlink=True)
ring('Speaker · rounded metal rim', SC+Vector((0,0,.0018)),
     .0097,.016,.00115,.00045,.0004,metal,speaker)
ring('Speaker · compliant surround', SC+Vector((0,0,.00203)),
     .00855,.0148,.00115,.00042,.00017,rubber,speaker)
diaphragm = D.objects['Speaker · diaphragm']
diaphragm.data.materials[0] = rubber
diaphragm.scale.x = .94
diaphragm.scale.y = .94

# Ceramic patch sits upright in the existing rear bracket; its active face
# points +Y. The underside and hidden feed electronics remain unmodeled.
patch = D.objects['GNSS · ceramic patch in rear bracket']
D.objects['GNSS patch ceramic'].data.materials[0] = patch_ceramic
D.objects['GNSS patch metallization'].data.materials[0] = patch_metal
D.objects.remove(D.objects['GNSS patch central feed'], do_unlink=True)
bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=16, radius=1,
                                   location=(0,.05405,.0005))
feed = bpy.context.object
feed.name = 'GNSS patch · solder feed'
feed.scale = (.00105,.00019,.00105)
feed.data.materials.append(solder)
adopt(feed, patch)
for poly in feed.data.polygons:
    poly.use_smooth = True
box('GNSS patch · board edge', (0,.05002,.0005), (.014,.00015,.014),
    D.materials['Plus · laminate'], patch, .000025)
for name in ['GNSS coax','GNSS coax · snap plug']:
    # The unplugged antenna and its complete cable move as one assembly.
    ob = D.objects[name]
    matrix = ob.matrix_world.copy()
    ob.parent = patch
    ob.matrix_world = matrix

anchors = json.loads(scene['anatomy_anchors'])
anchors['PATCH'] = {'group':patch.name,'point':[0,.05415,.0005]}
anchors['SPK'] = {'group':'back_shell','point':list(SC+Vector((0,0,.00225)))}
anchors['COVER'] = {'group':'back_shell','point':[0,0,-.005]}
scene['anatomy_anchors'] = json.dumps(anchors)
scene['anatomy_version'] = 'inside-v4'
scene['accuracy'] = 'FCC M10Q variant in approved exterior; small geometry and lead paths photo-derived and approximate.'
for ob in [D.objects['Device'],D.objects['board'],rear,battery]:
    ob['anatomy_version'] = 'inside-v4'
for im in D.images:
    if im.source=='FILE' and not im.packed_file:
        im.pack()
bpy.context.view_layer.update()
manifest = {'version':'inside-v4','source_blend_sha256':hashlib.sha256(SOURCE.read_bytes()).hexdigest(),
            'original_meshes':59,'mesh_count':sum(o.type=='MESH' for o in scene.objects),
            'curves':sum(o.type=='CURVE' for o in scene.objects),
            'added_objects':sorted(set(D.objects.keys())-before),
            'anchors':anchors,'accuracy':scene['accuracy']}
(OUT/'model-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'tdeck-plus-v4.blend'),compress=True)
print('INSIDE MASTER BUILT',manifest['mesh_count'],'meshes',flush=True)
