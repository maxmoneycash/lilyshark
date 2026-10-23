"""Dense envelope audit of the staged enclosure motion, in Blender."""
import bpy, json, math, sys
from pathlib import Path
from mathutils import Matrix, Vector, Euler

HERE = Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from inside_motion import assembly_pose, amount_at, antenna_pose, antenna_amount_at

groups = ['back_shell','antenna','battery','board','front_frame','acrylic','display','keyboard','trackball']
D = bpy.data
bpy.context.view_layer.update()
points = {}
for name in groups:
    points[name] = [ob.matrix_world @ Vector(v)
                   for ob in D.objects[name].children_recursive
                   if ob.type in {'MESH','CURVE'} and not ob.hide_render
                   for v in ob.bound_box]

def bounds(pts, pose=None):
    matrix = Matrix.Identity(4)
    if pose:
        matrix = Matrix.Translation(pose['location']) @ Euler(pose['rotation'],'XYZ').to_matrix().to_4x4()
    moved = [matrix @ v for v in pts]
    return [min(v[i] for v in moved) for i in range(3)], [max(v[i] for v in moved) for i in range(3)]

def gap(a,b):
    return max(max(b[0][i]-a[1][i],a[0][i]-b[1][i]) for i in range(3))

static = bounds([v for name in groups[3:] for v in points[name]])
minimum_floor = float('inf')
minimum_rotating = float('inf')
samples = []
for i in range(2002):
    portrait = i>=1001
    amount = (i%1001)/1000
    pose = assembly_pose(amount,portrait=portrait)
    shell,pack = pose['back_shell'],pose['battery']
    # Before the cover turns, require normal clearance whenever the footprint
    # envelopes overlap. Existing shell rims are not approximated as solid fill.
    if abs(pack['location'][0]-shell['location'][0]) < .0616 and abs(pack['location'][1]-shell['location'][1]) < .093:
        assert shell['rotation'][1]==0 and pack['rotation'][1]==0
        floor_gap = .00138+pack['location'][2]-shell['location'][2]
        assert floor_gap >= .001379, ('rear floor penetration',amount,floor_gap)
        minimum_floor = min(minimum_floor,floor_gap)
    # At the onset of every rotation, the entire moving assembly must already
    # have a separating axis from the static handset and other moving assembly.
    case_bounds = bounds(points['back_shell']+points['antenna'],shell)
    pack_bounds = bounds(points['battery'],pack)
    if shell['rotation'][1] != 0:
        separation = min(gap(case_bounds,static),gap(case_bounds,pack_bounds))
        assert separation > 0, ('cover rotating envelope overlaps',amount,separation)
        minimum_rotating = min(minimum_rotating,separation)
    if pack['rotation'][1] != 0:
        separation = min(gap(pack_bounds,static),gap(pack_bounds,case_bounds))
        assert separation > 0, ('battery rotating envelope overlaps',amount,separation)
        minimum_rotating = min(minimum_rotating,separation)
    if (i%1001)%100==0:
        samples.append({'portrait':portrait,'amount':amount,'pose':pose})

assert amount_at(0)==amount_at(14.5)==amount_at(15)==0
assert amount_at(3.35)==amount_at(12.75)==1
patch = D.objects['GNSS · ceramic patch in rear bracket']
patch_objects = set(patch.children_recursive)
patch_points = [ob.matrix_world @ Vector(v) for ob in patch_objects
                if ob.type in {'MESH','CURVE'} and not ob.hide_render for v in ob.bound_box]
surroundings = [ob.matrix_world @ Vector(v)
               for root in ['back_shell','antenna'] for ob in D.objects[root].children_recursive
               if ob not in patch_objects and ob.type in {'MESH','CURVE'} and not ob.hide_render
               for v in ob.bound_box]
rim_front = max(v.z for v in surroundings)
patch_gap = float('inf')
for i in range(1001):
    pose = antenna_pose(i/1000)
    if pose['rotation'][0] == 0:
        assert pose['location'][0]==pose['location'][1]==0
        assert pose['location'][2]>=0
    else:
        separation = bounds(patch_points,pose)[0][2]-rim_front
        assert separation>0,('antenna turns before clearing cover',i/1000,separation)
        patch_gap = min(patch_gap,separation)
assert antenna_amount_at(0)==antenna_amount_at(11)==antenna_amount_at(15)==0
report = {'passed':True,'amount_samples':2002,'layouts':['16x9','9x16'],'film_frames_per_layout':450,
          'minimum_overlapping_floor_gap_mm':minimum_floor*1000,
          'minimum_rotating_envelope_separation_mm':minimum_rotating*1000,
          'antenna_pose_samples':1001,'antenna_lift_before_turn_mm':55,
          'minimum_antenna_rim_gap_during_turn_mm':patch_gap*1000,
          'scope':'Rear floor plane while XY footprints overlap; world AABB separation for whole rotating assemblies including cable bounds, in both layouts. Not a mesh-triangle collision or fabrication audit.',
          'pose_samples':samples}
target = Path(bpy.data.filepath).parent/'motion-verification.json'
target.write_text(json.dumps(report,indent=2)+'\n')
print('MOTION VERIFIED',report['minimum_overlapping_floor_gap_mm'],report['minimum_rotating_envelope_separation_mm'],flush=True)
