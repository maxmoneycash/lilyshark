# Lilyshark · T-Deck anatomy films

The finished films are too large for this repository. A path that starts with
`out/` is where the scripts in this folder write them.

The interactive web viewer at **`/anatomy/`** uses the v5 model. It has orbit,
reversible teardown scrubbing, picking and isolation for nine systems: Brain,
Radio, GPS, Battery, GPS antenna, Speaker, Display, Touch and Trackball. See the
[viewer notes](../../webapp/anatomy/README.md).

The episode edit guide (`out/episodes/index.html`) maps the completed films to the
ten-episode plan, with suggested windows, both formats, reference stills and
30 fps edit markers. [Render recovery](render-recovery.md) supplies an optional
checkpoint path for future long renders, verified with an interrupted real scene.

The video library (`out/library.html`) gathers the completed studies, with a
format switch and downloads for captioned footage, clean footage and editable
Blender scenes. The v3–v5 studies also offer their portable GLB models directly.
Serve this directory locally to review the videos:

```sh
python3 video/tdeck-anatomy/serve.py
# http://127.0.0.1:3016/out/library.html
```

The catalog verifies each final MP4 against its recorded SHA-256 before listing
it, and requires the review page, poster, clean footage and editable scene to
exist. The front and continuous-teardown finishers also decode and count raw
frames before writing captioned footage, so an interrupted render is rejected.
Captioned files replace the previous export atomically after FFmpeg succeeds.
The local server supports single HTTP byte ranges so the video controls can seek;
its behavior is based on [RFC 9110 range requests](https://www.rfc-editor.org/rfc/rfc9110.html#name-range).
The earlier generic Python server played these files but reported no seekable range.

Check the library's videos, models, packed masters and local links with:

```sh
video/tdeck-anatomy/.venv/bin/python video/tdeck-anatomy/verify_delivery.py
# Add --require front teardown to require both daytime studies in the library.
video/tdeck-anatomy/.venv/bin/python -m unittest discover -s video/tdeck-anatomy -p test_serve.py
```

## Open the handheld

A continuous ten-second teardown keeps the rear cover, board and battery in
view during a 3.5-second open hold, then returns to the assembled handset.
Landscape and portrait use separate arrangements. Both films are complete,
validated and visually reviewed, with matching pose, camera and typography at
the loop boundary. See the [motion and validation notes](teardown-pass.md).

Teardown gallery (`out/teardown/index.html`) ·
Landscape MP4 (`out/teardown/teardown-16x9-render.mp4`) ·
Portrait MP4 (`out/teardown/teardown-9x16-render.mp4`)

Rebuild with `sh video/tdeck-anatomy/render-teardown.sh`. The new render uses
Metal OpenImageDenoise when Metal is available; the benchmark and comparison
images are recorded beside the exports. A cancelled render stops before the
finishing step.

## Behind the controls

The v5 front-side study adds the photographed display connector, touch connector,
center switch and surrounding sensor packages. The front controls and display
withdraw to expose the board, followed by three labeled close-ups. The original
59 meshes remain unchanged. Registration uses the board outline and five shared
apertures; the remaining 1.84 mm trackball-axis difference from the older CAD is
recorded explicitly. Small dimensions and heights are estimates.

Both 15-second films are complete and reviewed. Each has 450 frames at 30 fps,
silent H.264/BT.709 at 1080p, with a separate landscape or portrait composition.
Decoded key frames, movement samples and full-size close-ups have been inspected;
both films played to the end in the browser. The library now contains seven
studies and fourteen final clips. See the [source and motion notes](front-pass.md).

Front-side gallery (`out/front/index.html`) ·
Landscape MP4 (`out/front/front-16x9-render.mp4`) ·
Portrait MP4 (`out/front/front-9x16-render.mp4`)

```sh
sh video/tdeck-anatomy/render-front.sh
```

For preview images, run `front_pipeline.py` in Blender with `--skip-build
--stills 0,2.9,5.8,9.2,12.4,14.8 --scale 0.5 --engine eevee`.
The packed v5 master (`out/front/tdeck-plus-v5.blend`) and
portable GLB (`out/front/tdeck-plus-v5.glb`) also supply the current interactive
viewer. The earlier v4 assets remain available.

## Inside the cover

The fourth pass follows the battery pouch, ceramic GPS antenna and speaker.
The cover withdraws before turning. During the antenna close-up, the patch and
its disconnected coax lift clear of the bracket and tip toward the camera.
Landscape uses a horizontal arrangement; portrait has a separate stacked layout.
Both are 15-second silent studies. See the [film plan and checks](inside-pass.md).

The v4 master adds photo-supported pouch seals, terminal film, a rounded speaker
rim and the patch antenna's ceramic and metal surfaces. Its 693 meshes include
printed surfaces and separate small details, not 693 verified physical parts.
The original 59 exterior meshes retain their geometry, rest transforms and
material assignments. Older masters and films remain available below.

```sh
sh video/tdeck-anatomy/render-inside.sh
```

This pass defaults to Cycles, 64 samples, Metal when available, 30 fps and 1080p.
The shell script uses the separate native Blender 4.5.13 installation at
`~/.cache/lilyshark-tools/Blender-4.5.13-arm64.app` on this Mac, or `blender` on
PATH elsewhere. Override with `BLENDER_BIN`, `PYTHON_BIN`, `RENDER_ENGINE` or
`RENDER_SAMPLES`. The finishing step needs Pillow and FFmpeg; the local `.venv`
provides Pillow on Apple Silicon. The installed system Blender is unchanged.

For an inexpensive preview, run `inside_pipeline.py` in Blender with
`--skip-build --stills 0,2.65,5.6,9.1,12.2,14.8 --scale 0.5 --engine eevee`.
The pipeline verifies the master, checks the motion, exports an assembled GLB,
and saves an animated scene and projected annotation timeline for each format.
Full renders also check the active callout sightline on every frame.

Completed 17 October 2026 at 05:49 PDT. Both final Cycles exports passed the
15-second, 450-frame, 30 fps, silent H.264/BT.709 checks. Every active annotation
has a clear sightline in both formats. The six key frames and ten opening/closing
frames extracted from each encoded film have been inspected. All eight earlier
finished videos still match their recorded hashes.

Enclosure review gallery (`out/inside/index.html`) ·
Landscape MP4 (`out/inside/inside-16x9-render.mp4`) ·
Vertical MP4 (`out/inside/inside-9x16-render.mp4`) ·
Packed v4 master (`out/inside/tdeck-plus-v4.blend`) ·
Portable GLB (`out/inside/tdeck-plus-v4.glb`)

## Brain, Radio, GPS

**Brain, Radio, GPS** is the third pass: a 15-second macro tour of the ESP32-S3,
SX1262 LoRa module and MIA-M10Q daughterboard. The v3 model adds shield seams,
open connector housings, solder fillets, annular RF sockets and a higher resolution
GPS surface, while preserving the approved exterior.

Macro review gallery (`out/macro/index.html`) ·
Landscape MP4 (`out/macro/macro-16x9-render.mp4`) ·
Vertical MP4 (`out/macro/macro-9x16-render.mp4`) ·
Packed v3 master (`out/macro/tdeck-plus-v3.blend`) ·
Portable GLB (`out/macro/tdeck-plus-v3.glb`) ·
[Macro geometry and motion notes](macro-pass.md)

Rebuild with `sh video/tdeck-anatomy/render-macro.sh`. For preview frames only:

```sh
blender -noaudio -b --python-exit-code 1 \
  --python video/tdeck-anatomy/macro_pipeline.py \
  -- --stills 0,1.5,4.3,8.3,11.9,14.8 --scale 0.5
```

The model depicts the FCC-photographed M10Q variant. Small contact shapes,
connector sections and internal heights remain photo-derived estimates; the
user's own GPS revision has not been verified. The film's footer retains this
reconstruction context. It does not show hidden shield interiors or invent a
display-ribbon route.

The v3 master contains 683 meshes, including separate surfaces and contact
details; this is not a count of independently verified physical components.
The GLB embeds its textures and retains named assemblies in their assembled
pose, in meters with Y vertical. Animated Blender scenes retain the film's
camera movement and assembly motion for further editing.

Completed 16 October 2026. Both final macro exports passed: 15 seconds, 450
frames, 30 fps, the intended 1080p orientation, H.264, YUV 4:2:0, BT.709 and no
audio. The review inspected six extracted frames and ten opening/closing frames
per format. Callout anchors passed their checks on every active frame; all 450
poses passed the targeted rear-floor separation check. These checks do not
constitute a complete mechanical collision audit.

The original 59-mesh comparison, sampled battery clearance and print-handedness
checks passed. All six earlier finished MP4s still match their recorded hashes.
Reports, final file hashes, clean footage and both animated scenes are linked or
stored beside the new gallery in `out/macro/`.

## Plus internal reveal

The **Plus internal reveal** is the second pass. The rear case turns to show its
speaker and ceramic GPS antenna; the 2000 mAh pouch battery lifts out, exposing
the populated PCB and MIA-M10Q daughterboard. It uses the manufacturer's FCC
internal photographs and keeps the approved 59-mesh exterior intact.

Plus review gallery (`out/plus/index.html`) ·
Landscape MP4 (`out/plus/plus-16x9-render.mp4`) ·
Vertical MP4 (`out/plus/plus-9x16-render.mp4`) ·
Packed Plus master (`out/plus/tdeck-plus-v2.blend`) ·
[Sources, accuracy and motion notes](plus-pass.md)

Both formats are 12-second silent inserts. The photographed M10Q GNSS variant
is identified in the films; the exact GNSS revision in the user's unit is not
confirmed. Battery dimensions, package heights and wire paths are photo-derived
estimates. The first batch below remains available as a separate study.

Rebuild the Plus pass with `sh video/tdeck-anatomy/render-plus.sh`. The pipeline
runs its build, verification and two renders in one Blender process, then adds
captions and builds the gallery. To inspect six half-size preview frames first:

```sh
blender -noaudio -b --python-exit-code 1 \
  --python video/tdeck-anatomy/plus_pipeline.py \
  -- --skip-build --stills 0,1.6,4.6,6.1,7.8,11.8 --scale 0.5
```

The Plus master contains 409 meshes and five wire curves. That count includes
separate printed surfaces and terminals, not 409 verified physical parts.

Completed 16 October 2026. Both final Plus exports passed: 12 seconds, 360 frames,
30 fps, H.264, YUV 4:2:0, BT.709, correct 1080p orientation and no audio.
The final review checked six extracted frames per format and full-size label
details. Original-mesh preservation, the sampled battery clearance and visible
label orientation checks also passed. Reports and final hashes are in
`out/plus/export-validation.json`, `model-verification.json` and
`fit-verification.json`. Clean footage and animated scenes are linked from the
gallery alongside three of the original reference photographs.

## First batch

Continuation of the approved Lilyshark v5 reconstruction and gadgets.sh board study.
The first batch is two silent 12-second inserts, each in 16:9 and 9:16 at 30 fps:

1. **Inside the T-Deck** — the casing opens, eight assemblies separate, the camera
   moves around to the populated rear face, and the device closes again.
2. **The board, up close** — an uninterrupted macro study of the photographed board,
   with separate holds on the ESP32-S3 processor and LoRa module.

## Source inventory, 15 October 2026

| Existing work | Location | Use |
| --- | --- | --- |
| Verified CAD/photo master | `~/tdeck-cad/tdeck_v5_verified.blend` | Approved 59-mesh exterior, 35 individual keys |
| Product studio | `~/Downloads/lilyshark-assets/3d/tdeck_studio.blend` | Packed textures, physical materials, original geometry |
| Web derivative | `webapp/public/models/tdeck-plus/tdeck-plus-v5.glb` | Lossless geometry, 198,508 triangles; source provenance |
| Assembly grouping | `~/gadgets-sh/scripts/models/teardown-tdeck-master.py` | Eight existing groups |
| Board registrations | `~/gadgets-sh/public/tdeck-board-data.js` | 11 major packages and 39 small relief packages |
| Circuit study | `~/gadgets-sh/docs/tdeck-circuit-exploration.md` | Verified U1, U5 and U0 registrations; source limits |
| Existing video preferences | `video/series/editing-preferences.md` | Silent inserts, readable holds, Lilyshark branding |

Original work is left in place. These scripts make a new, packed Blender scene.

## First-batch geometry specification

The handset measures 73.140 × 114.984 × 21.870 mm in the approved reconstruction.
The long antenna is preserved; the assembly shots frame the handset and antenna base.
The original eight assemblies are front frame, printed acrylic, LCD, trackball,
35-key keyboard, PCB/USB, antenna and rear shell/hardware.
The manufacturer's mechanical LCD body is added from the cached, uncompressed
STEP conversion (`assets/pcb-mechanical.glb`). Its geometry is retained and fitted
0.6 mm below the approved cover glass. This makes the display a physical module
when separated. The new master contains 301 meshes, including the hidden original
mechanical board envelope retained for comparison.

The illustrated board follows the existing 406 × 594 pixel photo registration:
substrate, four mounting holes, 11 major packages, 39 relief packages, package
contacts, and beveled edges. Materials distinguish solder mask, package resin,
ceramic, nickel and metal shields. The ESP32 module's antenna region remains flat
on its own substrate; the shield is a separate raised solid. Photo detail remains
at its original resolution. There are no generated traces or fabricated pin nets.

**Accuracy boundary:** enclosure geometry is CAD/photo-derived. Board placement,
heights and contact shapes are illustrative, based on the manufacturer's original
T-Deck board photo, not a measured Plus PCB. Battery, GPS, cable routing, front-side
electronics and hidden shield interiors are absent. The exploded view communicates
assembly relationships, not a service/disassembly sequence or clearance certification.
The films carry a visible reconstruction caption. See `assets/SOURCE-NOTICE.txt`.

## Motion direction

Skills: Anatomy, Anatomy Reveal, and
[awesome-ai-motion](https://github.com/gongnyang/awesome-ai-motion).
Anatomy's parts/assembly approach is adapted to the requested realistic Blender
materials, preserving the approved model and photographed print rather than using
the skill's default four-tone SVG renderer.

Candidates considered from the decision table: **stagger**, **annotation-callout**,
and **mask-reveal**. Stagger and annotation reference clips were inspected at their
start, middle and completed states. Chosen effects: staggered separation with a
0.06-second assembly delay and power3-out easing; annotation leader drawing over
0.65 seconds, followed by a readable hold. Mask-reveal is omitted to keep focus on
the object. Separation is slowed from the card's 0.55 seconds to 1.35 seconds so
physical layers remain legible. No spring overshoot on fitted hardware.

Recipe: **Concept Explainer**, adapted from title → progressive disclosure → focus
to handset → separated layers → exposed board. The **Educational Opening Hook**
guides the first five seconds: recognize the object, see the casing open, then
hold on what is inside. Video-editing route: one physical subject per beat, settled
labels, silent footage for natural-speed narration. The timeline is deterministic.

| Seconds | Assembly film intent |
| --- | --- |
| 0–1.0 | Recognize the handset, already visible |
| 1.0–2.8 | Outer layers lead the staggered separation |
| 2.8–4.2 | Read the separated assembly |
| 4.2–7.0 | Orbit to reveal the populated rear face |
| 7.0–9.0 | Hold on the internals |
| 9.0–11.1 | Close while returning to the front |
| 11.1–12.0 | Final assembled hold |

## Build and render

Requires Blender 4.5 and FFmpeg on PATH. The studio is a local asset prerequisite;
pass `--studio` when it lives elsewhere. All textures are packed in the result.

```sh
blender -b --python video/tdeck-anatomy/build.py
blender -b video/tdeck-anatomy/out/tdeck-anatomy-v1.blend \
  --python video/tdeck-anatomy/render.py -- assembly 16x9
blender -b video/tdeck-anatomy/out/tdeck-anatomy-v1.blend \
  --python video/tdeck-anatomy/render.py -- assembly 9x16
blender -b video/tdeck-anatomy/out/tdeck-anatomy-v1.blend \
  --python video/tdeck-anatomy/render.py -- board 16x9
blender -b video/tdeck-anatomy/out/tdeck-anatomy-v1.blend \
  --python video/tdeck-anatomy/render.py -- board 9x16
```

Use `--stills 0,2.8,5,8,11.9 --scale 0.5` to inspect framing before rendering.
Use `--engine cycles --samples 64` for a path-traced export. The default animation
engine is Eevee with physical materials, shadow jitter and motion blur. Output
names include `render`; these are rendered reconstructions, not device recordings.

Each animation command writes a clean `.raw.mp4`, a fully animated `.blend`, and
a `.timeline.json` containing projected label anchors. Finish a captioned export:

```sh
python3 video/tdeck-anatomy/finish.py \
  video/tdeck-anatomy/out/assembly-16x9-render.timeline.json
```

The clean video can be used as B-roll; retain an appropriate reconstruction label
in the edit. `finish.py` uses Pillow, FFmpeg and macOS Arial/Menlo fonts. The finished
MP4 contains Lilyshark branding and the illustration caption, with no dialogue.
Read [the ISO-GLOW study](isoglow-study.md) for the reference's implementation and
how its camera, assembly and annotation behavior informs these films.

Render and finish the entire batch, then create the local review gallery:

```sh
video/tdeck-anatomy/render-batch.sh
python3 video/tdeck-anatomy/review.py
open video/tdeck-anatomy/out/index.html
```

`review.py` checks all four finished exports for 12 seconds, 360 frames, 30 fps,
the intended 1080p orientation, H.264-compatible pixel format and no audio stream.
It records file hashes in `out/export-validation.json` and extracts six review
frames per film. The gallery links the captioned film, clean footage, contact
sheet and editable animated Blender scene for each format.

`verify_model.py`, run inside Blender, compares all 59 original meshes against
the approved studio: vertex coordinates, topology, material slot names and rest
transforms. The recorded comparison passes with zero differences. This check
does not certify the newly illustrated board geometry or mechanical clearances.
The 301 meshes in the new scene include separate contacts and material surfaces;
that count does not represent 301 verified physical components.

Generated renders and Blender scenes live under the ignored `out/` directory.
The scripts, reference assets, provenance and study are the reproducible source.

## Completed batch, 16 October 2026

Open the local review gallery (`out/index.html`).

| Film | Landscape | Vertical |
| --- | --- | --- |
| Exploded assembly | 1920 × 1080 MP4 (`out/assembly-16x9-render.mp4`) | 1080 × 1920 MP4 (`out/assembly-9x16-render.mp4`) |
| Board close-up | 1920 × 1080 MP4 (`out/board-16x9-render.mp4`) | 1080 × 1920 MP4 (`out/board-9x16-render.mp4`) |

All four exports passed the checks above: 360 frames, 12 seconds, 30 fps,
H.264, YUV 4:2:0, BT.709 and no audio. The review used six extracted frames per
film plus larger checks of the component labels. Landscape and portrait callouts
were adjusted to clear the case and the photographed components. This was frame
and stream validation, not a claimed mechanical collision audit.

The packed Blender master (`out/tdeck-anatomy-v1.blend`) and four animated variants
are editable. Clean `.raw.mp4` exports are linked from the gallery. Keep the
reconstruction context when using them in a longer edit. Macro surface lettering
is limited by the original photograph's resolution.
