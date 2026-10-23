"""Compose the macro film's chapter handoff and anchored annotations."""
import argparse, json, math, subprocess
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

FONT='/System/Library/Fonts/Supplemental/Arial.ttf';MONO='/System/Library/Fonts/Menlo.ttc'
FOCI=[('U1','ESP32-S3','Main processor',2.2,5.75),
      ('U0','SX1262','LoRa radio module',6.7,9.65),
      ('GPS','MIA-M10Q','GNSS positioning',10.45,12.9)]
def clamp(t):return min(1,max(0,t))
def ease(t):return 1-(1-clamp(t))**4
def handoff(t):
 t=clamp(t);return 4*t*t*t if t<.5 else 1-(-2*t+2)**3/2

class Overlay:
 foci=FOCI
 title='Brain. Radio. GPS.'
 chapters=['01 BRAIN','02 RADIO','03 GPS']
 chapter_windows=[(2.05,6),(6,10),(10,13)]
 opening_end=2.05
 closing_start=13
 opening_line='Three systems inside.'
 closing_line='Back inside the handset.'
 def __init__(self,data):
  self.data=data;self.w=data['width'];self.h=data['height'];self.portrait=self.h>self.w
  self.s=self.w/(1080 if self.portrait else 1920);self.fonts={}
  self.base=Image.new('RGBA',(self.w,self.h));dr=ImageDraw.Draw(self.base);s=self.s
  if self.portrait:
   for y in range(round(360*s)):
    dr.line((0,y,self.w,y),fill=(19,25,29,round(249*(1-clamp((y/s-290)/70)))))
   for y in range(round(680*s)):
    dr.line((0,self.h-1-y,self.w,self.h-1-y),fill=(19,25,29,round(247*(1-clamp((y/s-520)/160)))))
  else:
   for x in range(round(970*s)):
    dr.line((x,0,x,self.h),fill=(19,25,29,round(248*(1-clamp((x/s-590)/380)))))
   for y in range(round(160*s)):
    dr.line((0,self.h-1-y,self.w,self.h-1-y),fill=(19,25,29,round(225*(1-clamp((y/s-80)/80)))))
 def font(self,n,mono=False):
  key=(n,mono)
  if key not in self.fonts:self.fonts[key]=ImageFont.truetype(MONO if mono else FONT,max(9,round(n*self.s)))
  return self.fonts[key]
 def frame(self,fr):
  im=Image.new('RGBA',(self.w,self.h));dr=ImageDraw.Draw(im);t=fr['t'];s=self.s;W,H=self.w,self.h;p=self.portrait
  white=(235,239,237);muted=(164,181,178);green=(119,230,190)
  margin=70 if p else 90
  def text(x,y,msg,n=24,color=white,alpha=1,mono=False):
   dr.text((round(x*s),round(y*s)),msg,font=self.font(n,mono),fill=(*color,round(255*clamp(alpha))))
  text(margin,100 if p else 66,'L I L Y S H A R K',22,green,mono=True)
  text(margin,154 if p else 112,self.title,62)
  text(margin,238 if p else 204,'T-DECK PLUS  /  INTERNAL STUDY',22,muted,mono=True)
  for i,label in enumerate(self.chapters):
   start,end=self.chapter_windows[i]
   active=handoff((t-start)/.15)*handoff((end-t)/.15)
   x=margin+i*(310 if p else 215);y=302 if p else 273
   text(x,y,label,24 if p else 21,green,.35+.65*active,True)
  focus=next((f for f in self.foci if f[3]<=t<f[4]),None)
  if focus:
   key,label,sub,start,end=focus;ax,ay=fr['anchors'][key];exit_alpha=clamp((end-t)/.2)
   progress=clamp((t-start)/.65)
   # The leader approaches the underline from beyond the text's far edge.
   # It never runs diagonally through the first letter or the subtitle.
   if p:
    tx,ty=70,1330;bend=(950*s,1310*s);endpt=(70*s,1310*s)
   else:
    tx,ty=90,484;bend=(650*s,464*s);endpt=(90*s,464*s)
   points=[(ax,ay),bend,endpt];lengths=[math.dist(points[i],points[i+1]) for i in range(2)]
   remaining=sum(lengths)*progress
   for i,L in enumerate(lengths):
    k=min(1,remaining/max(.001,L));P,Q=points[i],points[i+1]
    dr.line((P,(P[0]+(Q[0]-P[0])*k,P[1]+(Q[1]-P[1])*k)),fill=(*green,round(230*exit_alpha)),width=max(1,round(2*s)))
    remaining-=L
    if remaining<=0:break
   r=5*s;dr.ellipse((ax-r,ay-r,ax+r,ay+r),fill=(*green,round(255*exit_alpha)))
   label_alpha=ease((t-start-.77)/.35)*exit_alpha
   sub_alpha=ease((t-start-.89)/.35)*exit_alpha
   text(tx,ty+8*(1-label_alpha),label,58 if p else 48,alpha=label_alpha)
   text(tx,ty+(80 if p else 66)+8*(1-sub_alpha),sub,34 if p else 30,muted,sub_alpha)
  elif t<self.opening_end or t>=self.closing_start:
   line=self.opening_line if t<self.opening_end else self.closing_line
   text(margin,1430 if p else 795,line,36 if p else 30)
  text(margin,H/s-(177 if p else 92),'FCC photo reconstruction · M10Q variant',26 if p else 19,muted)
  text(margin,H/s-(132 if p else 59),'CAD-derived exterior · photo-derived internals',26 if p else 19,muted)
  return Image.alpha_composite(self.base,im)

