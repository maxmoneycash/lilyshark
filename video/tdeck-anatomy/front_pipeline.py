"""Build, check and render the front-board study in a single Blender process."""
import argparse,hashlib,json,runpy,sys
from pathlib import Path
import bpy

HERE=Path(__file__).resolve().parent
OUT=HERE/'out/front'
MASTER=OUT/'tdeck-plus-v5.blend'
p=argparse.ArgumentParser()
p.add_argument('--skip-build',action='store_true')
p.add_argument('--stills')
p.add_argument('--scale',default='1')
p.add_argument('--samples',default='64')
p.add_argument('--engine',choices=['cycles','eevee'],default='cycles')
p.add_argument('--aspect',choices=['16x9','9x16'])
p.add_argument('--bake-only',action='store_true')
p.add_argument('--render-out',type=Path,default=OUT)
a=p.parse_args(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else [])

def script(name,*args):
    sys.argv=['blender','--',*map(str,args)]
    runpy.run_path(str(HERE/name),run_name='__main__')

if not a.skip_build:script('build_front.py')
script('verify_model.py','--model',MASTER)
script('verify_front_motion.py')
report=OUT/'glb-export.json'
exported=json.loads(report.read_text()) if report.exists() else {}
if not MASTER.with_suffix('.glb').exists() or exported.get('source_blend_sha256')!=hashlib.sha256(MASTER.read_bytes()).hexdigest():
    script('export_model.py',MASTER)
for aspect in [a.aspect] if a.aspect else ['16x9','9x16']:
    script('render_front.py',aspect,'--out',a.render_out,'--scale',a.scale,'--samples',a.samples,
           '--engine',a.engine,*(['--stills',a.stills] if a.stills else []),
           *(['--bake-only'] if a.bake_only else []))
