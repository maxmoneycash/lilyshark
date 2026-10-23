# Overnight handoff — completed 17 October 2026

The new **Inside the cover** films are complete in both requested formats:
15 seconds, 30 fps, silent, 1080p, H.264/BT.709. The render and finishing process
completed at 05:49 PDT. Actual encoded-frame review was completed after the
user's daytime continuation, including six key frames and ten opening/closing
frames per orientation, plus full-size close-ups.

- [Landscape film](out/inside/inside-16x9-render.mp4)
- [Portrait film](out/inside/inside-9x16-render.mp4)
- [Review gallery and clean footage](out/inside/index.html)
- [Five-study video library](out/library.html)
- [Editable v4 master](out/inside/tdeck-plus-v4.blend)
- [Portable v4 model](out/inside/tdeck-plus-v4.glb)

The model adds the pouch seams, terminal film, open speaker rim and ceramic
antenna detail supported by the FCC references. The two films use separate
landscape and portrait arrangements and verified withdrawal/turning paths.
All active callouts pass their projected-framing and sightline checks. The
original 59 exterior meshes and all eight earlier final videos are preserved.
See [inside-pass.md](inside-pass.md) for sources, motion choices and limitations.

The interactive `/anatomy/` viewer uses the same v4 GLB, with six systems split
between Main board and Enclosure. Added checks cover picking, complete-lead
isolation, assembly/reset state, reduced motion, and narrow-screen layout.
TypeScript, focused model tests, scoped lint and production build pass. Browser
checks and their limitations are in `out/inside/viewer-review.json`; these are
browser viewport checks, not physical-device certification. Concurrent machine
load caused some extension calls to time out, so their results were checked
separately rather than treating timeouts as success.

Local review URLs while the existing servers run:

- http://127.0.0.1:3016/out/library.html
- http://127.0.0.1:3015/anatomy/

Nothing has been published or deployed. The user extended work through the day;
[day-pass.md](day-pass.md) tracks the continuing render and front-side study.
