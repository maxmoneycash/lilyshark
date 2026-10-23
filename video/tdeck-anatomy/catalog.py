"""Collect completed, validated studies into one local review library."""
import argparse, hashlib, html, json, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
OUT = HERE/'out'
p = argparse.ArgumentParser()
p.add_argument('--viewer',default='http://127.0.0.1:3015/anatomy/')
a = p.parse_args()
studies = [
    ('front','front','Behind the controls.','Display, touch and trackball connections beneath the front layers.','v5 · FCC front-board study'),
    ('teardown','teardown','Open the handheld.','A continuous teardown with a long, fully-open hold and a clean loop.','v4 · FCC M10Q variant'),
    ('inside','inside','Inside the cover.','Power, positioning and sound inside the rear enclosure.','v4 · FCC M10Q variant'),
    ('macro','macro','Brain. Radio. GPS.','Close-ups of the processor, LoRa radio and satellite receiver.','v3 · FCC M10Q variant'),
    ('plus','plus','Beneath the rear shell.','The battery and cover separate to expose the populated board.','v2 · FCC M10Q variant'),
    ('','assembly','An exploded handset.','The exterior assemblies separate and return to the complete device.','v1 · Original T-Deck board study'),
    ('','board','Along the main board.','An early study of the board and its major packages.','v1 · Original T-Deck board study'),
]
models = {
    'front': OUT/'front/tdeck-plus-v5.glb',
    'teardown': OUT/'inside/tdeck-plus-v4.glb',
    'inside': OUT/'inside/tdeck-plus-v4.glb',
    'macro': OUT/'macro/tdeck-plus-v3.glb',
}
cards = []
manifest = []
for directory,shot,title,description,revision in studies:
    folder = OUT/directory
    report = folder/'export-validation.json'
    if not report.exists():
        continue
    records = {item['file']:item for item in json.loads(report.read_text())}
    formats = {}
    for aspect in ['16x9','9x16']:
        stem = f'{shot}-{aspect}-render'
        video = folder/(stem+'.mp4')
        record = records.get(video.name)
        if record is None or not video.exists():
            break
        with video.open('rb') as source:
            digest = hashlib.file_digest(source, 'sha256').hexdigest()
        if digest != record.get('sha256'):
            print(f'SKIP {shot}: {video.name} differs from its validation report', file=sys.stderr)
            break
        required = [folder/(stem+suffix) for suffix in ['.raw.mp4','.blend','-poster.jpg']]
        required.append(folder/'index.html')
        if any(not path.is_file() for path in required):
            print(f'SKIP {shot}: a review or download file is missing', file=sys.stderr)
            break
        relative = str((folder/stem).relative_to(OUT))
        formats[aspect] = {'video':relative+'.mp4','clean':relative+'.raw.mp4',
            'scene':relative+'.blend','poster':relative+'-poster.jpg',
            'duration':records[stem+'.mp4']['duration_seconds']}
    if len(formats)!=2:
        continue
    index = len(cards)
    landscape = formats['16x9']
    gallery = str((folder/'index.html').relative_to(OUT))
    study = {'title':title,'revision':revision,'formats':formats,'gallery':gallery}
    model_link = ''
    model = models.get(shot)
    if model and model.is_file():
        model_report = model.parent/'glb-export.json'
        if model_report.is_file():
            expected = json.loads(model_report.read_text()).get('sha256')
            with model.open('rb') as source:
                digest = hashlib.file_digest(source, 'sha256').hexdigest()
            if digest == expected:
                study['model'] = str(model.relative_to(OUT))
                model_link = f'<a href="{study["model"]}" download>3D model ↓</a>'
            else:
                print(f'OMIT {shot} model: GLB differs from its export report', file=sys.stderr)
    manifest.append(study)
    cards.append(f'''<article data-study="{index}">
<div class="media"><video controls playsinline preload="none" poster="{landscape['poster']}" src="{landscape['video']}" aria-label="{html.escape(title)}"></video></div>
<div class="card-copy"><div class="meta"><span>{index+1:02d} / {html.escape(revision)}</span><span>{landscape['duration']}s · silent · 30 fps</span></div>
<h2>{html.escape(title)}</h2><p>{html.escape(description)}</p><nav aria-label="Files for {html.escape(title)}">
<a data-file="video" href="{landscape['video']}" download>MP4 ↓</a>
<a data-file="clean" href="{landscape['clean']}" download>Clean footage ↓</a>
<a data-file="scene" href="{landscape['scene']}" download>Blender scene ↓</a>
{model_link}
<a href="{gallery}">Review notes ↗</a></nav></div></article>''')

