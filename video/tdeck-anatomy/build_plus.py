"""Build the FCC photograph-informed Plus master without changing the first batch."""
import bpy, bmesh, json, math, hashlib
from pathlib import Path
from mathutils import Matrix, Vector

HERE=Path(__file__).resolve().parent; OUT=HERE/'out/plus'; REF=OUT/'references'
OUT.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=str(HERE/'out/tdeck-anatomy-v1.blend'))
D=bpy.data;scene=bpy.context.scene;rig=D.objects['Device'];board=D.objects['board'];rear=D.objects['back_shell']
old=D.objects['PCB visual reconstruction']
for ob in list(old.children_recursive)+[old]:D.objects.remove(ob,do_unlink=True)

def empty(name,parent):
 o=D.objects.new(name,None);scene.collection.objects.link(o);o.parent=parent;return o
detail=empty('Plus PCB · FCC photo reconstruction',board)
battery=empty('battery',rig)
def mat(name,color,rough=.5,metal=0):
 m=D.materials.new(name);m.use_nodes=True;b=m.node_tree.nodes.get('Principled BSDF')
 b.inputs['Base Color'].default_value=(*color,1);b.inputs['Roughness'].default_value=rough;b.inputs['Metallic'].default_value=metal
 return m
mats={
 'board':mat('Plus · solder mask',(.015,.019,.019),.58,.05),
 'laminate':mat('Plus · laminate',(.11,.10,.055),.8),
 'resin':mat('Plus · package resin',(.012,.014,.016),.56),
 'metal':mat('Plus · brushed nickel',(.52,.56,.56),.30,.82),
 'solder':mat('Plus · solder',(.58,.62,.62),.25,.8),
 'gold':mat('Plus · plated RF contact',(.58,.37,.085),.27,.82),
 'ivory':mat('Plus · connector polymer',(.72,.70,.61),.65),
 'foil':mat('Plus · pouch laminate',(.60,.64,.65),.37,.72),
 'amber':mat('Plus · insulating tape',(.39,.15,.008),.30,.20),
 'red':mat('Plus · red insulation',(.28,.008,.006),.48),
 'black':mat('Plus · black insulation',(.006,.009,.011),.5),
 'ceramic':mat('Plus · GNSS ceramic',(.32,.13,.065),.65),
}
images={};photos={}
for name in ['pcb-rear','battery','gps-module']:
 im=D.images.load(str(REF/(name+'.png')));im.pack();images[name]=im
 m=mat('FCC photograph · '+name,(.4,.4,.4),.56,.12 if name!='battery' else .4)
 tex=m.node_tree.nodes.new('ShaderNodeTexImage');tex.image=im
 m.node_tree.links.new(tex.outputs['Color'],m.node_tree.nodes['Principled BSDF'].inputs['Base Color']);photos[name]=m

def adopt(o,parent):
 o.parent=parent;o.matrix_parent_inverse=Matrix.Identity(4)
 o['source']='FCC internal photographs, 8633124/8633125; photo-derived geometry'
 return o
def bevel(o,w=.00012):
 m=o.modifiers.new('Manufactured edge','BEVEL');m.width=w;m.segments=3
 m=o.modifiers.new('Corner normals','WEIGHTED_NORMAL');m.keep_sharp=True
def box(name,center,size,material,parent=detail,edge=.0001):
 bpy.ops.mesh.primitive_cube_add(size=1,location=center);o=bpy.context.object;o.name=name;o.dimensions=size
 bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
 o.data.materials.append(material);adopt(o,parent)
 if edge:bevel(o,min(edge,min(size)*.22))
 return o
def cylinder(name,center,radius,depth,material,parent=detail):
 bpy.ops.mesh.primitive_cylinder_add(vertices=64,radius=radius,depth=depth,location=center)
 o=bpy.context.object;o.name=name;o.data.materials.append(material);adopt(o,parent);bevel(o,.00006);return o

# Registration of the ruler photograph: the device top is the photograph's right.
# The approved mechanical envelope supplies scale; the photographed silhouette supplies outline.
SX=.069592/600;SY=.100907/860;SURFACE=.00227
def pos(px,py,z=SURFACE):return Vector((.03545-(py-260)*SX,.045441-(1260-px)*SY,z))
def raw(co):return (1260-(.045441-co.y)/SY,260+(.03545-co.x)/SX)
def uv_board(o):
 uv=o.data.uv_layers.new(name='FCC registration');uv.active_render=True;o.data.uv_layers.active=uv
 for p in o.data.polygons:
  for li in p.loop_indices:
   co=o.matrix_local @ o.data.vertices[o.data.loops[li].vertex_index].co;px,py=raw(co)
   uv.data[li].uv=(px/images['pcb-rear'].size[0],1-py/images['pcb-rear'].size[1])
