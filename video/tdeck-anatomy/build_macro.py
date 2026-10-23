"""Refine the Plus photo reconstruction for macro photography; preserve v2."""
import bpy, bmesh, json, math
from pathlib import Path
from mathutils import Vector, Matrix

HERE=Path(__file__).resolve().parent; OUT=HERE/'out/macro'; OUT.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=str(HERE/'out/plus/tdeck-plus-v2.blend'))
D=bpy.data; scene=bpy.context.scene; board=D.objects['board']
detail=D.objects['Plus PCB · FCC photo reconstruction']
original_names=set(D.objects.keys())
SX=.069592/600; SY=.100907/860; SURFACE=.00227
def pos(px,py,z=SURFACE):return Vector((.03545-(py-260)*SX,.045441-(1260-px)*SY,z))
def material(name,color,roughness,metallic=0):
 m=D.materials.new(name);m.use_nodes=True;p=m.node_tree.nodes['Principled BSDF']
 p.inputs['Base Color'].default_value=(*color,1);p.inputs['Roughness'].default_value=roughness;p.inputs['Metallic'].default_value=metallic
 return m
metal=D.materials['Plus · brushed nickel']; solder=D.materials['Plus · solder']; gold=D.materials['Plus · plated RF contact']
resin=D.materials['Plus · package resin']; ivory=D.materials['Plus · connector polymer']
laminate=D.materials['Plus · laminate']; mask=D.materials['Plus · solder mask']
seam=material('Macro · shield seam',(.024,.028,.026),.42,.4)
ceramic=material('Macro · capacitor ceramic',(.37,.29,.15),.58)
def adopt(o,parent=detail):
 o.parent=parent;o.matrix_parent_inverse=Matrix.Identity(4)
 o['source']='FCC 8633124/8633125, visible detail reconstruction'
 o['accuracy']='Photo-registered placement; thickness and small radii illustrative'
 return o
def bevel(o,width):
 b=o.modifiers.new('Edge radius','BEVEL');b.width=width;b.segments=3
 b=o.modifiers.new('Weighted normals','WEIGHTED_NORMAL');b.keep_sharp=True
def box(name,center,size,mat,parent=detail,edge=.00005):
 # Data API avoids a full scene/dependency update for every small terminal.
 me=D.meshes.new(name);bm=bmesh.new();bmesh.ops.create_cube(bm,size=1)
 for v in bm.verts:v.co=Vector((v.co.x*size[0],v.co.y*size[1],v.co.z*size[2]))
 bm.to_mesh(me);bm.free();o=D.objects.new(name,me);scene.collection.objects.link(o);o.location=center
 o.data.materials.append(mat);adopt(o,parent)
 if edge:bevel(o,min(edge,min(size)*.2))
 return o
def sphere(name,center,size,mat,parent=detail):
 me=D.meshes.new(name);bm=bmesh.new();bmesh.ops.create_uvsphere(bm,u_segments=16,v_segments=8,radius=1)
 bm.to_mesh(me);bm.free();o=D.objects.new(name,me);scene.collection.objects.link(o);o.location=center
 o.scale=size;adopt(o,parent);o.data.materials.append(mat)
 for p in o.data.polygons:p.use_smooth=True
 return o
def ring(name,center,outer,inner,depth,mat,parent=detail):
 # An actual annulus, leaving the center open in oblique close-ups.
 verts=[];n=48
 for z in [-depth/2,depth/2]:
  for r in [outer,inner]:
   verts.extend([(center[0]+r*math.cos(i*math.tau/n),center[1]+r*math.sin(i*math.tau/n),center[2]+z) for i in range(n)])
 faces=[]
 for i in range(n):
  j=(i+1)%n
  faces.extend([(i,j,n+j,n+i),(2*n+i,3*n+i,3*n+j,2*n+j),(i,2*n+i,2*n+j,j),(n+i,n+j,3*n+j,3*n+i)])
 me=D.meshes.new(name);me.from_pydata(verts,[],faces);me.update()
 bm=bmesh.new();bm.from_mesh(me);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
 assert bm.calc_volume(signed=True)>0, name+' must have outward-facing closed geometry'
 bm.to_mesh(me);bm.free();o=D.objects.new(name,me);scene.collection.objects.link(o)
 adopt(o,parent);me.materials.append(mat);bevel(o,.000025);return o
def remove(name):
 o=D.objects.get(name)
 if o:D.objects.remove(o,do_unlink=True)

# Distinguish shield lid, seam, and lower flange without exposing invented internals.
for name in ['U1 shield','U0 radio']:
 body=D.objects[name+' · body'];c=body.location.copy();dx,dy,dz=body.dimensions
 for axis in [0,1]:
  for sign in [-1,1]:
   cc=c.copy();cc[axis]+=sign*(body.dimensions[axis]/2+.000035);cc.z=SURFACE-dz+.00035
   sz=[dx,dy,.00010];sz[axis]=.00010
   box(name+' · lid seam '+str(axis)+str(sign),cc,sz,seam)
   cc.z=SURFACE-.00023;sz[2]=.00022;sz[axis]=.00028
   box(name+' · lower flange '+str(axis)+str(sign),cc,sz,metal)
 # This material is unique to the lid; the board photo stays matte.
 face=D.objects[name+' · face'];m=face.data.materials[0].copy();m.name='Macro · '+name+' printed metal'
 p=m.node_tree.nodes['Principled BSDF'];p.inputs['Metallic'].default_value=.68;p.inputs['Roughness'].default_value=.34
 face.data.materials[0]=m

