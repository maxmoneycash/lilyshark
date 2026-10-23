"""Render both compositions of the continuous v4 teardown in one process."""
import argparse, runpy, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
p = argparse.ArgumentParser()
p.add_argument('--aspect', choices=['16x9', '9x16'])
p.add_argument('--stills')
p.add_argument('--scale', default='1')
p.add_argument('--samples', default='64')
p.add_argument('--engine', choices=['cycles', 'eevee'], default='cycles')
p.add_argument('--out', default=str(HERE/'out/teardown'))
p.add_argument('--bake-only', action='store_true')
a = p.parse_args(sys.argv[sys.argv.index('--')+1:])
for aspect in [a.aspect] if a.aspect else ['16x9', '9x16']:
    sys.argv = ['blender', '--', aspect, '--scale', a.scale, '--samples', a.samples,
                '--engine', a.engine, '--out', a.out,
                *(['--stills', a.stills] if a.stills else []),
                *(['--bake-only'] if a.bake_only else [])]
    runpy.run_path(str(HERE/'render_teardown.py'), run_name='__main__')
