"""Add crisp typography and projected component callouts without a browser.
Usage: python3 finish.py out/assembly-16x9-render.timeline.json
"""
import argparse, json, math, subprocess
from pathlib import Path
from PIL import Image, ImageChops, ImageDraw, ImageFont
p=argparse.ArgumentParser();p.add_argument('timeline',type=Path);p.add_argument('--poster',type=float);a=p.parse_args()
d=json.loads(a.timeline.read_text());W,H=d['width'],d['height'];portrait=H>W;s=W/1080 if portrait else W/1920
stem=str(a.timeline).replace('.timeline.json','').replace('.stills.json','');out=stem+'.mp4'
FONT='/System/Library/Fonts/Supplemental/Arial.ttf';MONO='/System/Library/Fonts/Menlo.ttc'
font=lambda n,mono=False:ImageFont.truetype(MONO if mono else FONT,max(10,round(n*s)))
white=(235,239,237,255);muted=(169,182,181,255);green=(119,230,190,255)
def clamp(x):return max(0,min(1,x))
def fade(t,start,end):return clamp((t-start)/.28)*clamp((end-t)/.28)
backdrop=Image.new('RGBA',(W,H))
if not portrait and d['shot']=='board':
 # Keep the fixed title readable when a macro passes behind its left edge.
 bw,bh=round(930*s),round(275*s)
 horizontal=Image.new('L',(bw,bh));vertical=Image.new('L',(bw,bh))
 hx=ImageDraw.Draw(horizontal);vy=ImageDraw.Draw(vertical)
 for xx in range(bw):hx.line((xx,0,xx,bh),fill=round(245*(1-clamp((xx/s-710)/220))))
 for yy in range(bh):vy.line((0,yy,bw,yy),fill=round(255*(1-clamp((yy/s-205)/70))))
 panel=Image.new('RGBA',(bw,bh),(19,25,29,255));panel.putalpha(ImageChops.multiply(horizontal,vertical));backdrop.paste(panel,(0,0))
