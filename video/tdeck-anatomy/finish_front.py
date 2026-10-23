"""Use the existing film typography for the front-board annotations."""
import argparse, json, os, subprocess
from pathlib import Path
from PIL import Image
from finish_macro import Overlay
from export_preflight import validate_raw_render

class FrontOverlay(Overlay):
    title = 'Behind the controls.'
    foci = [('LCD_FPC','18-pin display','LCD ribbon connector',3.7,6.5),
            ('TOUCH_FPC','6-pin touch','Touch interface',7.2,9.9),
            ('TRACKBALL_INPUT','Trackball input','Center switch and four sensors',10.5,13.2)]
    chapters = ['01 DISPLAY','02 TOUCH','03 TRACKBALL']
    chapter_windows = [(3.7,6.7),(6.7,10.1),(10.1,13.2)]
    opening_end = 3.7
    closing_start = 13.2
    opening_line = 'Behind the display and controls.'
    closing_line = 'The front layers, separated.'

def main():
    p = argparse.ArgumentParser()
    p.add_argument('timeline',type=Path)
    p.add_argument('--poster',type=float)
    a = p.parse_args()
    data = json.loads(a.timeline.read_text())
    overlay = FrontOverlay(data)
    checks = []
    for key,label,sub,start,end in overlay.foci:
        frames = [fr for fr in data['frames'] if start<=fr['t']<end]
        for fr in frames:
            x,y = fr['anchors'][key]
            assert .08*data['width']<x<.92*data['width'] and .20*data['height']<y<.75*data['height'],(key,fr['t'],x,y)
            if 'sightlines' in fr:
                assert fr['sightlines'][key]['visible'],(key,fr['t'],'callout occluded',fr['sightlines'][key])
        hold = end-start-1.24-.2
        assert hold >= .5,(label,'insufficient completed-label hold',hold)
        checks.append({'component':label,'anchor_frames_checked':len(frames),
                       'fully_revealed_hold_seconds':round(hold,3)})
    stem = str(a.timeline).replace('.timeline.json','').replace('.stills.json','')
    if a.poster is not None:
        fr = min(data['frames'],key=lambda f:abs(f['t']-a.poster))
        source = Path(f'{stem}-{fr["t"]:05.2f}.png')
        Image.alpha_composite(Image.open(source).convert('RGBA'),overlay.frame(fr)).convert('RGB').save(
            f'{stem}-{fr["t"]:05.2f}-captioned.jpg',quality=95)
        return
    validate_raw_render(Path(stem+'.raw.mp4'), data, 450)
    pending = Path(f'{stem}.{os.getpid()}.encoding.mp4')
    cmd = ['ffmpeg','-hide_banner','-loglevel','error','-y','-filter_complex_threads','1','-threads','4',
           '-progress',stem+'.encode-progress.txt','-stats_period','2',
           '-i',stem+'.raw.mp4','-f','rawvideo','-pix_fmt','rgba','-s',f'{data["width"]}x{data["height"]}',
           '-r','30','-i','pipe:0','-filter_complex','[0:v][1:v]overlay=shortest=1:format=auto,format=yuv420p[v]',
           '-map','[v]','-an','-c:v','libx264','-threads','4','-crf','17','-preset','medium',
           '-color_primaries','bt709','-color_trc','bt709','-colorspace','bt709','-movflags','+faststart',
           '-metadata','title=Lilyshark · Behind the controls',
           '-metadata','comment=FCC M10Q variant reconstruction. Photo-registered front board; small dimensions estimated.',str(pending)]
    proc = subprocess.Popen(cmd,stdin=subprocess.PIPE)
    try:
        for fr in data['frames']:
            proc.stdin.write(overlay.frame(fr).tobytes())
        proc.stdin.close()
    except BrokenPipeError:
        raise SystemExit('FFmpeg rejected the overlay stream')
    if proc.wait():
        raise SystemExit('FFmpeg failed')
    pending.replace(stem+'.mp4')
    Path(stem+'.annotation-validation.json').write_text(json.dumps({'passed':True,'checks':checks},indent=2)+'\n')
    print('FINISHED',stem+'.mp4')

if __name__=='__main__':
    main()