def face(name,verts,coords,photo,parent=detail):
 me=D.meshes.new(name);me.from_pydata(verts,[],[tuple(reversed(range(len(verts))))]);me.update()
 ob=D.objects.new(name,me);scene.collection.objects.link(ob);adopt(ob,parent);me.materials.append(photos[photo])
 uv=me.uv_layers.new(name='Original photo pixels');uv.active_render=True
 for polygon in me.polygons:
  for li in polygon.loop_indices:
   px,py=coords[me.loops[li].vertex_index];uv.data[li].uv=(px/images[photo].size[0],1-py/images[photo].size[1])
 return ob
def printed_rect(name,cx,cy,w,h,z,photo='pcb-rear',source=None,parent=detail):
 corners=[(cx-w/2,cy-h/2),(cx+w/2,cy-h/2),(cx+w/2,cy+h/2),(cx-w/2,cy+h/2)]
 return face(name,[pos(x,y,z) for x,y in corners],source or corners,photo,parent)

outline=[(1261,270),(1254,859),(575,846),(493,835),(453,819),(426,784),(409,724),(402,653),(402,486),(410,401),(427,328),(453,283),(490,260),(541,254)]
n=len(outline);verts=[pos(x,y,SURFACE+z) for z in [0,.0016] for x,y in outline]
faces=[tuple(reversed(range(n))),tuple(range(n,n*2))]+[(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)]
me=D.meshes.new('Plus PCB outline');me.from_pydata(verts,[],faces);me.update()
ob=D.objects.new('PCB · Plus photographed substrate',me);scene.collection.objects.link(ob);adopt(ob,detail)
bm=bmesh.new();bm.from_mesh(me);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(me);bm.free()
for px,py,r in [(526,806,21),(652,668,35),(817,831,19),(754,546,4),(822,546,4)]:
 bpy.ops.mesh.primitive_cylinder_add(vertices=48,radius=r*(SX+SY)/2,depth=.012,location=pos(px,py))
 cutter=bpy.context.object;bpy.context.view_layer.objects.active=ob
 mod=ob.modifiers.new('Photographed aperture','BOOLEAN');mod.operation='DIFFERENCE';mod.object=cutter
 bpy.ops.object.modifier_apply(modifier=mod.name);D.objects.remove(cutter,do_unlink=True)
me.materials.append(mats['board']);me.materials.append(photos['pcb-rear']);me.materials.append(mats['laminate'])
for p in me.polygons:p.material_index=1 if p.normal.z<-.5 else 0 if p.normal.z>.5 else 2
uv_board(ob);bevel(ob,.00005)

def package(name,cx,cy,w,h,depth,kind='resin',parent=detail,printed=True):
 o=box(name+' · body',pos(cx,cy,SURFACE-depth/2),(h*SX,w*SY,depth),mats[kind],parent,.00015)
 if printed:printed_rect(name+' · face',cx,cy,w*.97,h*.97,SURFACE-depth-.000015,parent=parent)
 return o

# Every position is manually registered to a visible package in the filing.
parts=[
 ('U1 shield',1123,554,172,157,.0027,'metal'),('microSD socket',1096,332,146,134,.0018,'metal'),
 ('U0 radio',524,699,145,137,.0025,'metal'),('U5 keyboard controller',736,742,55,48,.0009,'resin'),
 ('audio codec',956,658,68,55,.0009,'resin'),('U3',736,651,50,48,.001,'resin'),
 ('audio amplifier',657,558,33,31,.0008,'resin'),('power inductor',781,365,48,49,.002,'resin'),
 ('BAT header',586,359,43,76,.0025,'ivory'),('speaker header',585,468,43,71,.0025,'ivory'),
 ('Grove footprint',1135,825,120,59,.0033,'ivory'),('flex socket',850,638,69,25,.0015,'resin'),
 ('power switch',812,280,84,29,.0022,'metal'),('reset button',993,837,42,24,.0018,'ivory'),
 ('crystal',675,734,25,34,.0011,'metal'),('Q1',960,536,22,25,.0008,'resin'),
 ('Q2',933,535,23,24,.0008,'resin'),('power IC',854,390,30,27,.0008,'resin'),
 ('power IC 2',842,441,27,25,.0008,'resin'),('SD regulator',1115,418,20,18,.0007,'resin'),
]
for item in parts:package(*item)
# Low relief packages follow observed populated clusters, not fabricated board nets.
passives=[(686,355,16,10),(705,355,16,10),(719,355,14,11),(686,372,16,10),(708,372,16,10),
 (819,351,15,29),(839,352,15,29),(688,413,19,13),(692,431,18,13),(778,445,29,12),
 (815,446,23,11),(894,401,13,22),(914,401,13,22),(932,400,13,20),(890,428,12,22),
 (914,430,12,22),(936,430,12,22),(803,486,14,19),(831,487,14,19),(858,487,14,19),
 (668,518,13,17),(689,546,12,19),(687,567,12,19),(788,615,12,15),(788,634,12,15),
 (789,657,12,15),(788,680,12,15),(748,700,12,15),(750,713,12,12),(729,780,14,19),
 (751,782,14,19),(705,782,14,19),(679,766,14,16),(623,714,14,16),
 (924,608,13,17),(946,608,13,17),(967,608,13,17),(992,626,12,17),(992,646,12,17),
 (992,666,12,17),(992,684,12,17),(991,705,12,17),(972,702,12,16),(949,702,12,16),
 (926,702,12,16),(902,673,12,15),(902,651,12,15),(902,627,12,15),
 (1196,433,24,14),(1196,453,24,14),(1183,415,12,10),(1167,415,12,10),
 (1090,414,12,10),(1105,414,12,10),(949,494,14,13),(930,495,14,13),(971,495,13,13)]