def overlay(fr):
 im=backdrop.copy();dr=ImageDraw.Draw(im);t=fr['t'];shot=d['shot']
 if portrait:
  for yy in range(round(350*s)):
   alpha=round(245*(1-clamp((yy/s-250)/100)))
   dr.line((0,yy,W,yy),fill=(19,25,29,alpha))
  for yy in range(round((420 if shot=='board' else 355)*s)):
   alpha=round(245*(1-clamp((yy/s-270)/150))) if shot=='board' else round(235*(1-yy/(355*s))**.6)
   dr.line((0,H-1-yy,W,H-1-yy),fill=(19,25,29,alpha))
 margin=round((70 if portrait else 90)*s)
 # Keep the footer readable at feed size and the center available for the object.
 dr.text((margin,round((104 if portrait else 66)*s)), 'L I L Y S H A R K',font=font(22,True),fill=green)
 title={'assembly':'Inside the T-Deck.','board':'The board, up close.','plus':'Inside T-Deck Plus.'}[shot]
 dr.text((margin,round((155 if portrait else 104)*s)),title,font=font(62),fill=white)
 dr.line((margin,round((248 if portrait else 200)*s),W-margin,round((248 if portrait else 200)*s)),fill=(92,115,112,135),width=max(1,round(s)))
 phases=(['THE ASSEMBLY','LAYER BY LAYER','AROUND THE BOARD','THE EXPOSED BOARD','BACK TOGETHER'] if shot=='assembly' else ['THE POPULATED BOARD','ESP32-S3','LoRa RADIO','THE POPULATED BOARD'])
 if shot=='plus':phases=['THE PLUS','REAR SHELL','POWER PACK','GNSS AND MAIN BOARD','BACK TOGETHER']
 dr.text((margin,H-round((287 if portrait else 185)*s)),f'{fr["phase"]+1:02d}  /  {phases[fr["phase"]]}',font=font(27 if portrait else 23,True),fill=green)
 if shot=='assembly':desc=['CAD-derived handset','Eight assemblies separate','The rear face comes into view','Processor, controls and radio','Lilyshark on T-Deck Plus'][fr['phase']]
 elif shot=='plus':desc=['Beneath the rear shell','Case, antenna and speaker','2000 mAh lithium polymer','MIA-M10Q positioning module','Lilyshark on T-Deck Plus'][fr['phase']]
 else:desc=['A photographic reconstruction','Main processor module','A separate radio module','One board. Several jobs.'][fr['phase']]
 dr.text((margin,H-round((233 if portrait else 140)*s)),desc,font=font(36 if portrait else 30),fill=white)
 foot=['3D reconstruction · original T-Deck board reference', 'Plus battery and GPS not modeled']
 if shot=='plus':foot=['LILYGO CAD + FCC internal photographs','Photo-derived reconstruction · M10Q variant']
 for i,line in enumerate(foot):dr.text((margin,H-round((121-i*36 if portrait else 77-i*28)*s)),line,font=font(28 if portrait else 19),fill=muted)
 # Reveal one leader at a time, after camera movement settles.
 focus=None
 if shot=='assembly' and 7.1<=t<8.95:focus=('U1','ESP32-S3',7.1,8.95)
 if shot=='board' and 3.3<=t<5.2:focus=('U1','MAIN PROCESSOR',3.3,5.2)
 if shot=='board' and 6.8<=t<9:focus=('U0','LoRa MODULE',6.8,9)
 if shot=='plus' and 3.5<=t<5.4:focus=('BAT','2000 mAh BATTERY',3.5,5.4)
 if shot=='plus' and 6.3<=t<8.8:focus=('GPS','MIA-M10Q GNSS',6.3,8.8)
 if focus:
  key,label,start,end=focus;ax,ay=fr['anchors'][key];k=clamp((t-start)/.65);alpha=round(235*clamp((end-t)/.25))
  # Use the clear space above the portrait processor macro and below other views.
  portrait_y=450 if shot=='board' and key=='U1' else 1320
  if shot=='plus':portrait_y=380 if key=='GPS' else 1120
  tx,ty=(round(620*s),round(portrait_y*s)) if portrait else (margin,round((280 if shot=='assembly' else 430)*s))
  bend=(tx if portrait else round((960 if shot=='assembly' else 460)*s),ty+round(34*s))
  endpt=(W-margin if portrait else tx,ty+round(34*s));points=[(ax,ay),bend,endpt]
  if shot=='plus' and not portrait:
   tx,ty=round((1220 if key=='GPS' else 960)*s),round((245 if key=='GPS' else 790)*s)
   bend=(round((1580 if key=='GPS' else 1180)*s),ty+round(34*s))
   endpt=(tx,ty+round(34*s));points=[(ax,ay),bend,endpt]
  elif shot=='plus' and portrait:
   bend=(tx-round(50*s),ty+round(34*s))
   points=[(ax,ay),bend,endpt]
  lengths=[math.dist(points[i],points[i+1]) for i in range(2)];remaining=sum(lengths)*k
  if 0<ax<W and 0<ay<H:
   for i,L in enumerate(lengths):
    q=min(1,remaining/max(.01,L));P,Q=points[i],points[i+1]
    dr.line((P,(P[0]+(Q[0]-P[0])*q,P[1]+(Q[1]-P[1])*q)),fill=green[:3]+(alpha,),width=max(1,round(2*s)))
    remaining-=L
    if remaining<=0:break
   r=5*s;dr.ellipse((ax-r,ay-r,ax+r,ay+r),fill=green[:3]+(alpha,))
   if k==1:dr.text((tx,ty-round(9*s)),label,font=font(28 if portrait else 22,True),fill=white[:3]+(alpha,))
 return im
if a.poster is not None:
 fr=min(d['frames'],key=lambda f:abs(f['t']-a.poster))
 source=Path(f'{stem}-{fr["t"]:05.2f}.png')
 if source.exists():
  Image.alpha_composite(Image.open(source).convert('RGBA'),overlay(fr)).convert('RGB').save(f'{stem}-{fr["t"]:05.2f}-captioned.jpg',quality=94)
 else:overlay(fr).save(stem+'.overlay.png')
 raise SystemExit()
cmd=['ffmpeg','-hide_banner','-loglevel','error','-progress',stem+'.encode-progress.txt','-stats_period','2','-y','-i',stem+'.raw.mp4','-f','rawvideo','-pix_fmt','rgba','-s',f'{W}x{H}','-r',str(d['fps']),'-i','pipe:0','-filter_complex','[0:v][1:v]overlay=shortest=1:format=auto,format=yuv420p[v]','-map','[v]','-an','-c:v','libx264','-crf','17','-preset','medium','-color_primaries','bt709','-color_trc','bt709','-colorspace','bt709','-movflags','+faststart','-metadata','title=Lilyshark · T-Deck anatomy render','-metadata','comment=CAD and photograph-based reconstruction; illustrative internal geometry.',out]
proc=subprocess.Popen(cmd,stdin=subprocess.PIPE)
try:
 for fr in d['frames']:proc.stdin.write(overlay(fr).tobytes())
 proc.stdin.close()
except BrokenPipeError:raise SystemExit('FFmpeg rejected the overlay stream')
if proc.wait()!=0:raise SystemExit('FFmpeg failed')
print('FINISHED',out)
