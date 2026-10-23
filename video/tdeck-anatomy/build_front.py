"""Add photographed front-board detail to a separate v5 master.

Pixels remain unchanged. A smooth landmark registration maps the FCC photograph
onto the established mechanical envelope; it is not fabrication metrology.
"""
import hashlib
import json
import math
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

HERE = Path(__file__).resolve().parent
OUT = HERE/'out/front'
REF = HERE/'out/plus/references/pcb-front.png'
SOURCE = HERE/'out/inside/tdeck-plus-v4.blend'
OUT.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
D = bpy.data
scene = bpy.context.scene
before = set(D.objects.keys())
board = D.objects['board']
root = D.objects.new('Front PCB · photographed controls', None)
scene.collection.objects.link(root)
root.parent = board
Z = .00387

front_controls = D.objects.new('front_controls', None)
scene.collection.objects.link(front_controls)
front_controls.parent = D.objects['Device']
for name in ['front_frame', 'acrylic', 'keyboard', 'trackball']:
    ob = D.objects[name]
    world_matrix = ob.matrix_world.copy()
    ob.parent = front_controls
    ob.matrix_world = world_matrix

# Existing rear registration defines the shared board envelope in metres.
def rear(px, py):
    return (.03545-(py-260)*.069592/600, .045441-(1260-px)*.100907/860)

# Clockwise outline correspondences and five shared apertures.
# Record all control points so the estimated registration can
# be reviewed or replaced with measured fabrication data later.
rear_outline = [(1261,270),(1254,859),(575,846),(493,835),(453,819),
                (426,784),(409,724),(402,653),(402,486),(410,401),
                (427,328),(453,283),(490,260),(541,254)]
front_outline = [(1235,842),(1238,250),(560,228),(478,234),(438,252),
                 (402,288),(382,343),(373,413),(365,593),(371,683),
                 (383,754),(409,795),(449,818),(499,826)]
# Stay four source pixels inside the photographic edge. This prevents the
# green work mat from leaking onto the laminate at uncertain boundary pixels.
front_outline = [tuple(np.asarray(p)+(np.asarray((805,538))-p)*
                       (4/np.linalg.norm(np.asarray((805,538))-p))) for p in front_outline]
controls = [{'kind':'outline', 'photo':p, 'world':rear(*r)}
            for p,r in zip(front_outline,rear_outline)]
for p,r in [((510,261),(526,806)),((625,405),(652,668)),((801,257),(817,831))]:
    controls.append({'kind':'shared aperture', 'photo':p, 'world':rear(*r)})
for p,r in [((725,538),(754,546)),((795,539),(822,546))]:
    controls.append({'kind':'switch mounting aperture', 'photo':p, 'world':rear(*r)})

class Registration:
    """Deterministic thin-plate spline with normalized control coordinates."""
    def __init__(self, source, destination):
        self.points = np.asarray(source, dtype=float)
        delta = self.points[:,None,:]-self.points[None,:,:]
        r2 = np.sum(delta*delta, axis=2)
        kernel = r2*np.log(np.maximum(r2, 1e-20))
        affine = np.column_stack([np.ones(len(source)), self.points])
        system = np.block([[kernel, affine],[affine.T, np.zeros((3,3))]])
        targets = np.vstack([destination, np.zeros((3,2))])
        self.weights = np.linalg.solve(system, targets)
    def __call__(self, point):
        point = np.asarray(point, dtype=float)
        r2 = np.sum((self.points-point)**2, axis=1)
        basis = np.r_[r2*np.log(np.maximum(r2,1e-20)),1,point]
        return basis @ self.weights

photo_points = np.asarray([c['photo'] for c in controls])/1000
world_points = np.asarray([c['world'] for c in controls])*10
photo_to_world = Registration(photo_points, world_points)
world_to_photo = Registration(world_points, photo_points)
def pos(px,py,z=Z):
    x,y = photo_to_world((px/1000,py/1000))/10
    return Vector((x,y,z))
