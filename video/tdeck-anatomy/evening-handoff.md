# Lilyshark anatomy — 17 October evening handoff

Completed: the continuous teardown and front-side study are exported and reviewed
in both orientations. The library contains seven studies and fourteen final clips,
with clean footage, editable scenes and available GLB models.

The final pair exported at 00:42 PDT on 18 October; playback and library checks
followed. Clamshell sleep and low battery delayed the planned evening handoff.
The same render process survived both interruptions and completed after AC power
returned. [Recovery instructions](recover-front.md) cover future interrupted runs.

## Open locally

- [Video library](http://127.0.0.1:3016/out/library.html)
- [Interactive model](http://127.0.0.1:3015/anatomy/)
- [Continuous teardown review](out/teardown/index.html)
- [Front-side review](out/front/index.html)

The local library server serves `video/tdeck-anatomy`. Restart it from the
repository root with `python3 video/tdeck-anatomy/serve.py`. This server supports
video seeking through HTTP byte ranges; the generic Python server did not.
The viewer uses the existing webapp production build. To restart that server:

```sh
cd webapp
PATH="$HOME/.nvm/versions/node/v22.23.2/bin:$PATH" pnpm exec vite preview --host 127.0.0.1 --port 3015 --strictPort
```

These servers are already running at handoff. The normal development command
and build checks are in [the viewer README](../../webapp/anatomy/README.md).

## Daytime additions

**Open the handheld** is a continuous ten-second loop in landscape and portrait.
The cover, main board and battery stay in view during a 3.5-second open hold.
Both exports have passed their format checks, decoded-frame review and loop
comparison. The portrait film also played to the end in the browser.

**Behind the controls** adds the front-board display and touch sockets, the
trackball center switch and four surrounding sensor packages. The new packed
v5 master and GLB preserve the original 59 meshes. Both compositions have passed
their camera and callout checks. Both 15-second films pass their decoded-frame,
playback and seeking review. The portrait player completed all 450 frames at
normal speed with no dropped or corrupted frames and no media error.

The earlier **Inside the cover** pair and six-system viewer were completed
overnight. The library retains the earlier original-board, Plus reveal and
Brain/Radio/GPS studies. All twelve earlier clips retain their recorded hashes.

## Files and editing

Each study supplies a captioned MP4, a clean `.raw.mp4` and a camera/assembly
animated `.blend` for each orientation. The library links available GLBs directly.
Packed masters and assembled GLBs retain the model's named assemblies and textures;
GLBs do not contain the film animation.

- [Teardown landscape](out/teardown/teardown-16x9-render.mp4)
- [Teardown portrait](out/teardown/teardown-9x16-render.mp4)
- [Front-side landscape](out/front/front-16x9-render.mp4)
- [Front-side portrait](out/front/front-9x16-render.mp4)
- [v5 packed model](out/front/tdeck-plus-v5.blend)
- [v5 portable model](out/front/tdeck-plus-v5.glb)
- [Front source and motion notes](front-pass.md)
- [Editing guide and useful hold points](edit-notes.md)
- [ISO-GLOW implementation study](isoglow-study.md)

The interactive viewer remains on the reviewed v4 GLB with six systems. The
front-side v5 model is a separate editing/download asset.

## Reproduce and verify

```sh
sh video/tdeck-anatomy/render-teardown.sh
sh video/tdeck-anatomy/render-front.sh
video/tdeck-anatomy/.venv/bin/python video/tdeck-anatomy/verify_delivery.py --require front teardown
```

The scripts prefer the separate native Blender 4.5.13 installation and local
Python environment on this Mac. They use Cycles, 64 samples, Metal GPU denoising,
1080p and 30 fps. No paid rendering service or browser capture is involved.
The raw-footage check rejects missing frames before annotation encoding, and
the catalog only lists final videos whose hashes still match their validation
reports. Model downloads also require a matching export hash.

The final delivery audit checks fourteen MP4 hashes, the available GLBs and packed
masters, seven review pages and 185 local links. Browser checks confirm both format
buttons update every study's downloads, with no horizontal overflow in the checked
wide and narrow layouts. The interactive viewer still serves the reviewed v4 model.
Evidence is in [the delivery audit](out/delivery-verification.json),
[front-film review](out/front/final-review.json) and
[library review](out/final-library-review.json).

## Accuracy

The exterior follows the approved Lilyshark model. Internal detail follows the
FCC-photographed M10Q variant and LilyGO schematic. Fine markings come from the
unaltered reference photographs. Small dimensions, heights and cable paths are
estimates. The front photograph and older CAD leave a documented 1.84 mm
trackball-axis difference. The user's exact GPS revision remains unverified.

No hidden LCD circuitry, ribbon route, shield internals or electrical animation
has been invented. The films show assembly relationships, not service procedures.
A future accuracy pass needs measurements or photographs of the user's own unit.

Everything remains local. Nothing has been published, deployed or committed.
