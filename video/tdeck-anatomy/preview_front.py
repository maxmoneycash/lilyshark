"""Low-cost surface and composition proofs for the front study."""
import runpy,sys
from pathlib import Path
HERE=Path(__file__).resolve().parent
runpy.run_path(str(HERE/'inspect_front_surface.py'),run_name='__main__')
for aspect in ['16x9','9x16']:
    sys.argv=['blender','--',aspect,'--engine','eevee','--samples','24','--scale','0.5',
              '--stills','0,2.9,5.8,9.2,12.4,14.8','--out',str(HERE/'out/front/preview')]
    runpy.run_path(str(HERE/'render_front.py'),run_name='__main__')
