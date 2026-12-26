# A continuous enclosure teardown

Companion to the v4 close-up tour: a silent ten-second loop with the complete
cover, main board and battery held in view for 3.5 seconds. The same packed v4
master, disconnected cable assemblies and verified motion path are reused.
Landscape and portrait have separate physical arrangements and camera framing.
The patch remains in its bracket throughout this shot.

## Motion plan

| Time | Intent | Candidates | Choice |
| --- | --- | --- | --- |
| 0–3.35 s | Recognize the handset, then expose the internals | flip-reveal, stagger, mask-reveal | Staged withdrawal, lateral separation and flip; no masking of the parts |
| 3.35–6.85 s | Read the relationship between all three assemblies | focus-handoff, annotation-callout | A quiet six-degree camera arc and the INSPECT chapter; omit extra leaders |
| 6.85–9.2 s | Return the parts in the safe reverse order | flip-reveal, stagger, mask-reveal | Reverse the verified path, with the cell seated before the cover |
| 9.2–10 s | Leave a clean edit and loop boundary | focus-handoff, mask-reveal | Static assembled hold, matching the opening frame |

Use the **Concept Explainer** recipe from awesome-ai-motion and its
video-editing route: object → progressive disclosure → readable hold. The
first five seconds establish the object and the open assembly. **Flip Reveal**
supplies the approximately 700 ms physical turns; the shared 180/205-degree
motions use smoothstep endpoints. **Stagger** supplies the ordering principle;
the brief 60 ms UI default is replaced by the actual clearance phases of the
hardware. **Focus Handoff** uses 150 ms power2.inOut and 0.35 inactive opacity
for OPEN / INSPECT / CLOSE. The film does not use a spring or overshoot.

The flip, focus and stagger reference clips have been inspected in the motion
guide. Compare the fully-open hold, opening and closing frames with those
references before accepting the exports. Both ends must match in pose, camera,
lighting and text, so the shot can be repeated without a jump.

The shot uses Cycles with physical materials, AgX, motion blur and the same
rear fill as the enclosure close-ups. This is an explanatory reconstruction of
the FCC M10Q variant, not a service sequence. All source qualifications from
[inside-pass.md](inside-pass.md) apply. No new hardware geometry is introduced.

Completed 17 October 2026 at 10:57 PDT. Both final exports pass the ten-second,
300-frame, 30 fps, 1080p, silent H.264/BT.709 checks. The six key frames and ten
opening/closing frames decoded from each film have been visually reviewed.
Pose, camera and typography endpoints match. The active render settings record
Metal OpenImageDenoise, 64 samples, AgX and a 0.30 motion-blur shutter.

The actual decoded first and last frames differ by a mean 0.40/255 in landscape
and 0.61/255 in portrait after video compression; source endpoints are identical.
The portrait export also played to its ten-second end in the local library.
See `out/teardown/encoded-loop-verification.json` for the pixel comparison.

The same-frame denoising benchmark measured 6.96–9.69 seconds with warm GPU
denoising versus 23.30 seconds with CPU denoising under concurrent machine load.
Decoded stills differ by at most one 8-bit value per channel. The earlier
unfinished CPU attempt is archived separately and excluded from the library.

- Landscape film (`out/teardown/teardown-16x9-render.mp4`)
- Portrait film (`out/teardown/teardown-9x16-render.mp4`)
- Gallery and clean footage (`out/teardown/index.html`)
- Export checks and hashes (`out/teardown/export-validation.json`)
- Denoising comparison (`out/teardown/denoise-benchmark-warm/comparison.json`)
