"""Build and inspect the v4 model; render its enclosure study in one process."""
import argparse, runpy, sys, hashlib, json
from pathlib import Path
import bpy

HERE = Path(__file__).resolve().parent
OUT = HERE/'out/inside'
MASTER = OUT/'tdeck-plus-v4.blend'
p = argparse.ArgumentParser()
p.add_argument('--skip-build',action='store_true')
p.add_argument('--stills')
p.add_argument('--scale',default='1')
p.add_argument('--samples',default='48')
p.add_argument('--aspect',choices=['16x9','9x16'])
p.add_argument('--engine',choices=['eevee','cycles'],default='eevee')
p.add_argument('--bake-only',action='store_true')
p.add_argument('--benchmark',action='store_true')
p.add_argument('--render-out',type=Path,default=OUT)
a = p.parse_args(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else [])

def script(name,*args):
    sys.argv = ['blender','--',*map(str,args)]
    runpy.run_path(str(HERE/name),run_name='__main__')

if not a.skip_build:
    script('build_inside.py')
script('verify_model.py','--model',MASTER)
bpy.ops.wm.open_mainfile(filepath=str(MASTER))
script('verify_plus_fit.py')
script('verify_inside_motion.py')
export_report = OUT/'glb-export.json'
exported = json.loads(export_report.read_text()) if export_report.exists() else {}
if not MASTER.with_suffix('.glb').exists() or exported.get('source_blend_sha256') != hashlib.sha256(MASTER.read_bytes()).hexdigest():
    script('export_model.py',MASTER)
if a.benchmark:
    for engine in ['eevee','cycles']:
        bpy.ops.wm.open_mainfile(filepath=str(MASTER))
        script('render_inside.py','16x9','--out',OUT/'benchmark'/engine,
               '--scale',a.scale,'--samples',a.samples,'--engine',engine,'--stills','5.6,9.1,12.2')
for aspect in ([] if a.benchmark else [a.aspect] if a.aspect else ['16x9','9x16']):
    bpy.ops.wm.open_mainfile(filepath=str(MASTER))
    script('render_inside.py',aspect,'--out',a.render_out,'--scale',a.scale,'--samples',a.samples,
           '--engine',a.engine,*(['--stills',a.stills] if a.stills else []),
           *(['--bake-only'] if a.bake_only else []))
