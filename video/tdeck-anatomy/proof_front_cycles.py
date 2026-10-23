"""Inspect the final renderer on two representative front-board close-ups."""
import runpy,sys
from pathlib import Path
HERE=Path(__file__).resolve().parent
for aspect,time in [('16x9','12.4'),('9x16','5.8')]:
    sys.argv=['blender','--',aspect,'--engine','cycles','--samples','64','--scale','0.67',
              '--stills',time,'--out',str(HERE/'out/front/cycles-proof')]
    runpy.run_path(str(HERE/'render_front.py'),run_name='__main__')