def pixels(co):
    target = np.asarray((co.x*10,co.y*10))
    point = world_to_photo(target)
    # The separately fitted reverse spline is only an initial estimate. Solve
    # the forward map so raised components and their photograph share the same
    # coordinates even where the registration is locally nonlinear.
    for _ in range(10):
        value = photo_to_world(point)
        error = value-target
        if np.linalg.norm(error)<1e-10:break
        epsilon = 1e-6
        jacobian = np.column_stack([(photo_to_world(point+axis)-value)/epsilon
                                   for axis in [(epsilon,0),(0,epsilon)]])
        point -= np.linalg.solve(jacobian,error)
    assert np.linalg.norm(photo_to_world(point)-target)<1e-7
    return point*1000

image = D.images.load(str(REF), check_existing=True)
image.pack()
def material(name, color, rough=.5, metallic=0):
    mat = D.materials.new(name)
    mat.use_nodes = True
    shader = mat.node_tree.nodes['Principled BSDF']
    shader.inputs['Base Color'].default_value = (*color,1)
    shader.inputs['Roughness'].default_value = rough
    shader.inputs['Metallic'].default_value = metallic
    return mat
photo = material('Front · original FCC photograph',(.03,.03,.03),.58,.08)
tex = photo.node_tree.nodes.new('ShaderNodeTexImage')
tex.image = image
uvnode = photo.node_tree.nodes.new('ShaderNodeUVMap')
uvnode.uv_map = 'FCC front registration'
photo.node_tree.links.new(uvnode.outputs['UV'], tex.inputs['Vector'])
photo.node_tree.links.new(tex.outputs['Color'],photo.node_tree.nodes['Principled BSDF'].inputs['Base Color'])
mats = {'resin':D.materials['Plus · package resin'],
        'ivory':D.materials['Plus · connector polymer'],
        'solder':D.materials['Plus · solder'],
        'gold':D.materials['Plus · plated RF contact'],
        'metal':D.materials['Plus · brushed nickel'],
        'switch':material('Front · amber switch actuator',(.66,.51,.015),.49)}

def adopt(ob, parent=root):
    ob.parent = parent
    ob.matrix_parent_inverse = Matrix.Identity(4)
    ob['source'] = 'FCC front-board photograph, exhibits 8633124 / 8633125'
    ob['accuracy'] = 'Photograph-registered visible detail; small heights and dimensions estimated'
    return ob

def bevel(ob,width):
    modifier = ob.modifiers.new('Manufactured edge','BEVEL')
    modifier.width = width
    modifier.segments = 3
    modifier = ob.modifiers.new('Corner normals','WEIGHTED_NORMAL')
    modifier.keep_sharp = True

# A separate, subdivided surface preserves the existing substrate and rear UVs.
substrate = D.objects['PCB · Plus photographed substrate']
verts = [substrate.matrix_local @ v.co for v in substrate.data.vertices]
faces = [tuple(p.vertices) for p in substrate.data.polygons if p.normal.z>.5]
mesh = D.meshes.new('Front photograph surface')
mesh.from_pydata(verts,[],faces)
bm = bmesh.new()
bm.from_mesh(mesh)
bmesh.ops.delete(bm,geom=[v for v in bm.verts if not v.link_faces],context='VERTS')
bmesh.ops.triangulate(bm,faces=list(bm.faces))
bmesh.ops.subdivide_edges(bm,edges=list(bm.edges),cuts=2,use_grid_fill=True)
bmesh.ops.triangulate(bm,faces=list(bm.faces))
for vertex in bm.verts:
    vertex.co.z = Z+.000018
bm.to_mesh(mesh)
bm.free()
mesh.update()
cap = D.objects.new('PCB · front photograph surface',mesh)
scene.collection.objects.link(cap)
adopt(cap)
mesh.materials.append(photo)
uv = mesh.uv_layers.new(name='FCC front registration')
registered_pixels = [pixels(vertex.co) for vertex in mesh.vertices]
for loop in mesh.loops:
    px,py = registered_pixels[loop.vertex_index]
    uv.data[loop.index].uv = (px/image.size[0],1-py/image.size[1])