def main():
 p=argparse.ArgumentParser();p.add_argument('timeline',type=Path);p.add_argument('--poster',type=float);a=p.parse_args()
 d=json.loads(a.timeline.read_text());overlay=Overlay(d)
 # Validate the projected anchors over every callout frame, not just posters.
 checks=[]
 for key,label,sub,start,end in FOCI:
  frames=[fr for fr in d['frames'] if start<=fr['t']<end]
  for fr in frames:
   x,y=fr['anchors'][key]
   assert .08*d['width']<x<.92*d['width'] and .20*d['height']<y<.75*d['height'],(key,fr['t'],'anchor outside clear macro area')
  checks.append({'component':label,'anchor_frames_checked':len(frames),'fully_revealed_hold_seconds':round(end-start-1.24-.2,3)})
 stem=str(a.timeline).replace('.timeline.json','').replace('.stills.json','')
 if a.poster is not None:
  fr=min(d['frames'],key=lambda f:abs(f['t']-a.poster));source=Path(f'{stem}-{fr["t"]:05.2f}.png')
  Image.alpha_composite(Image.open(source).convert('RGBA'),overlay.frame(fr)).convert('RGB').save(f'{stem}-{fr["t"]:05.2f}-captioned.jpg',quality=95)
  return
 cmd=['ffmpeg','-hide_banner','-loglevel','error','-y','-filter_complex_threads','1','-threads','4','-progress',stem+'.encode-progress.txt','-stats_period','2',
      '-i',stem+'.raw.mp4','-f','rawvideo','-pix_fmt','rgba','-s',f'{d["width"]}x{d["height"]}','-r','30','-i','pipe:0',
      '-filter_complex','[0:v][1:v]overlay=shortest=1:format=auto,format=yuv420p[v]','-map','[v]','-an',
      '-c:v','libx264','-threads','4','-crf','17','-preset','medium','-color_primaries','bt709','-color_trc','bt709','-colorspace','bt709',
      '-movflags','+faststart','-metadata','title=Lilyshark · Brain, Radio, GPS',
      '-metadata','comment=FCC M10Q variant reconstruction. Photo-derived internal geometry.',stem+'.mp4']
 proc=subprocess.Popen(cmd,stdin=subprocess.PIPE)
 try:
  for fr in d['frames']:proc.stdin.write(overlay.frame(fr).tobytes())
  proc.stdin.close()
 except BrokenPipeError:raise SystemExit('FFmpeg rejected the overlay stream')
 if proc.wait():raise SystemExit('FFmpeg failed')
 Path(stem+'.annotation-validation.json').write_text(json.dumps({'passed':True,'checks':checks},indent=2)+'\n')
 print('FINISHED',stem+'.mp4')
if __name__=='__main__':main()
