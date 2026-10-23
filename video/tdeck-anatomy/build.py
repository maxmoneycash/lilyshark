"""Build a packed animation master from the approved local product studio."""
import argparse, hashlib, json, math, sys
from pathlib import Path
import bpy
from mathutils import Vector, Matrix

HERE = Path(__file__).resolve().parent
p = argparse.ArgumentParser()
p.add_argument('--studio', type=Path, default=Path.home()/'Downloads/lilyshark-assets/3d/tdeck_studio.blend')
p.add_argument('--out', type=Path, default=HERE/'out/tdeck-anatomy-v1.blend')
a = p.parse_args(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else [])
if not a.studio.is_file(): raise SystemExit(f'Missing studio; provide --studio: {a.studio}')
ref = json.loads((HERE/'assets/reference-board.json').read_text())
photo_path = HERE/'assets/board-reference.jpg'
assert hashlib.sha256(photo_path.read_bytes()).hexdigest() == ref['imageSha256']
bpy.ops.wm.open_mainfile(filepath=str(a.studio))
D = bpy.data; scene = bpy.context.scene
rig = D.objects['TDECK']; rig.animation_data_clear(); rig.matrix_world = Matrix.Identity(4)
bpy.context.view_layer.update()
# Preserve original mesh matrices before reorganizing. No external master is saved.
original = list(D.collections['TDeck'].all_objects)
matrices = {o.name: o.matrix_world.copy() for o in original if o.type == 'MESH'}
assert len(matrices) == 59
for o in list(D.objects):
 if o not in original: D.objects.remove(o, do_unlink=True)
for o in original:
 if o != rig: o.animation_data_clear()
rig.name = 'Device'

def empty(name, parent=None):
 o=D.objects.new(name,None);scene.collection.objects.link(o);o.parent=parent;return o

groups={k:empty(k,rig) for k in ['front_frame','acrylic','display','trackball','keyboard','board','antenna','back_shell']}
for name,m in matrices.items():
 o=D.objects[name]
 if name.startswith(('Antenna_', 'SMA_')): g='antenna'
 elif name.startswith('Key '): g='keyboard'
 elif name.startswith('Trackball'): g='trackball'
 elif name=='Case front frame': g='front_frame'
 elif name=='Front printed acrylic': g='acrylic'
 elif name=='LCD glass': g='display'
 elif name=='Internal board' or name.startswith('USB_C_'): g='board'
 else: g='back_shell'
 o.parent=groups[g];o.matrix_parent_inverse=Matrix.Identity(4);o.matrix_world=m
 o['source']='Approved v5 CAD/photo reconstruction'
# The mechanical envelope stays in the file for provenance, never overlaps the new board.
D.objects['Internal board'].hide_render=True;D.objects['Internal board'].hide_viewport=True

img=D.images.load(str(photo_path));img.pack()
def material(name,color,rough=.5,metal=0,photo=False):
 m=D.materials.new(name);m.use_nodes=True;b=m.node_tree.nodes.get('Principled BSDF')
 b.inputs['Base Color'].default_value=(*color,1);b.inputs['Roughness'].default_value=rough;b.inputs['Metallic'].default_value=metal
 if photo:
  tex=m.node_tree.nodes.new('ShaderNodeTexImage');tex.image=img;tex.interpolation='Linear'
  m.node_tree.links.new(tex.outputs['Color'],b.inputs['Base Color'])
 return m
mats={
 'board':material('Board · dark solder mask',(.019,.023,.023),.56,.08),
 'edge':material('Board · laminate edge',(.10,.11,.08),.8),
 'metal':material('Board · nickel shield',(.52,.54,.52),.32,.82),
 'package':material('Board · molded package',(.019,.020,.022),.62),
 'ceramic':material('Board · connector polymer',(.72,.71,.63),.65),
 'solder':material('Board · solder terminals',(.52,.55,.55),.27,.85),
}
prints={k:material('Registered photograph · '+k,(.4,.4,.4),rough,metal,True) for k,rough,metal in [('board',.62,.08),('metal',.42,.5),('package',.64,.0),('ceramic',.68,.0)]}
# Coordinates inherited exactly from the gadgets.sh registration, in Blender's handset frame.
crop=ref['crop'];sx=.069592/crop['width'];sy=.100907/crop['height'];surface=.00392-.0016-.00005
x=lambda px:.03545-(px-crop['left'])*sx
y=lambda py:.045441-(py-crop['top'])*sy

def adopt(o,parent):
 o.parent=parent;o.matrix_parent_inverse=Matrix.Identity(4)
 o['source']='Manufacturer photograph registration; approximate height and placement'

def bevel(o,width):
 mod=o.modifiers.new('Small manufactured edge','BEVEL');mod.width=width;mod.segments=3
 mod=o.modifiers.new('Weighted corner normals','WEIGHTED_NORMAL');mod.keep_sharp=True

def cube(name,center,size,mat,parent,edge=.00012):
 bpy.ops.mesh.primitive_cube_add(size=1,location=center);o=bpy.context.object;o.name=name
 o.dimensions=size;bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
 o.data.materials.append(mat);adopt(o,parent)
 if edge:bevel(o,min(edge,min(size)*.22))
 return o