# Rounded solder fillets sit alongside the existing registered contact bodies.
for o in list(D.objects):
 if (o.name.startswith(('U1 contact','U0 contact')) and o.name.endswith(' · body')) or ' termination ' in o.name:
  c=o.location.copy();c.z=SURFACE-.00014
  sphere('Solder fillet · '+o.name,c,(max(.00017,o.dimensions.x*.54),max(.00017,o.dimensions.y*.54),.00020),solder)

# Replace printed solid blocks with open receptacles. Contact counts are visible
# in the reference; their electrical assignments are intentionally not modeled.
for name,cx,cy,w,h,depth,count in [('BAT header',586,359,43,76,.0025,2),('speaker header',585,468,43,71,.0025,2),('Grove footprint',1135,825,120,59,.0033,4)]:
 remove(name+' · body');remove(name+' · face')
 c=pos(cx,cy);dx,dy=h*SX,w*SY;wall=.0005;extents=[dx,dy]
 # FCC opened-case view confirms edge entry, parallel to the board:
 # Grove opens toward -X; the BAT/speaker pair toward -Y.
 entry=0 if name=='Grove footprint' else 1;across=1-entry
 box(name+' · floor',c+Vector((0,0,-.00025)),(dx,dy,.0005),ivory)
 box(name+' · roof',c+Vector((0,0,-depth+.00025)),(dx,dy,.0005),ivory)
 cc=c+Vector((0,0,-depth/2));cc[entry]+=(extents[entry]-wall)/2
 sz=[dx,dy,depth];sz[entry]=wall
 box(name+' · rear wall',cc,sz,ivory,edge=.00012)
 for sign in [-1,1]:
  cc=c+Vector((0,0,-depth/2));cc[across]+=sign*(extents[across]-wall)/2
  sz=[dx,dy,depth];sz[across]=wall
  box(name+' · side wall '+str(sign),cc,sz,ivory,edge=.00012)
 pitch=(extents[across]-.0018)/count
 for i in range(count):
  cc=c+Vector((0,0,-depth*.52));cc[across]+=(i-(count-1)/2)*pitch
  sz=[.0004,.0004,.0004];sz[entry]=extents[entry]*.62
  box(name+' · contact '+str(i),cc,sz,gold)
  tail=c+Vector((0,0,-.00018));tail[across]+=(i-(count-1)/2)*pitch;tail[entry]+=extents[entry]/2+.00025
  sz=[.0005,.0005,.00025];sz[entry]=.00085
  box(name+' · contact tail '+str(i),tail,sz,solder)
 for sign in [-1,1]:
  cc=c+Vector((0,0,-.00025));cc[across]+=sign*(extents[across]/2+.00025)
  sz=[dx*.65,dy*.65,.0005];sz[across]=.00065
  box(name+' · mounting tab '+str(sign),cc,sz,solder)

# Re-register the separate, much higher resolution GNSS photograph using its
# known 4.5 mm MIA package. Use this same mapping for the component geometry.
gnss=D.objects['GNSS · MIA-M10Q daughterboard']
for o in list(gnss.children_recursive):D.objects.remove(o,do_unlink=True)
# Hide the lower-resolution daughterboard already visible in the overview
# photograph. Otherwise its RF socket appears a second time behind this model.
occlusion=box('GNSS overview · photographic occlusion mask',pos(1133,723,SURFACE-.00002),
 (114*SX,196*SY,.000025),mask,detail,0)
occlusion['accuracy']='Surface repair for baked photograph, not an extra physical PCB'
chip=pos(1138,723,SURFACE-.00135)
def gp(px,py,z):return chip+Vector((-(py-564.5)*.0045/301,(px-848.5)*.0045/299,z-chip.z))
photo=D.materials['FCC photograph · gps-module'];im=next(n.image for n in photo.node_tree.nodes if n.type=='TEX_IMAGE')
def gps_face(name,corners,z):
 me=D.meshes.new(name);me.from_pydata([gp(x,y,z) for x,y in corners],[],[tuple(reversed(range(len(corners))))]);me.update()
 ob=D.objects.new(name,me);scene.collection.objects.link(ob);adopt(ob,gnss);me.materials.append(photo)
 uv=me.uv_layers.new(name='FCC GNSS macro registration')
 for loop in me.loops:
  x,y=corners[loop.vertex_index];uv.data[loop.index].uv=(x/im.size[0],1-y/im.size[1])
 return ob
