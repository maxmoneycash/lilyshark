"""Use the existing film typography for the enclosure-specific annotations."""
import argparse, json, subprocess
from pathlib import Path
from PIL import Image
from finish_macro import Overlay

class InsideOverlay(Overlay):
    title = 'Inside the cover.'
    foci = [('BAT','2000 mAh','3.7 V lithium-polymer pouch',3.85,6.25),
            ('PATCH','GPS antenna','Ceramic patch and coaxial lead',7.45,9.7),
            ('SPK','Speaker','Inside the rear cover',10.65,12.75)]
    chapters = ['01 POWER','02 GPS','03 SOUND']
    chapter_windows = [(3.65,6.5),(6.5,10),(10,12.75)]
    opening_end = 3.65
    closing_start = 12.75
    opening_line = 'Power. Position. Sound.'
    closing_line = 'Everything returns to the shell.'

def main():
    p = argparse.ArgumentParser()
    p.add_argument('timeline',type=Path)
    p.add_argument('--poster',type=float)
    a = p.parse_args()
    data = json.loads(a.timeline.read_text())
    overlay = InsideOverlay(data)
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
    cmd = ['ffmpeg','-hide_banner','-loglevel','error','-y','-filter_complex_threads','1','-threads','4',
           '-progress',stem+'.encode-progress.txt','-stats_period','2',
           '-i',stem+'.raw.mp4','-f','rawvideo','-pix_fmt','rgba','-s',f'{data["width"]}x{data["height"]}',
           '-r','30','-i','pipe:0','-filter_complex','[0:v][1:v]overlay=shortest=1:format=auto,format=yuv420p[v]',
           '-map','[v]','-an','-c:v','libx264','-threads','4','-crf','17','-preset','medium',
           '-color_primaries','bt709','-color_trc','bt709','-colorspace','bt709','-movflags','+faststart',
           '-metadata','title=Lilyshark · Inside the cover',
           '-metadata','comment=FCC M10Q variant reconstruction. Photo-derived enclosure internals.',stem+'.mp4']
    proc = subprocess.Popen(cmd,stdin=subprocess.PIPE)
    try:
        for fr in data['frames']:
            proc.stdin.write(overlay.frame(fr).tobytes())
        proc.stdin.close()
    except BrokenPipeError:
        raise SystemExit('FFmpeg rejected the overlay stream')
    if proc.wait():
        raise SystemExit('FFmpeg failed')
    Path(stem+'.annotation-validation.json').write_text(json.dumps({'passed':True,'checks':checks},indent=2)+'\n')
    print('FINISHED',stem+'.mp4')

if __name__=='__main__':
    main()
