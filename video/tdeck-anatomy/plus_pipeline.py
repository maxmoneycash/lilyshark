"""Build, verify and render both Plus formats in one Blender process."""
import argparse, runpy, sys
from pathlib import Path
import bpy

HERE=Path(__file__).resolve().parent
p=argparse.ArgumentParser()
p.add_argument('--skip-build',action='store_true')
p.add_argument('--stills')
p.add_argument('--preview-first',action='store_true')
p.add_argument('--scale',default='1')
a=p.parse_args(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else [])
master=HERE/'out/plus/tdeck-plus-v2.blend'

def script(name,*args):
 sys.argv=['blender','--',*map(str,args)]
 runpy.run_path(str(HERE/name),run_name='__main__')

if not a.skip_build:
 script('build_plus.py')
script('verify_model.py','--model',master)
bpy.ops.wm.open_mainfile(filepath=str(master))
script('verify_plus_fit.py')
if a.preview_first and not a.stills:
 for aspect in ('16x9','9x16'):
  bpy.ops.wm.open_mainfile(filepath=str(master))
  script('render.py','plus',aspect,'--out',master.parent,'--samples','24','--scale','0.5','--stills','0,4.6,7.7')
for aspect in ('16x9','9x16'):
 bpy.ops.wm.open_mainfile(filepath=str(master))
 extra=['--stills',a.stills] if a.stills else []
 script('render.py','plus',aspect,'--out',master.parent,'--samples','32','--scale',a.scale,*extra)