outline=[(96,163),(1370,171),(1370,936),(85,937)]
verts=[gp(x,y,z) for z in [SURFACE-.00085,SURFACE] for x,y in outline]
me=D.meshes.new('GNSS substrate');me.from_pydata(verts,[],[(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)]);me.update()
ob=D.objects.new('GNSS daughterboard · substrate',me);scene.collection.objects.link(ob);adopt(ob,gnss);me.materials.append(laminate);bevel(ob,.000035)
gps_face('GNSS daughterboard · high resolution surface',outline,SURFACE-.00087)
box('MIA-M10Q package',chip,(.0045,.0045,.001),resin,gnss,.0001)
gps_face('MIA-M10Q original markings',[(699,414),(998,414),(998,715),(699,715)],SURFACE-.00186)
coin=gp(334,355,SURFACE-.0016)
bpy.ops.mesh.primitive_cylinder_add(vertices=64,radius=.0024,depth=.0014,location=coin)
ob=bpy.context.object;ob.name='GNSS backup cell';ob.data.materials.append(metal);adopt(ob,gnss);bevel(ob,.00006)
circle=[(334+math.cos(i*math.tau/64)*159,355+math.sin(i*math.tau/64)*148) for i in range(64)]
gps_face('Backup cell stamped face',circle,coin.z-.00072)
ring('Backup cell · crimped rim',coin+Vector((0,0,-.00069)),.0024,.00227,.00014,metal,gnss)
box('Backup cell · welded tab',gp(269,560,SURFACE-.00155),(.0025,.00065,.00015),metal,gnss)
for i,(cx,cy,ww,hh,kind) in enumerate([(963,297,105,46,ceramic),(960,357,100,42,ceramic),(596,469,38,107,ceramic),(653,466,38,108,ceramic),(440,611,48,154,resin),(625,649,46,65,resin),(1104,509,94,40,resin),(1229,510,88,42,ceramic),(1115,628,40,100,ceramic),(780,753,110,40,resin),(1102,749,91,39,ceramic),(354,753,145,46,resin)]):
 center=gp(cx,cy,SURFACE-.00115);size=(hh*.0045/301,ww*.0045/299,.00055)
 box('GNSS observed component '+str(i),center,size,kind,gnss)
 long_axis=0 if hh>ww else 1
 for sign in [-1,1]:
  c=center.copy();c[long_axis]+=sign*size[long_axis]*.40;sz=list(size);sz[long_axis]=.00022
  box('GNSS termination '+str(i)+'/'+str(sign),c,sz,solder,gnss,.00004)
 for sign in [-1,1]:
  c=center.copy();c[long_axis]+=sign*size[long_axis]*.51;c.z=SURFACE-.001
  size2=[.00023,.00023,.00018];size2[1-long_axis]=size[1-long_axis]*.58
  sphere('GNSS solder '+str(i)+'/'+str(sign),c,size2,solder,gnss)
for i,x in enumerate([573,700,827,954]):
 sphere('GNSS daughterboard · solder bridge '+str(i),gp(x,947,SURFACE-.0010),(.0008,.00058,.00048),solder,gnss)
 # The observed connection joins the daughterboard edge to the main-board side.
 box('GNSS daughterboard · contact land '+str(i),gp(x,951,SURFACE-.00045),(.0019,.00075,.00025),gold,gnss)

def rf_socket(name,center,parent):
 box(name+' · insulator',center,(.00235,.00235,.00065),ivory,parent)
 for sign in [-1,1]:box(name+' · mounting ear '+str(sign),center+Vector((sign*.00115,0,.00015)),(.0005,.0016,.0003),solder,parent)
 ring(name+' · annular contact',center+Vector((0,0,-.00045)),.00087,.00061,.00047,gold,parent)
 ring(name+' · inner insulator',center+Vector((0,0,-.00036)),.00060,.00019,.00018,ivory,parent)
 sphere(name+' · center pin',center+Vector((0,0,-.00050)),(.00016,.00016,.00030),gold,parent)
rf_socket('GNSS RF socket',gp(1300,750,SURFACE-.0012),gnss)
rf_socket('LoRa RF socket',pos(588,833,SURFACE-.00055),detail)

anchors=json.loads(scene['anatomy_anchors']);anchors['GPS']['point']=list(chip+Vector((0,0,-.00051)))
scene['anatomy_anchors']=json.dumps(anchors)
scene['accuracy']='FCC M10Q variant; macro geometry photo-registered with estimated package heights and connector sections.'
scene['macro_reference']='PCB overview: 8633124 p4; GNSS macro: 8633125 p3. MIA package: u-blox 4.5×4.5×1 mm.'
for im in D.images:
 if im.source=='FILE' and not im.packed_file:im.pack()
bpy.context.view_layer.update()
manifest={'version':'plus-v3-macro','mesh_count':sum(o.type=='MESH' for o in scene.objects),'original_meshes':59,
 'new_detail_objects':len(set(D.objects.keys())-original_names),'accuracy':scene['accuracy'],
 'gps_registration':'4.5 mm package; source pixels 699:998 × 414:715',
 'not_modeled':['Hidden shield interiors','Unobserved display ribbon route','PCB electrical nets'],
 'source_master':'../plus/tdeck-plus-v2.blend','anchors':anchors}
(OUT/'model-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'tdeck-plus-v3.blend'),compress=True)
print('MACRO MASTER BUILT',manifest)