def uv_photo(o):
 uv=o.data.uv_layers.new(name='Photo registration')
 uv.active_render=True
 o.data.uv_layers.active=uv
 for poly in o.data.polygons:
  for li in poly.loop_indices:
   co=o.matrix_local @ o.data.vertices[o.data.loops[li].vertex_index].co
   uv.data[li].uv=((crop['left']+(.03545-co.x)/sx)/1000,1-(crop['top']+(.045441-co.y)/sy)/1000)

def print_face(name,px,py,w,h,z,parent,finish):
 pts=[(x(px-w/2),y(py-h/2),z),(x(px+w/2),y(py-h/2),z),(x(px+w/2),y(py+h/2),z),(x(px-w/2),y(py+h/2),z)]
 me=D.meshes.new(name);me.from_pydata(pts,[],[(3,2,1,0)]);me.update()
 o=D.objects.new(name,me);scene.collection.objects.link(o);adopt(o,parent);o.data.materials.append(prints[finish]);uv_photo(o)
 return o

board=groups['board'];detail=empty('PCB visual reconstruction',board)
# Curved board outline follows the source silhouette. Four holes are retained.
outline=[(528,257),(930,257),(930,758)]
def bez(p0,p1,p2,p3):
 for i in range(1,13):
  t=i/12;u=1-t;outline.append(tuple(u**3*p0[j]+3*u*u*t*p1[j]+3*u*t*t*p2[j]+t**3*p3[j] for j in (0,1)))
bez((930,758),(930,816),(901,833),(843,840));bez((843,840),(765,850),(670,850),(603,836));bez((603,836),(548,826),(528,807),(528,762))
verts=[(x(px),y(py),surface+z) for z in (0,.0016) for px,py in outline];n=len(outline)
faces=[tuple(reversed(range(n))),tuple(range(n,2*n))]+[(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)]
me=D.meshes.new('Registered board outline');me.from_pydata(verts,[],faces);me.update()
o=D.objects.new('PCB · 1.6 mm illustrated substrate',me);scene.collection.objects.link(o);adopt(o,detail)
# Correct winding first; boolean holes then mark only the rear surface for the photograph.
import bmesh
bm=bmesh.new();bm.from_mesh(me);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(me);bm.free()
bpy.context.view_layer.objects.active=o;o.select_set(True)
for px,py,r in [(552,330,5),(914,558,7),(553,558,7),(920,711,5)]:
 bpy.ops.mesh.primitive_cylinder_add(vertices=40,radius=r*sx,depth=.01,location=(x(px),y(py),surface))
 cutter=bpy.context.object;bpy.context.view_layer.objects.active=o
 mod=o.modifiers.new('Registered mounting hole','BOOLEAN');mod.operation='DIFFERENCE';mod.object=cutter
 bpy.ops.object.modifier_apply(modifier=mod.name);D.objects.remove(cutter,do_unlink=True)
o.data.materials.append(mats['board']);o.data.materials.append(prints['board']);o.data.materials.append(mats['edge'])
for f in o.data.polygons:f.material_index=1 if f.normal.z<-.5 else 0 if f.normal.z>.5 else 2
uv_photo(o);bevel(o,.00006)

def package(part):
 key=part['key'];g=empty(key,detail);g['label']=part.get('label',key)
 px,py,w,h,depth=part['x'],part['y'],part['w'],part['h'],part['depth']/1000
 finish=part.get('finish','package')
 if key=='U1':
  # The RF antenna occupies the upper unshielded part of the module.
  cube('U1 · module substrate',(x(px),y(py),surface-.0004),(w*sx,h*sy,.0008),mats['board'],g)
  print_face('U1 · printed antenna region',px,276,w,38,surface-.00083,g,'board')
  cube('U1 · metal shielding can',(x(px),y(350),surface-depth/2),(108*sx,111*sy,depth),mats['metal'],g,.00022)
  print_face('U1 · original shield markings',px,350,106,109,surface-depth-.00002,g,'metal')
 else:
  cube(key+' · body',(x(px),y(py),surface-depth/2),(w*sx,h*sy,depth),mats[finish],g,.00022)
  print_face(key+' · original face',px,py,w*.985,h*.985,surface-depth-.000025,g,finish)
 # Contact geometry is illustrative, never a physical pin/net assignment.
 if key in ('U1','U5','U0'):
  count=14 if key=='U1' else 8
  if key=='U0':
   for side in (-1,1):
    for j in range(count):cube(f'{key} · terminal {side}/{j}',(x(px)+(j-(count-1)/2)*w*sx/(count+.5),y(py)+side*(h*sy/2+.00016),surface-.00019),(.00062,.00085,.00038),mats['solder'],g,.00007)
  else:
   ph=108*sy if key=='U1' else h*sy;cy=y(350) if key=='U1' else y(py)
   for side in (-1,1):
    for j in range(count):cube(f'{key} · terminal {side}/{j}',(x(px)+side*(w*sx/2+.00018),cy+(j-(count-1)/2)*ph/(count+.5),surface-.00022),(.0009,.00048,.00044),mats['solder'],g,.00007)
 return g
