"""Quiet typography around a continuous, full-frame enclosure teardown."""
import argparse, json, os, subprocess
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
from finish_macro import FONT, MONO, clamp, handoff
from export_preflight import validate_raw_render

class TeardownOverlay:
    def __init__(self, data):
        self.w, self.h = data['width'], data['height']
        self.portrait = self.h > self.w
        self.s = self.w/(1080 if self.portrait else 1920)
        self.fonts = {}
        self.base = Image.new('RGBA', (self.w, self.h))
        draw = ImageDraw.Draw(self.base)
        top, fade = (355, 85) if self.portrait else (210, 75)
        bottom, bottom_fade = (405, 95) if self.portrait else (170, 65)
        for y in range(round(top*self.s)):
            alpha = round(249*clamp((top-y/self.s)/fade))
            draw.line((0, y, self.w, y), fill=(19, 25, 29, alpha))
        for y in range(round(bottom*self.s)):
            alpha = round(247*clamp((bottom-y/self.s)/bottom_fade))
            draw.line((0, self.h-1-y, self.w, self.h-1-y), fill=(19, 25, 29, alpha))

    def font(self, size, mono=False):
        key = (size, mono)
        if key not in self.fonts:
            self.fonts[key] = ImageFont.truetype(MONO if mono else FONT, round(size*self.s))
        return self.fonts[key]

    def frame(self, fr):
        layer = Image.new('RGBA', (self.w, self.h))
        draw = ImageDraw.Draw(layer)
        s, p, t = self.s, self.portrait, fr['t']
        margin = 70 if p else 90
        white, muted, green = (235, 239, 237), (164, 181, 178), (119, 230, 190)
        def text(x, y, value, size, color=white, alpha=1, mono=False):
            draw.text((round(x*s), round(y*s)), value, font=self.font(size, mono),
                      fill=(*color, round(255*clamp(alpha))))
        text(margin, 100 if p else 46, 'L I L Y S H A R K', 22, green, mono=True)
        text(margin, 154 if p else 85, 'Open the handheld.', 62 if p else 54)
        text(margin, 238 if p else 151, 'T-DECK PLUS  /  ENCLOSURE TEARDOWN', 22 if p else 20, muted, mono=True)
        windows = [(.35, 3.35), (3.35, 6.85), (6.85, 9.2)]
        for i, label in enumerate(['01 OPEN', '02 INSPECT', '03 CLOSE']):
            start, end = windows[i]
            active = handoff((t-start)/.15)*handoff((end-t)/.15)
            text(margin+i*310 if p else 1180+i*220, 302 if p else 151,
                 label, 24 if p else 20, green, .35+.65*active, True)
        text(margin, 1470 if p else 916, 'Cover · main board · battery.', 34 if p else 28)
        text(margin, self.h/s-(177 if p else 92), 'FCC photo reconstruction · M10Q variant', 26 if p else 19, muted)
        text(margin, self.h/s-(132 if p else 59), 'CAD-derived exterior · photo-derived internals', 26 if p else 19, muted)
        return Image.alpha_composite(self.base, layer)

def main():
    p = argparse.ArgumentParser()
    p.add_argument('timeline', type=Path)
    p.add_argument('--poster', type=float)
    a = p.parse_args()
    data = json.loads(a.timeline.read_text())
    overlay = TeardownOverlay(data)
    stem = str(a.timeline).replace('.timeline.json', '').replace('.stills.json', '')
    if a.poster is not None:
        fr = min(data['frames'], key=lambda f: abs(f['t']-a.poster))
        source = Image.open(f'{stem}-{fr["t"]:05.2f}.png').convert('RGBA')
        Image.alpha_composite(source, overlay.frame(fr)).convert('RGB').save(
            f'{stem}-{fr["t"]:05.2f}-captioned.jpg', quality=95)
        return
    validate_raw_render(Path(stem+'.raw.mp4'), data, 300)
    assert overlay.frame(data['frames'][0]).tobytes() == overlay.frame(data['frames'][-1]).tobytes(), 'Loop typography differs'
    pending = Path(f'{stem}.{os.getpid()}.encoding.mp4')
    cmd = ['ffmpeg', '-hide_banner', '-loglevel', 'error', '-y', '-filter_complex_threads', '1', '-threads', '4',
           '-progress', stem+'.encode-progress.txt', '-stats_period', '2', '-i', stem+'.raw.mp4',
           '-f', 'rawvideo', '-pix_fmt', 'rgba', '-s', f'{data["width"]}x{data["height"]}', '-r', '30', '-i', 'pipe:0',
           '-filter_complex', '[0:v][1:v]overlay=shortest=1:format=auto,format=yuv420p[v]', '-map', '[v]', '-an',
           '-c:v', 'libx264', '-threads', '4', '-crf', '17', '-preset', 'medium',
           '-color_primaries', 'bt709', '-color_trc', 'bt709', '-colorspace', 'bt709', '-movflags', '+faststart',
           '-metadata', 'title=Lilyshark · Open the handheld',
           '-metadata', 'comment=FCC M10Q variant reconstruction. Continuous enclosure teardown.', str(pending)]
    proc = subprocess.Popen(cmd, stdin=subprocess.PIPE)
    try:
        for fr in data['frames']:
            proc.stdin.write(overlay.frame(fr).tobytes())
        proc.stdin.close()
    except BrokenPipeError:
        raise SystemExit('FFmpeg rejected the overlay stream')
    if proc.wait():
        raise SystemExit('FFmpeg failed')
    pending.replace(stem+'.mp4')
    Path(stem+'.annotation-validation.json').write_text(json.dumps({
        'passed': True, 'loop_typography_matches': True, 'fully_open_hold_seconds': 3.5,
        'note': 'Chapter handoff and quiet captions; no moving component leaders in this shot.'
    }, indent=2)+'\n')
    print('FINISHED', stem+'.mp4')

if __name__ == '__main__':
    main()