# Blocks follow the local image axes. Their corners are mapped individually,
# avoiding an invented exact connector pitch in the photographic reconstruction.
def box(name,cx,cy,w,h,height,kind='resin',base=Z,parent=root):
    corners = [(cx-w/2,cy-h/2),(cx+w/2,cy-h/2),
               (cx+w/2,cy+h/2),(cx-w/2,cy+h/2)]
    vertices = [pos(x,y,z) for z in (base,base+height) for x,y in corners]
    polygons = [(3,2,1,0),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)]
    me = D.meshes.new(name)
    me.from_pydata(vertices,[],polygons)
    bm = bmesh.new();bm.from_mesh(me)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    bm.to_mesh(me);bm.free()
    ob = D.objects.new(name,me);scene.collection.objects.link(ob)
    adopt(ob,parent);me.materials.append(mats[kind]);bevel(ob,min(.00006,height*.15))
    return ob

def face(name,cx,cy,w,h,z):
    corners = [(cx-w/2,cy-h/2),(cx+w/2,cy-h/2),
               (cx+w/2,cy+h/2),(cx-w/2,cy+h/2)]
    me = D.meshes.new(name)
    me.from_pydata([pos(x,y,z) for x,y in corners],[],[(0,1,2,3)])
    me.update()
    if me.polygons[0].normal.z<0:me.polygons[0].flip()
    ob = D.objects.new(name,me);scene.collection.objects.link(ob);adopt(ob)
    me.materials.append(photo)
    uv = me.uv_layers.new(name='FCC front registration')
    for loop in me.loops:
        x,y = corners[loop.vertex_index]
        uv.data[loop.index].uv = (x/image.size[0],1-y/image.size[1])
    return ob

# Open connector housings, dark latches, and the visible row of contacts.
for label,cx,cy,w,h,pins in [('Display',1037,406,100,34,18),('Touch',898,558,67,46,6)]:
    box(label+' socket · floor',cx,cy,w,h,.00022,'resin')
    box(label+' socket · front wall',cx,cy+h/2-3,w,6,.00115,'ivory')
    for side in (-1,1):
        box(label+' socket · side '+str(side),cx+side*(w/2-3),cy,6,h,.0013,'ivory')
        box(label+' socket · solder foot '+str(side),cx+side*(w/2+2),cy,7,10,.0003,'solder')
    box(label+' socket · latch',cx,cy-h/2+4,w-12,8,.00042,'resin',Z+.00085)
    for i in range(pins):
        x = cx+(i-(pins-1)/2)*(w-17)/pins
        box(label+f' socket · contact {i+1:02}',x,cy-2,(w-17)/pins*.48,h-12,.00025,'gold',Z+.00024)

# The centered actuator and surrounding packages are visible in the filing.
switch_frame = box('Trackball · switch metal frame',761,541,85,37,.00045,'metal')
for px,py in [(725,538),(795,539)]:
    bpy.ops.mesh.primitive_cylinder_add(vertices=48, radius=.00048,
                                       depth=.003, location=pos(px,py,Z))
    cutter = bpy.context.object
    bpy.context.view_layer.objects.active = switch_frame
    modifier = switch_frame.modifiers.new('Observed mounting hole','BOOLEAN')
    modifier.operation = 'DIFFERENCE';modifier.object = cutter
    bpy.ops.object.modifier_apply(modifier=modifier.name)
    D.objects.remove(cutter,do_unlink=True)
box('Trackball · switch dark seat',761,541,36,34,.0002,'resin',Z+.00045)
bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=16, radius=1,location=pos(761,541,Z+.00102))
actuator = bpy.context.object
actuator.name = 'Trackball · amber center switch'
actuator.scale = (.0018,.0018,.00058)
actuator.data.materials.append(mats['switch']);adopt(actuator)
for poly in actuator.data.polygons:poly.use_smooth=True
for name,cx,cy in [('UZ1',728,568),('UZ2',793,570),('UZ3',792,506),('UZ4',728,507)]:
    box('Trackball · '+name+' body',cx,cy,15,17,.00065)
    for side in (-1,1):
        count = 3 if side==1 else 2
        for i in range(count):
            box('Trackball · '+name+f' lead {side}/{i}',cx+side*9,cy+(i-(count-1)/2)*5,
                5,3,.00026,'solder')
