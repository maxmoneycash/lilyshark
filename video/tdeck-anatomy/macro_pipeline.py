"""Build, check and render the macro pass inside one Blender process."""
import argparse, runpy, sys, hashlib, json
from pathlib import Path
import bpy
HERE=Path(__file__).resolve().parent
p=argparse.ArgumentParser();p.add_argument('--skip-build',action='store_true');p.add_argument('--stills');p.add_argument('--scale',default='1');p.add_argument('--aspect',choices=['16x9','9x16']);p.add_argument('--preview-first',action='store_true')
a=p.parse_args(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else [])
master=HERE/'out/macro/tdeck-plus-v3.blend'
def script(name,*args):
 sys.argv=['blender','--',*map(str,args)];runpy.run_path(str(HERE/name),run_name='__main__')
if not a.skip_build:script('build_macro.py')
script('verify_model.py','--model',master)
bpy.ops.wm.open_mainfile(filepath=str(master));script('verify_plus_fit.py')
if not a.stills:
 report=master.parent/'glb-export.json'
 current=json.loads(report.read_text()) if report.exists() else {}
 if not (master.with_suffix('.glb').exists() and current.get('source_blend_sha256')==hashlib.sha256(master.read_bytes()).hexdigest()):
  script('export_macro.py')
if a.preview_first and not a.stills:
 for aspect in ['16x9','9x16']:
  bpy.ops.wm.open_mainfile(filepath=str(master))
  script('render.py','macro',aspect,'--out',master.parent,'--samples','48','--stills','4.3,8.3,11.9')
for aspect in ([a.aspect] if a.aspect else ['16x9','9x16']):
 bpy.ops.wm.open_mainfile(filepath=str(master))
 script('render.py','macro',aspect,'--out',master.parent,'--scale',a.scale,'--samples','48' if a.stills else '32',*(['--stills',a.stills] if a.stills else []))
