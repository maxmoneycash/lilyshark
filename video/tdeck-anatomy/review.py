"""Validate completed exports and build a local review gallery/contact sheets."""
import argparse, hashlib, html, json, math, os, subprocess
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
HERE=Path(__file__).resolve().parent
p=argparse.ArgumentParser();p.add_argument('--out',type=Path,default=HERE/'out');p.add_argument('--shots',nargs='+',choices=['assembly','board','plus','macro','inside','teardown','front'],default=['assembly','board']);a=p.parse_args()
OUT=a.out.resolve();plus=a.shots==['plus']
report=[];cards=[]
for shot in a.shots:
 for aspect in ('16x9','9x16'):
  stem=f'{shot}-{aspect}-render';video=OUT/(stem+'.mp4')
  probe=json.loads(subprocess.check_output(['ffprobe','-v','error','-count_frames','-show_streams','-show_format','-of','json',str(video)]))
  streams=probe['streams'];v=next(s for s in streams if s['codec_type']=='video')
  expected=(1920,1080) if aspect=='16x9' else (1080,1920)
  assert (v['width'],v['height'])==expected,(stem,'resolution')
  assert v['r_frame_rate']=='30/1',(stem,'frame rate')
  duration=15 if shot in ('macro','inside','front') else 10 if shot=='teardown' else 12;frames=duration*30
  assert int(v['nb_read_frames'])==frames,(stem,'frame count')
  assert abs(float(probe['format']['duration'])-duration)<.05,(stem,'duration')
  assert not any(s['codec_type']=='audio' for s in streams),(stem,'unexpected audio')
  assert v['pix_fmt']=='yuv420p',(stem,'pixel format')
  assert v['codec_name']=='h264',(stem,'codec')
  assert v.get('color_space')=='bt709',(stem,'color space')
  assert v.get('color_transfer')=='bt709',(stem,'color transfer')
  assert v.get('color_primaries')=='bt709',(stem,'color primaries')
  times=[0,1.6,4.6,6.1,7.8,11.8] if shot=='plus' else [0,1.6,3.2,4.6 if shot=='board' else 5.2,7.8,11.8];thumbs=[]
  if shot=='macro':times=[0,1.5,4.3,8.3,11.9,14.8]
  if shot=='inside':times=[0,2.65,5.6,9.1,12.2,14.8]
  if shot=='teardown':times=[0,1.6,3.35,5.6,8.4,9.8]
  if shot=='front':times=[0,2.9,5.8,9.2,12.4,14.8]
  motion_times=[.35,.5,.7,.9,1.2,13.3,13.55,13.85,14.1,14.35] if shot=='macro' else []
  if shot=='inside':motion_times=[.5,.9,1.6,2.2,3.1,12.9,13.2,13.7,14.1,14.4]
  if shot=='teardown':motion_times=[.5,.9,1.6,2.2,3.1,7,7.6,8.1,8.6,9.1]
  if shot=='front':motion_times=[.4,.8,1.2,1.65,2.2,2.9,3.3,13.4,13.8,14.2]
  # Decode once for all review frames, avoiding repeated long-GOP seeks.
  indices=sorted({math.ceil(t*30-1e-7) for t in times+motion_times})
  select='+'.join(f'eq(n,{n})' for n in indices)
  pattern=OUT/(stem+'-extract-%02d.jpg')
  subprocess.run(['ffmpeg','-hide_banner','-loglevel','error','-y','-threads','4','-i',str(video),
   '-filter_threads','1','-vf',f"select='{select}'",'-fps_mode','vfr','-q:v','2','-threads','2',str(pattern)],check=True)
  extracted={n:OUT/(stem+f'-extract-{i+1:02d}.jpg') for i,n in enumerate(indices)}
  for i,t in enumerate(times):
   target=OUT/f'{stem}-check-{i}.jpg'
   target.write_bytes(extracted[math.ceil(t*30-1e-7)].read_bytes())
   im=Image.open(target);im.thumbnail((480,400));thumbs.append((t,im.copy()))
  sheet=Image.new('RGB',(1440,900),(18,24,28));dr=ImageDraw.Draw(sheet);font=ImageFont.truetype('/System/Library/Fonts/Menlo.ttc',16)
  for i,(t,im) in enumerate(thumbs):
   xx=(i%3)*480;yy=(i//3)*450;sheet.paste(im,(xx+(480-im.width)//2,yy+28));dr.text((xx+14,yy+8),f'{stem} / {t:.1f}s',font=font,fill='#bbc7c4')
  sheet.save(OUT/(stem+'-contact.jpg'),quality=94)
  motion_link=''
  if shot in ('macro','inside','teardown','front'):
   motion_sheet=Image.new('RGB',(1600,1060),(18,24,28));md=ImageDraw.Draw(motion_sheet)
   for i,t in enumerate(motion_times):
    target=OUT/f'{stem}-motion-{i}.jpg'
    target.write_bytes(extracted[math.ceil(t*30-1e-7)].read_bytes())
    im=Image.open(target);im.thumbnail((320,480));xx=(i%5)*320;yy=(i//5)*530
    motion_sheet.paste(im,(xx+(320-im.width)//2,yy+32));md.text((xx+12,yy+8),f'{t:.2f}s',font=font,fill='#bbc7c4')
   motion_sheet.save(OUT/(stem+'-motion-contact.jpg'),quality=94)
   motion_label='Withdrawal and pullback checks' if shot=='front' else 'Opening and closing checks'
   motion_link=f' · <a href="{stem}-motion-contact.jpg">{motion_label}</a>'
  for target in extracted.values():target.unlink()
  poster_index=2 if shot in ('inside','front') else 3 if shot=='teardown' else 4
  poster=OUT/(stem+'-poster.jpg');poster.write_bytes((OUT/f'{stem}-check-{poster_index}.jpg').read_bytes())
  report.append({'file':video.name,'sha256':hashlib.sha256(video.read_bytes()).hexdigest(),'width':v['width'],'height':v['height'],'fps':30,'frames':frames,'duration_seconds':duration,'silent':True,'bytes':video.stat().st_size})
  title={'assembly':'Exploded assembly','board':'Board close-up','plus':'Plus internal reveal','macro':'Brain, Radio, GPS','inside':'Inside the cover','teardown':'Open the handheld','front':'Behind the controls'}[shot]+' · '+aspect.replace('x',':')
  cards.append(f'<article><h2>{title}</h2><video controls playsinline preload="metadata" poster="{poster.name}" src="{video.name}"></video><p><a href="{video.name}" download>Download MP4</a> · <a href="{stem}.raw.mp4" download>Clean footage</a> · <a href="{stem}.blend" download>Animated Blender scene</a></p><a href="{stem}-contact.jpg">Frame checks</a>{motion_link}</article>')
(OUT/'export-validation.json').write_text(json.dumps(report,indent=2)+'\n')
(OUT/'index.html').write_text('''<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Lilyshark · T-Deck anatomy</title><style>body{margin:0;background:#13191d;color:#e9eeeb;font:17px/1.55 system-ui,sans-serif}main{max-width:1400px;margin:auto;padding:48px 24px}header{max-width:850px;margin-bottom:48px}small,a{color:#83dab8}h1{font-size:clamp(32px,5vw,64px);font-weight:500;line-height:1.1;margin:20px 0}h2{font-size:22px;font-weight:500}p{color:#adbcb7}.grid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:48px 32px}article{min-width:0}video{width:100%;height:460px;object-fit:contain;background:#101619;border-radius:6px}a{text-underline-offset:4px}@media(max-width:760px){.grid{grid-template-columns:1fr}video{height:420px}}</style><main><header><small>L I L Y S H A R K / HARDWARE STUDIES</small><h1>Inside the T-Deck.</h1><p>Two silent 12-second studies, composed for landscape and vertical. Built from the approved v5 handset, manufacturer mechanical CAD, and a registered board photograph.</p><p>The board components are a visual reconstruction of the original T-Deck reference. The Plus battery and GPS are not modeled. The exploded view illustrates assemblies; it is not a service procedure.</p><a href="../isoglow-study.md">ISO-GLOW implementation study</a></header><div class="grid">'''+''.join(cards)+'''</div></main></html>''')
print(json.dumps(report,indent=2))
if a.shots==['teardown']:
 page=OUT/'index.html';body=page.read_text().replace('Inside the T-Deck.','Open the handheld.')
 body=body.replace('Two silent 12-second studies, composed for landscape and vertical. Built from the approved v5 handset, manufacturer mechanical CAD, and a registered board photograph.',
  'A continuous ten-second teardown with a 3.5-second fully-open hold. The rear cover, populated board and battery remain together in view. Landscape and portrait have their own compositions; the endpoints match for a clean loop.')
 body=body.replace('The board components are a visual reconstruction of the original T-Deck reference. The Plus battery and GPS are not modeled. The exploded view illustrates assemblies; it is not a service procedure.',
  'Uses the same v4 hardware as Inside the cover, based on the approved exterior and the FCC-photographed M10Q variant. Small dimensions and cable paths are approximate. The animation separates unplugged assemblies; it is not a service procedure.')
 body=body.replace('../isoglow-study.md',os.path.relpath(HERE/'isoglow-study.md',OUT))
 body=body.replace('</header>','<p><a href="'+os.path.relpath(HERE/'teardown-pass.md',OUT)+'">Motion plan and checks</a> · <a href="../inside/tdeck-plus-v4.blend" download>Packed v4 master</a> · <a href="../inside/tdeck-plus-v4.glb" download>Portable GLB</a> · <a href="../inside/index.html">Enclosure close-ups</a> · <a href="../library.html">All studies</a></p></header>')
 page.write_text(body)
if plus:
 page=OUT/'index.html';body=page.read_text()
 body=body.replace('Inside the T-Deck.','Beneath the rear shell.')
 body=body.replace('Two silent 12-second studies, composed for landscape and vertical. Built from the approved v5 handset, manufacturer mechanical CAD, and a registered board photograph.','A new 12-second internal reveal, composed separately for landscape and vertical. The rear shell and battery separate to expose the populated board and MIA-M10Q GNSS daughterboard.')
 body=body.replace('The board components are a visual reconstruction of the original T-Deck reference. The Plus battery and GPS are not modeled. The exploded view illustrates assemblies; it is not a service procedure.','Built from the approved Lilyshark exterior and the manufacturer’s FCC internal photographs. Battery dimensions are inferred from its marking and photo ruler; package heights and lead paths remain approximate. This shows the photographed M10Q variant. The GNSS revision in the user’s unit is unconfirmed.')
 body=body.replace('../isoglow-study.md',os.path.relpath(HERE/'isoglow-study.md',OUT))
 body=body.replace('</header>','<p><a href="'+os.path.relpath(HERE/'plus-pass.md',OUT)+'">Second-pass source and motion notes</a> · <a href="tdeck-plus-v2.blend" download>Packed Blender master</a> · <a href="../index.html">First batch</a></p></header>')
 references=''.join(f'<figure><a href="references/{name}.png"><img src="references/{name}.png" alt="{label}" loading="lazy" style="width:100%;height:230px;object-fit:contain"></a><figcaption>{label}</figcaption></figure>' for name,label in [('opened-case','FCC sample: case and battery'),('pcb-rear','Populated rear board'),('gps-module','MIA-M10Q daughterboard')])
 body=body.replace('<div class="grid">','<details style="margin-bottom:40px"><summary>Reference photographs from the FCC exhibits</summary><div class="grid">'+references+'</div></details><div class="grid">',1)
 page.write_text(body)
if a.shots==['inside']:
 page=OUT/'index.html';body=page.read_text().replace('Inside the T-Deck.','Inside the cover.')
 body=body.replace('Two silent 12-second studies, composed for landscape and vertical. Built from the approved v5 handset, manufacturer mechanical CAD, and a registered board photograph.',
  'A silent 15-second enclosure study: the 2000 mAh power pouch, ceramic GPS antenna and rear-cover speaker. Separate landscape and portrait compositions, with clean footage and editable Blender scenes.')
 body=body.replace('The board components are a visual reconstruction of the original T-Deck reference. The Plus battery and GPS are not modeled. The exploded view illustrates assemblies; it is not a service procedure.',
  'The approved exterior surrounds a reconstruction of the FCC-photographed M10Q variant. Folded pouch seals, terminal film, antenna feed and speaker surround add visible detail. Small dimensions and cable paths remain approximate. The animation separates unplugged assemblies; it is not a service procedure.')
 body=body.replace('../isoglow-study.md',os.path.relpath(HERE/'isoglow-study.md',OUT))
 body=body.replace('</header>','<p><a href="'+os.path.relpath(HERE/'inside-pass.md',OUT)+'">Sources and motion notes</a> · <a href="tdeck-plus-v4.blend" download>Packed v4 master</a> · <a href="tdeck-plus-v4.glb" download>Portable GLB</a> · <a href="../macro/index.html">Brain, Radio, GPS</a> · <a href="../library.html">All studies</a></p></header>')
 references=''.join(f'<figure><a href="../plus/references/{name}.png"><img src="../plus/references/{name}.png" alt="{label}" loading="lazy" style="width:100%;height:260px;object-fit:contain"></a><figcaption>{label}</figcaption></figure>' for name,label in [('opened-case','FCC sample: opened rear cover'),('battery','Photographed pouch cell and terminal film'),('gps-antenna','Ceramic GPS patch and coaxial lead'),('separated-parts','Separated assemblies, including the rear speaker')])
 body=body.replace('<div class="grid">','<details style="margin-bottom:40px"><summary>Reference photographs from the FCC exhibits</summary><div class="grid">'+references+'</div></details><div class="grid">',1)
 page.write_text(body)
if a.shots==['macro']:
 page=OUT/'index.html';body=page.read_text().replace('Inside the T-Deck.','Brain. Radio. GPS.')
 body=body.replace('Two silent 12-second studies, composed for landscape and vertical. Built from the approved v5 handset, manufacturer mechanical CAD, and a registered board photograph.',
  'A silent 15-second tour of the ESP32-S3 processor, SX1262 LoRa module and MIA-M10Q GPS daughterboard. Separate landscape and portrait compositions, with editable scenes and clean footage.')
 body=body.replace('The board components are a visual reconstruction of the original T-Deck reference. The Plus battery and GPS are not modeled. The exploded view illustrates assemblies; it is not a service procedure.',
  'The macro pass adds shield seams, open connector housings, solder fillets and RF sockets, plus a higher-resolution GPS reference registered to the known MIA package size. This is the FCC-photographed M10Q variant; the user’s own GPS revision is unconfirmed. Internal heights and small contact shapes remain approximate.')
 body=body.replace('../isoglow-study.md',os.path.relpath(HERE/'isoglow-study.md',OUT))
 body=body.replace('</header>','<p><a href="'+os.path.relpath(HERE/'macro-pass.md',OUT)+'">Geometry, sources and motion notes</a> · <a href="tdeck-plus-v3.blend" download>Packed v3 Blender master</a> · <a href="tdeck-plus-v3.glb" download>Portable GLB model</a> · <a href="../plus/index.html">Plus exploded reveal</a> · <a href="../index.html">First batch</a></p></header>')
 page.write_text(body)
if a.shots==['front']:
 page=OUT/'index.html';body=page.read_text().replace('Inside the T-Deck.','Behind the controls.')
 body=body.replace('Two silent 12-second studies, composed for landscape and vertical. Built from the approved v5 handset, manufacturer mechanical CAD, and a registered board photograph.',
  'A silent 15-second study of the display connector, touch connector and trackball input area. The front controls and display withdraw to reveal the board, with separate landscape and portrait compositions.')
 body=body.replace('The board components are a visual reconstruction of the original T-Deck reference. The Plus battery and GPS are not modeled. The exploded view illustrates assemblies; it is not a service procedure.',
  'The v5 model adds visible front-board detail from the FCC photograph, registered to the existing outline and five shared apertures. Connector roles follow the LilyGO schematic. Small dimensions are estimated, and the photograph differs from the older CAD trackball axis by about 1.84 mm. Unseen display circuitry and ribbon routing are omitted. This is a visual reconstruction, not a service procedure.')
 body=body.replace('../isoglow-study.md',os.path.relpath(HERE/'isoglow-study.md',OUT))
 body=body.replace('</header>','<p><a href="'+os.path.relpath(HERE/'front-pass.md',OUT)+'">Sources, registration and motion notes</a> · <a href="tdeck-plus-v5.blend" download>Packed v5 master</a> · <a href="tdeck-plus-v5.glb" download>Portable GLB</a> · <a href="../library.html">All studies</a></p></header>')
 references=''.join(f'<figure><a href="../plus/references/{name}.png"><img src="../plus/references/{name}.png" alt="{label}" loading="lazy" style="width:100%;height:280px;object-fit:contain"></a><figcaption>{label}</figcaption></figure>' for name,label in [('pcb-front','FCC front board: connectors and trackball input'),('separated-parts','FCC separated display and control assemblies')])
 body=body.replace('<div class="grid">','<details style="margin-bottom:40px"><summary>Reference photographs from the FCC exhibits</summary><div class="grid">'+references+'</div></details><div class="grid">',1)
 page.write_text(body)