# Sparse populated passives only where the photograph supports their position.
for i,(cx,cy,w,h) in enumerate([(1004,367,10,18),(1027,365,8,17),(1040,366,8,17),
                               (1051,366,8,17),(1094,420,9,17),(886,523,8,12),
                               (899,522,8,12),(913,523,8,12),(929,526,10,17),
                               (709,508,8,14),(707,568,8,14),(813,515,11,8),(814,562,9,14)]):
    box(f'Front passive {i+1:02}',cx,cy,w,h,.0004,'ivory')
    # Small package tops have no legible markings in this photograph. Use
    # physical materials instead of lifting blurred surrounding silkscreen.
    for side in (-1,1):
        box(f'Front passive {i+1:02} termination {side}',cx,cy+side*h*.36,
            w,h*.22,.00042,'solder')

anchors = json.loads(scene['anatomy_anchors'])
for key,pixel,height in [('LCD_FPC',(1037,405),.0013),('TOUCH_FPC',(898,558),.00135),
                         ('TRACKBALL_INPUT',(761,541),.00165)]:
    anchors[key] = {'group':'board','point':list(pos(*pixel,Z+height))}
scene['anatomy_anchors'] = json.dumps(anchors)
scene['anatomy_version'] = 'front-v5'
scene['accuracy'] = 'FCC M10Q variant; front photograph registered to approved envelope and shared apertures. Small dimensions estimated.'
for name in ['Device','board','back_shell','battery']:
    D.objects[name]['anatomy_version'] = 'front-v5'
bpy.context.view_layer.update()
residuals = []
for control in controls:
    mapped = pos(*control['photo'])
    error = math.hypot(mapped.x-control['world'][0],mapped.y-control['world'][1])*1000
    residuals.append(error)
assert max(residuals)<.001
# Check the local map keeps its handedness over the populated region.
jacobians = []
for x in range(430,1201,35):
    for y in range(280,801,35):
        p = pos(x,y)
        dx = (pos(x+.1,y)-p)/.1
        dy = (pos(x,y+.1)-p)/.1
        jacobians.append(dx.x*dy.y-dx.y*dy.x)
for x in range(690,831,2):
    for y in range(480,591,2):
        p = pos(x,y)
        dx = (pos(x+.1,y)-p)/.1
        dy = (pos(x,y+.1)-p)/.1
        jacobians.append(dx.x*dy.y-dx.y*dy.x)
assert max(jacobians)<0, 'Photograph registration folds or reverses'
report = {'version':'front-v5','source_blend_sha256':hashlib.sha256(SOURCE.read_bytes()).hexdigest(),
          'photo_sha256':hashlib.sha256(REF.read_bytes()).hexdigest(),
          'registration':'Thin-plate spline; unchanged source pixels; outline and five shared aperture landmarks; numerically inverted UV map',
          'controls':controls,'maximum_control_residual_mm':max(residuals),
          'jacobian_range': [min(jacobians),max(jacobians)],
          'original_meshes':59,'mesh_count':sum(o.type=='MESH' for o in scene.objects),
          'front_surface_vertices':len(cap.data.vertices),
          'trackball_axis_difference_mm':float(np.linalg.norm(np.asarray(pos(761,541)[:2])-
                                                              np.asarray((.001076,-.010915)))*1000),
          'added_objects':sorted(set(D.objects.keys())-before),'anchors':anchors,
          'accuracy':scene['accuracy']}
(OUT/'model-manifest.json').write_text(json.dumps(report,indent=2)+'\n')
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'tdeck-plus-v5.blend'),compress=True)
print('FRONT MASTER BUILT',report['mesh_count'],'meshes',flush=True)