for i,(cx,cy,w,h) in enumerate(passives):
 package(f'Observed passive {i+1:02}',cx,cy,w,h,.00055,'ivory')
 for side in (-1,1):box(f'Passive {i+1:02} termination {side}',pos(cx+side*w*.43,cy,SURFACE-.00028),(h*SX,.0003,.00056),mats['solder'],edge=.00004)

# Module castellations; geometry illustrates the visible contacts, not pin assignments.
for name,cx,cy,w,h,count in [('U1',1123,554,172,157,14),('U0',524,699,145,137,8)]:
 for side in (-1,1):
  for i in range(count):
   package(f'{name} contact {side}/{i}',cx+(i-(count-1)/2)*w/(count+1),cy+side*(h/2+4),6,8,.0005,'solder',printed=False)

gnss=empty('GNSS · MIA-M10Q daughterboard',detail)
package('GNSS daughterboard',1132,722,190,110,.00085,'board',gnss)
chip=pos(1138,723,SURFACE-.00135)
box('MIA-M10Q package',chip,(.0045,.0045,.001),mats['resin'],gnss,.0001)
printed_rect('MIA-M10Q original markings',1138,723,.0045/SY,.0045/SX,SURFACE-.00186,
 'gps-module',[(699,414),(998,414),(998,715),(699,715)],gnss)
coin=pos(1067,698,SURFACE-.0016);cylinder('GNSS backup cell',coin,.0024,.0014,mats['metal'],gnss)
circle=[];coords=[]
for i in range(64):
 angle=i*math.tau/64;circle.append((coin.x+math.sin(angle)*.00235,coin.y+math.cos(angle)*.00235,coin.z-.00072))
 coords.append((334-math.cos(angle)*159,355+math.sin(angle)*148))
face('Backup cell stamped face',circle,coords,'gps-module',gnss)
socket=pos(1208,747,SURFACE-.00155)
box('GNSS RF connector base',socket,(.0023,.0023,.0012),mats['ivory'],gnss)
cylinder('GNSS gold RF socket',socket+Vector((0,0,-.0007)),.0008,.0005,mats['gold'],gnss)
for i,(cx,cy) in enumerate([(1102,703),(1102,718),(1171,700),(1178,724),(1148,756),(1180,754)]):
 package('GNSS passive '+str(i),cx,cy,12,7,.0013,'ivory',gnss)

# Rear-case battery: dimensions inferred from the observed 405070 marking and ruler.
# The cavity floor is -6.28 mm; the tripod insert reaches -5.22 mm.
# Keep the 4 mm pouch forward of both, beneath the populated board.
BC=Vector((.0005,.006,-.0029))
box('Battery · pouch core',BC,(.050,.070,.004),mats['foil'],battery,.0011)
for side in (-1,1):box('Battery · side seal '+str(side),BC+Vector((side*.025,0,0)),(.00065,.0705,.0036),mats['foil'],battery,.00025)
box('Battery · bottom fold',BC+Vector((0,-.035,0)),(.0505,.00065,.0036),mats['foil'],battery,.00025)
box('Battery · protected terminal edge',BC+Vector((0,.036,0)),(.050,.003,.0034),mats['amber'],battery,.00045)
# Printed face follows the source photograph, rotated into the device orientation.
corners=[(BC.x-.0245,BC.y+.0345,BC.z+.00205),(BC.x+.0245,BC.y+.0345,BC.z+.00205),
         (BC.x+.0245,BC.y-.0345,BC.z+.00205),(BC.x-.0245,BC.y-.0345,BC.z+.00205)]
# This face points +Z, unlike the -Z board photographs: preserve text handedness.
face('Battery · photographed label',corners,[(598,771),(598,477),(980,477),(980,771)],'battery',battery)