for part in ref['parts']:package(part)
for i,(px,py,w,h,depth) in enumerate(ref['relief']):
 g=package(dict(key=f'Passive {i+1:02}',x=px,y=py,w=w,h=h,depth=depth))
 # End metallization rather than arbitrary decorative components.
 for side in (-1,1):cube(f'Passive {i+1:02} · end {side}',(x(px)+side*w*sx*.43,y(py),surface-depth/2000),(.00035,h*sy,depth/1000),mats['solder'],g,.00005)
# The manufacturer's mechanical display, rather than an invented slab behind the glass.
before=set(D.objects)
bpy.ops.import_scene.gltf(filepath=str(HERE/'assets/pcb-mechanical.glb'))
imported=[o for o in D.objects if o not in before]
lcd=next(o for o in imported if o.type=='MESH' and '屏幕' in o.name)
bpy.context.view_layer.update()
transform=Matrix.Translation((-.13667,-.12163,.00212)) @ Matrix.Rotation(-math.pi/2,4,'X') @ lcd.matrix_world
lcd.data.transform(transform);lcd.parent=groups['display'];lcd.matrix_parent_inverse=Matrix.Identity(4);lcd.matrix_basis=Matrix.Identity(4)
lcd.name='LCD · manufacturer mechanical body';lcd.data.materials.clear();lcd.data.materials.append(mats['package'])
lcd['source']='LILYGO T-Deck-PCB-3D.stp, screen solid; fitted 0.6 mm below approved cover glass'
for ob in imported:
 if ob!=lcd:D.objects.remove(ob,do_unlink=True)
# Balanced product lighting, illuminating front and rear surfaces throughout the orbit.
world=D.worlds.new('Anatomy studio');world.use_nodes=True;scene.world=world
world.node_tree.nodes['Background'].inputs[0].default_value=(.055,.065,.08,1)
world.node_tree.nodes['Background'].inputs[1].default_value=.35

def area(name,loc,power,size,color):
 d=D.lights.new(name,'AREA');d.energy=power*.10;d.shape='DISK';d.size=size;d.color=color
 ob=D.objects.new(name,d);scene.collection.objects.link(ob);ob.location=loc;ob.rotation_euler=(-ob.location).to_track_quat('-Z','Y').to_euler()
 d.use_shadow_jitter=True;return ob
area('Key softbox',(-.19,.23,.27),9,.23,(.90,.95,1))
area('Front fill',(.22,-.04,.20),5,.19,(1,.94,.85))
area('Rear key',(.17,.21,-.24),10,.22,(.91,.96,1))
area('Rear fill',(-.20,-.06,-.16),4,.14,(1,.92,.81))
area('Top edge',(-.06,.30,0),4,.12,(.70,.84,1))
cam_data=D.cameras.new('Camera');cam=D.objects.new('Camera',cam_data);scene.collection.objects.link(cam);scene.camera=cam
cam.data.type='PERSP';cam.data.lens=65;cam.data.clip_start=.001;cam.data.clip_end=100
scene.render.engine='CYCLES';scene.cycles.samples=64
scene.view_settings.view_transform='AgX';scene.view_settings.look='AgX - Medium High Contrast'
scene.render.fps=30;scene.frame_start=1;scene.frame_end=360
scene['source_studio_sha256']=hashlib.sha256(a.studio.read_bytes()).hexdigest()
scene['reference_photo_sha256']=ref['imageSha256']
scene['accuracy']='Photo-registered original T-Deck PCB illustration in Plus casing; battery and GPS absent.'
scene['motion_reference']='https://isoglow.dev/demo/anatomy#tf; independent implementation'
# Camera defaults make the saved .blend immediately viewable.
cam.location=(.19,.10,.30)
f=(Vector((0,.015,0))-cam.location).normalized();r=f.cross(Vector((0,1,0))).normalized();u=r.cross(f)
cam.rotation_euler=Matrix(((r.x,u.x,-f.x),(r.y,u.y,-f.y),(r.z,u.z,-f.z))).to_euler()
scene.render.resolution_x=1920;scene.render.resolution_y=1080;scene.render.resolution_percentage=100
for image in D.images:
 if image.source=='FILE' and not image.packed_file:
  try:image.pack()
  except RuntimeError:pass
mesh_count=sum(o.type=='MESH' for o in scene.objects)
manifest={'source_studio':str(a.studio),'source_sha256':scene['source_studio_sha256'],'photo_sha256':ref['imageSha256'],'original_meshes':59,'total_meshes':mesh_count,'assemblies':{k:sum(o.type=='MESH' for o in v.children_recursive) for k,v in groups.items()},'accuracy':scene['accuracy']}
a.out.parent.mkdir(parents=True,exist_ok=True)
(a.out.parent/'model-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
bpy.ops.wm.save_as_mainfile(filepath=str(a.out),compress=True)
print('BUILT',mesh_count,'meshes',a.out)
