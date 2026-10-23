"""Build a local episode/insert guide from checked existing films; no rerender."""
import argparse
import copy
import csv
import html
import json
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
p = argparse.ArgumentParser()
p.add_argument('--skip-stills', action='store_true', help='Reuse existing stills when only editing the page code or copy')
a = p.parse_args()
OUT = HERE / 'out'
GUIDE = OUT / 'episodes'
GUIDE.mkdir(exist_ok=True)
plan = json.loads((HERE / 'episode-inserts.json').read_text())
library = json.loads((OUT / 'library.json').read_text())
studies = {Path(item['formats']['16x9']['video']).parts[0]: item for item in library}
fps = plan['fps']


def tc(frame):
    seconds, f = divmod(frame, fps)
    minutes, s = divmod(seconds, 60)
    hours, m = divmod(minutes, 60)
    return f'{hours:02}:{m:02}:{s:02}:{f:02}'


for key, insert in plan['inserts'].items():
    insert['formats'] = copy.deepcopy(studies[insert['study']]['formats'])
    assert 0 <= insert['start'] < insert['end'] <= insert['formats']['16x9']['duration']
    for aspect, files in insert['formats'].items():
        for field in ['video', 'clean', 'scene']:
            assert (OUT / files[field]).is_file(), files[field]
        poster = GUIDE / f'{key}-{aspect}.jpg'
        files['guide_poster'] = poster.name
        if a.skip_stills:
            assert poster.is_file(), f'Missing still: {poster}'
            continue
        subprocess.run([
            'ffmpeg', '-hide_banner', '-loglevel', 'error', '-y', '-threads', '2',
            '-ss', str((insert['start'] + insert['end']) / 2), '-i', str(OUT / files['video']),
            '-frames:v', '1', '-vf', 'scale=640:-2', '-q:v', '3', '-threads', '2', str(poster),
        ], check=True)
        files['guide_poster'] = poster.name

with (GUIDE / 'insert-markers.csv').open('w', newline='') as output:
    writer = csv.writer(output)
    writer.writerow(['Insert', 'Format', 'Source file', 'In (30 fps)', 'Out exclusive (30 fps)', 'In frame', 'Out frame', 'Note'])
    for insert in plan['inserts'].values():
        start, end = round(insert['start'] * fps), round(insert['end'] * fps)
        for aspect, files in insert['formats'].items():
            writer.writerow([insert['title'], aspect, files['video'], tc(start), tc(end), start, end, insert['note']])