page = '''<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Lilyshark · Hardware studies</title><style>
*{box-sizing:border-box}body{margin:0;background:#f2efe7;color:#252822;font:16px/1.6 Arial,Helvetica,sans-serif}a{color:inherit;text-underline-offset:4px}button,a{touch-action:manipulation}:focus-visible{outline:2px solid #a43758;outline-offset:5px}main{max-width:1480px;margin:auto;padding:0 48px 70px}.top{height:88px;display:flex;align-items:center;justify-content:space-between;border-bottom:1px solid #d3d3c7}.brand{font-size:25px;font-weight:800;letter-spacing:-1px;text-decoration:none}.brand span{color:#a43758;margin-left:12px;font-weight:400}.top>a:last-child{font:11px/1.5 monospace;text-transform:uppercase;letter-spacing:.08em;text-decoration:none}.intro{display:flex;justify-content:space-between;align-items:flex-end;gap:32px;padding:56px 0 38px}.eyebrow,.meta,.format-bar{font:11px/1.6 monospace}.eyebrow{letter-spacing:.1em;text-transform:uppercase;color:#66695d}h1{font-size:clamp(38px,5.5vw,76px);font-weight:400;line-height:1.04;letter-spacing:-.055em;margin:14px 0 0}.intro>p{max-width:365px;color:#66695d;margin:0 0 3px;font-size:15px}.format-bar{display:flex;align-items:center;justify-content:space-between;border-top:1px solid #d3d3c7;padding:18px 0 24px}.formats{display:flex;gap:5px}button{border:1px solid #d3d3c7;background:transparent;padding:10px 15px;font:11px monospace;color:inherit;cursor:pointer}button[aria-pressed=true]{background:#252822;border-color:#252822;color:#f8f6ee}.grid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:44px 28px}.media{background:#13191d;aspect-ratio:16/9;display:flex;justify-content:center}video{width:100%;height:100%;object-fit:contain}body[data-format="9x16"] .media{aspect-ratio:4/3}.card-copy{padding:20px 0 0}.meta{display:flex;justify-content:space-between;gap:16px;color:#707365;font-size:10px}.meta span:last-child{white-space:nowrap}h2{font-size:30px;line-height:1.15;font-weight:400;letter-spacing:-.04em;margin:15px 0 10px}.card-copy>p{margin:0;color:#66695d;font-size:14px}.card-copy nav{display:flex;flex-wrap:wrap;gap:6px 20px;font:11px/1.8 monospace;padding-top:20px}.notes{margin-top:60px;border-top:1px solid #d3d3c7;padding-top:24px;max-width:900px;color:#66695d;font-size:13px}.notes p{margin:8px 0}.notes strong{color:#3f4339;font-weight:500}@media(max-width:760px){main{padding:0 20px 40px}.top{height:72px}.top>a:last-child{font-size:9px}.intro{display:block;padding:32px 0 26px}.intro>p{margin-top:22px;max-width:450px}.grid{grid-template-columns:1fr;gap:34px}.meta{font-size:9px}.format-bar{gap:14px;align-items:flex-start}.format-bar>span{max-width:90px}button{padding:10px}.notes{margin-top:38px}}
</style></head><body data-format="16x9"><main><header class="top"><a class="brand" href="library.html">lilyshark<span>↗</span></a><a href="VIEWER_URL">Explore the 3D model ↗</a></header>
<section class="intro"><div><div class="eyebrow">Hardware studies / T-Deck Plus</div><h1>A closer look<br>inside the handheld.</h1></div><p>Short technical films built from the existing handset model and reference photographs. Choose a format, review a study, or take the clean footage into your edit.</p></section>
<div class="format-bar"><span>STUDY_COUNT studies · two formats</span><div class="formats" role="group" aria-label="Video format"><button type="button" data-format="16x9" aria-pressed="true">16:9 Landscape</button><button type="button" data-format="9x16" aria-pressed="false">9:16 Portrait</button></div></div>
<section class="grid" aria-label="Completed video studies">CARDS</section><footer class="notes"><strong>About the reconstruction</strong><p>The exterior follows the approved Lilyshark handset. Later studies reconstruct the FCC-photographed MIA-M10Q variant; small component dimensions and cable paths remain approximate. Early v1 studies use the original T-Deck board reference and omit the Plus battery and GPS.</p><p>These animations explain assembly relationships. They are not fabrication CAD or service instructions. Each study includes its own source notes and render checks.</p></footer></main>
<script>const studies=MANIFEST;document.querySelectorAll('button[data-format]').forEach(button=>button.addEventListener('click',()=>{const format=button.dataset.format;document.body.dataset.format=format;document.querySelectorAll('button[data-format]').forEach(b=>b.setAttribute('aria-pressed',String(b===button)));document.querySelectorAll('[data-study]').forEach(card=>{const files=studies[Number(card.dataset.study)].formats[format];const video=card.querySelector('video');video.pause();video.poster=files.poster;video.src=files.video;video.load();card.querySelectorAll('[data-file]').forEach(link=>link.href=files[link.dataset.file]);});}));</script></body></html>'''
page = page.replace('VIEWER_URL',html.escape(a.viewer,quote=True)).replace('STUDY_COUNT',str(len(cards)))
page = page.replace('CARDS',''.join(cards)).replace('MANIFEST',json.dumps(manifest).replace('</','<\\/'))
page = page.replace('</style>', '@media(max-width:760px){body[data-format="9x16"] .media{aspect-ratio:9/16}}</style>')
if (OUT/'episodes/index.html').is_file():
    page = page.replace('<footer class="notes">', '<footer class="notes"><p><a href="episodes/index.html">Episode edit guide · preview windows and edit markers ↗</a></p>')
(OUT/'library.html').write_text(page)
(OUT/'library.json').write_text(json.dumps(manifest,indent=2)+'\n')
print('LIBRARY',len(cards),'completed studies',OUT/'library.html')