# Ceramic patch in the top-center bracket; depth and height are estimated from the photograph.
gps_ant=empty('GNSS · ceramic patch in rear bracket',rear)
box('GNSS patch backing',(0,.0505,.0005),(.014,.0008,.014),mats['board'],gps_ant,.00015)
box('GNSS patch ceramic',(0,.0523,.0005),(.013,.0032,.013),mats['ceramic'],gps_ant,.0004)
box('GNSS patch metallization',(0,.05393,.0005),(.010,.00008,.010),mats['ivory'],gps_ant,.00002)
box('GNSS patch central feed',(0,.05399,.0005),(.0022,.0001,.0022),mats['solder'],gps_ant,.00003)

speaker=empty('Rear speaker',rear)
SC=Vector((0,-.044,-.0057))
box('Speaker · frame',SC,(.0115,.018,.0034),mats['black'],speaker,.0007)
box('Speaker · metal rim',SC+Vector((0,0,.0018)),(.0097,.016,.0004),mats['metal'],speaker,.0005)
box('Speaker · diaphragm',SC+Vector((0,0,.0021)),(.008,.0145,.0002),mats['resin'],speaker,.0004)

def wire(name,points,radius,material,parent):
 curve=D.curves.new(name,'CURVE');curve.dimensions='3D';curve.resolution_u=20
 curve.bevel_depth=radius;curve.bevel_resolution=4
 spl=curve.splines.new('BEZIER');spl.bezier_points.add(len(points)-1)
 for bp,p in zip(spl.bezier_points,points):bp.co=p;bp.handle_left_type='AUTO';bp.handle_right_type='AUTO'
 ob=D.objects.new(name,curve);scene.collection.objects.link(ob);ob.data.materials.append(material);adopt(ob,parent)
 ob['accuracy']='Illustrative harness curve between photograph-supported endpoints; travels with unplugged assembly.'
 return ob
bat_end=pos(588,358,SURFACE-.0032)
for sign,color in [(-1,'black'),(1,'red')]:
 shift=Vector((sign*.0007,0,0))
 path=[BC+Vector((.020,.036,0)),Vector((.0265,.039,-.0021)),Vector((.028,-.004,-.0021)),bat_end]
 wire('Battery lead · '+color,[v+shift for v in path],.00042,mats[color],battery)
box('Battery lead · plug',bat_end,(.004,.0023,.002),mats['ivory'],battery,.0002)
sp_end=pos(585,468,SURFACE-.003)
for sign,color in [(-1,'black'),(1,'red')]:
 path=[SC+Vector((.005,.008,.001)),Vector((.025,-.038,-.004)),Vector((.028,-.033,-.003)),sp_end]
 wire('Speaker lead · '+color,[v+Vector((sign*.0004,0,0)) for v in path],.00025,mats[color],rear)
box('Speaker lead · plug',sp_end,(.0035,.0022,.0018),mats['ivory'],rear,.00015)
wire('GNSS coax',[(0,.0495,.004),(-.025,.047,.003),(-.029,.035,-.001),tuple(socket+Vector((0,0,-.001)))],.0004,mats['black'],rear)
cylinder('GNSS coax · snap plug',socket+Vector((0,0,-.0011)),.001,.0007,mats['gold'],rear)

# Anchors are in the owning assembly's rest coordinate system.
anchors={'U1':{'group':'board','point':list(pos(1123,554,SURFACE-.0028))},
 'U0':{'group':'board','point':list(pos(524,699,SURFACE-.0026))},
 'U5':{'group':'board','point':list(pos(736,742,SURFACE-.001))},
 'GPS':{'group':'board','point':list(chip)},'BAT':{'group':'battery','point':list(BC+Vector((0,0,.0021)))}}
scene['anatomy_anchors']=json.dumps(anchors)
scene['accuracy']='FCC MIA-M10Q variant reconstruction in approved exterior; package heights and harness curves approximate.'
scene['plus_reference']='FCC 2ASYE-T-DECK-PLUS, exhibits 8633124 and 8633125'
for im in D.images:
 if im.source=='FILE' and not im.packed_file:im.pack()
bpy.context.view_layer.update()
manifest={'version':'plus-v2','original_meshes':59,'mesh_count':sum(o.type=='MESH' for o in scene.objects),
 'curves':sum(o.type=='CURVE' for o in scene.objects),'battery_nominal_mm':[4,50,70],
 'battery_dimensions_status':'inferred from 405070 code and photograph ruler',
 'gps_variant':'MIA-M10Q observed in FCC submission; user unit revision not confirmed',
 'references':['8633124','8633125'],'accuracy':scene['accuracy'],'anchors':anchors}
(OUT/'model-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'tdeck-plus-v2.blend'),compress=True)
print('PLUS MASTER BUILT',manifest['mesh_count'],'meshes')