items = ''.join(f'<button type="button" data-episode="{i}" aria-pressed="{str(i == 0).lower()}"><span>{episode["number"]:02}</span>{html.escape(episode["title"])}</button>' for i, episode in enumerate(plan['episodes']))
extra = ''.join(f'<option value="{html.escape(key)}">{html.escape(insert["title"])}</option>' for key, insert in plan['inserts'].items())
page = '''<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Lilyshark · Episode edit guide</title><style>
*{box-sizing:border-box}body{margin:0;background:#f3f0e9;color:#252722;font:15px/1.65 Arial,sans-serif}main{max-width:1400px;margin:auto;padding:24px 40px 60px}header{display:flex;justify-content:space-between;gap:20px;border-bottom:1px solid #d8d6ce;padding:0 0 22px}a{color:inherit;text-underline-offset:4px}header a{font:12px monospace}.eyebrow{font:11px/1.6 monospace;text-transform:uppercase;letter-spacing:.08em;color:#65675e;margin-top:36px}h1{font-size:clamp(32px,5vw,58px);font-weight:500;letter-spacing:-.05em;line-height:1.1;margin:12px 0 18px}.intro{max-width:740px;color:#65675e}.workbench{display:grid;grid-template-columns:310px minmax(0,1fr);border-top:1px solid #d8d6ce;margin-top:30px;gap:32px}.episodes{display:flex;flex-direction:column}.episodes button{font:14px/1.5 Arial;text-align:left;padding:17px 12px;border:0;border-bottom:1px solid #d8d6ce;background:none;display:flex;gap:15px;color:inherit;cursor:pointer}.episodes button span{font:11px/1.8 monospace;color:#65675e}.episodes button[aria-pressed=true]{background:#e9dfdf}.detail{min-width:0;padding-top:24px}h2{font-size:28px;line-height:1.2;font-weight:500;letter-spacing:-.03em;margin:0 0 14px}.formats{display:flex;flex-wrap:wrap;gap:8px;margin:20px 0 12px}button,select{font:12px/1.5 monospace;color:inherit}button{cursor:pointer}.formats button,.play{border:1px solid #c5c4ba;background:transparent;padding:10px 14px}.formats [aria-pressed=true]{background:#252722;color:#f8f6f0}.media{background:#161a1b;aspect-ratio:16/9;display:flex;justify-content:center}.media.portrait{aspect-ratio:4/3}video{max-width:100%;height:100%;width:100%;object-fit:contain}.preview-controls{display:flex;align-items:center;gap:16px;flex-wrap:wrap;margin:14px 0}.window{font:11px monospace}.links{display:flex;flex-wrap:wrap;gap:12px 22px;font:12px/1.7 monospace}.evidence{border-top:1px solid #d8d6ce;padding-top:12px;margin-top:24px}.evidence strong{font-weight:600}.evidence p{margin:10px 0}select{max-width:100%;padding:10px;border:1px solid #c5c4ba;background:#f8f6f0;margin:8px 0 16px}.secondary{font-size:13px;color:#65675e}.scope{border-top:1px solid #d8d6ce;margin-top:40px;padding-top:20px;max-width:850px;font-size:13px;color:#65675e}button:focus-visible,select:focus-visible,a:focus-visible{outline:2px solid #aa3658;outline-offset:4px}[hidden]{display:none!important}@media(max-width:760px){main{padding:20px 18px 40px}.workbench{grid-template-columns:1fr;gap:0}.episodes{max-height:230px;overflow-y:auto;border-bottom:1px solid #d8d6ce}.episodes button{padding:12px}.media.portrait{aspect-ratio:9/16}header a{font-size:10px}.detail{padding-top:26px}}
</style></head><body><main><header><a href="../library.html">lilyshark / hardware studies ↗</a><a href="insert-markers.csv" download>30 fps edit markers ↓</a></header><p class="eyebrow">Production notes / ten episodes</p><h1>Put the hardware in context.</h1><p class="intro">Use these silent inserts under your own explanation. Pick an episode for a suggested moment, then return to the real screen or measurement that proves the point. Your voice stays at its natural speed.</p><div class="workbench"><nav class="episodes" aria-label="Planned episodes">EPISODES</nav><section class="detail" aria-label="Suggested insert"><h2 id="title"></h2><p id="placement"></p><div class="formats" role="group" aria-label="Video format"><button data-format="16x9" aria-pressed="true">16:9 Landscape</button><button data-format="9x16" aria-pressed="false">9:16 Portrait</button></div><div class="media"><video controls playsinline preload="none" aria-label="Suggested hardware insert"></video></div><div class="preview-controls"><button class="play" type="button">Play suggested insert</button><span class="window"></span></div><p id="media-error" role="alert" hidden></p><nav class="links" aria-label="Insert downloads"><a id="captioned" download>Captioned MP4 ↓</a><a id="clean" download>Clean footage ↓</a><a id="still" download>Reference still ↓</a><a id="scene" download>Blender scene ↓</a></nav><p id="insert-note" class="secondary"></p><label for="insert">Browse another hardware detail</label><br><select id="insert">INSERT_OPTIONS</select><div class="evidence" aria-live="polite"><p><strong>Footage still needed:</strong> <span id="proof"></span></p><p><strong>Keep the claim honest:</strong> <span id="limit"></span></p></div></section></div><footer class="scope">This guide maps the 6 October episode plan to the completed films. It does not reverify that plan’s protocol claims or mark its hardware tests complete. Short windows identify fully revealed details; extend a settled clean still or return to the explanation when you need more reading time. Later models follow the FCC M10Q reference variant, with small dimensions estimated. See the source and accuracy notes in the video library. All assets stay local.</footer></main><script>
const plan=PLAN_DATA;let selected=0,aspect="16x9",insertKey=plan.episodes[0].insert,playingWindow=false,loadVersion=0;const video=document.querySelector("video"),select=document.querySelector("select"),error=document.querySelector("#media-error");
function loadInsert(){loadVersion++;playingWindow=false;video.pause();video.preload="none";const item=plan.inserts[insertKey],files=item.formats[aspect];video.poster=files.guide_poster;video.src="../"+files.video;video.load();document.querySelector(".media").classList.toggle("portrait",aspect==="9x16");document.querySelector(".window").textContent=`${item.start.toFixed(2)}–${item.end.toFixed(2)} s · ${item.title}`;for(const [id,field] of [["captioned","video"],["clean","clean"],["scene","scene"]])document.getElementById(id).href="../"+files[field];document.getElementById("still").href=files.guide_poster;document.getElementById("insert-note").textContent=item.note;select.value=insertKey;error.hidden=true;}
function chooseEpisode(i){selected=i;const episode=plan.episodes[i];insertKey=episode.insert;document.querySelectorAll("[data-episode]").forEach(b=>b.setAttribute("aria-pressed",String(Number(b.dataset.episode)===i)));for(const key of ["title","placement","proof","limit"])document.getElementById(key).textContent=episode[key];loadInsert();}
document.querySelectorAll("[data-episode]").forEach(b=>b.addEventListener("click",()=>chooseEpisode(Number(b.dataset.episode))));document.querySelectorAll("[data-format]").forEach(b=>b.addEventListener("click",()=>{aspect=b.dataset.format;document.querySelectorAll("[data-format]").forEach(other=>other.setAttribute("aria-pressed",String(other===b)));loadInsert();}));select.addEventListener("change",()=>{insertKey=select.value;loadInsert();});
document.querySelector(".play").addEventListener("click",async()=>{const item=plan.inserts[insertKey],version=loadVersion;video.preload="auto";if(video.readyState===0){video.load();await new Promise(resolve=>{video.addEventListener("loadedmetadata",resolve,{once:true});video.addEventListener("error",resolve,{once:true});});}if(version!==loadVersion||video.error)return;video.currentTime=item.start;playingWindow=true;try{await video.play();if(video.requestVideoFrameCallback)video.requestVideoFrameCallback(checkFrame);}catch{if(version!==loadVersion)return;playingWindow=false;error.textContent="Use the video’s Play control to start playback.";error.hidden=false;}});function checkFrame(_now,metadata){if(!playingWindow)return;if(metadata.mediaTime>=plan.inserts[insertKey].end-1/plan.fps){video.pause();playingWindow=false;}else video.requestVideoFrameCallback(checkFrame);}video.addEventListener("timeupdate",()=>{if(playingWindow&&video.currentTime>=plan.inserts[insertKey].end){video.pause();playingWindow=false;}});video.addEventListener("error",()=>{error.textContent="The local video could not load. Start the library server and reload this page.";error.hidden=false;});chooseEpisode(0);
</script></body></html>'''
page = page.replace('EPISODES', items).replace('INSERT_OPTIONS', extra)
page = page.replace('PLAN_DATA', json.dumps(plan).replace('</', '<\\/'))
(GUIDE / 'index.html').write_text(page)
(GUIDE / 'edit-guide.json').write_text(json.dumps(plan, indent=2) + '\n')
print(f'EDIT GUIDE: {len(plan["episodes"])} episodes, {len(plan["inserts"])} insert windows, 16 reference stills')
