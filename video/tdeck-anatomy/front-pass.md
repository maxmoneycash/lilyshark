# Behind the controls — front-side study

A new v5 master extends the completed v4 reconstruction. The film reveals the
front of the board beneath the display and controls. Keep the original 59
exterior meshes, their rest transforms and material slots unchanged, and retain
all v1–v4 assets. Both compositions are silent, 15 seconds, 30 fps, at
1920 × 1080 and 1080 × 1920.

## Evidence and model scope

The FCC front-board photograph is `out/plus/references/pcb-front.png` from the
existing 8633124/8633125 reference set. It shows an 18-contact display socket,
a six-contact touch socket, a center switch and four surrounding packages.
The original image is packed and mapped onto front-facing surfaces, with
geometric relief for visible connector housings, contacts, switch and packages.
The source pixels remain unchanged. Photographic registration and small heights
are estimates, not PCB manufacturing coordinates.

The published [LilyGO schematic](https://github.com/Xinyuan-LilyGO/T-Deck/blob/1dddf6e0d3aaa74cd4e10ba02938865b99682391/schematic/schematic.pdf)
identifies P2 as the 18-pin display interface, P4 as the six-pin touch interface,
UZ1–UZ4 as AN48841B devices and T1 as the trackball contact assembly. The existing
local copy in `gadgets-sh/public/schematics/lilygo-t-deck-plus/1.pdf` has SHA-256
`c3dcd1de8cc7966c69c5bff182deb41c776ee36d4c3a1e32afbc2a5164269ff4`.
The schematic was inspected as text and a rendered page. These electrical roles
support labels; they do not establish unobserved wiring or exact part heights.

The front image and rear reconstruction have different photographic perspective.
The registration uses the outline and five shared apertures. Its report records
the warp, inverse-map residuals and remaining trackball-axis difference from the approved CAD.
The current registration leaves a 1.84 mm axis difference; the source photograph
and older mechanical model are not treated as an exact measured assembly. This is texture
registration to an existing mechanical envelope, not a new claim of precision.
Do not add speculative display circuitry, ribbon routing, sensor field lines or
unseen layers. Moving front assemblies are explanatory separated parts.

## Motion plan

Use the **Concept Explainer** recipe and **video-editing** route from
awesome-ai-motion. The first five seconds introduce the handset, reveal the
front layers, and hold the first clear view. Each scene has one claim.

| Time | Intent | Candidates | Selected behavior |
| --- | --- | --- | --- |
| 0–3.7 s | Reveal the board behind the familiar controls | stagger, mask-reveal, annotation-callout | Withdraw the front controls, then display; slide sideways only after lifting clear |
| 3.7–6.5 s | Locate the display connection | annotation-callout, focus-handoff | One anchored callout: 18-pin display connector |
| 7.2–9.9 s | Distinguish the touch connection | annotation-callout, focus-handoff | Reframe and hand off to the six-pin touch connector |
| 10.5–13.2 s | Show the trackball input area | annotation-callout, focus-handoff | Center switch and surrounding direction sensors in one close-up |
| 13.2–15 s | Restore the assembly relationship | stagger, mask-reveal | Pull back to the separated front layers and finish with a stable hold |

**Stagger** supplies the ordering principle: its default 0.55 s power3.out
motion and 0.06 s interval are reference values, with physical withdrawal
lengthened where clearance requires it. Avoid waiting on a long list of parts;
move only meaningful assembly groups. **Annotation Callout** uses a 0.65 s line
draw, text reveal around 1.22 s, 0.12 s text stagger and at least 0.5 s of fully
revealed reading time. **Focus Handoff** uses 150 ms power2.inOut and inactive
opacity 0.35, with only one chapter active. Mask Reveal was considered but is
not used to hide mechanical intersections.

The three selected effect cards and their reference clips have been inspected
in the existing motion-guide study. Reuse the established film typography and
lighting. Check both orientations at opening, each completed callout, and the
ending. Validate geometry, assembly clearances, framing and callout sightlines
before full rendering; inspect frames decoded from the final MP4s afterwards.

The v5 master currently contains 798 meshes, including separate surfaces and
contacts. All original 59 mesh geometries, material-slot names and rest
transforms pass preservation checks. A dense local registration check finds no
fold in the image mapping. A 1,501-pose audit per format checks the Z envelopes
after withdrawal: 60 mm front-layer clearance, 36.4 mm display clearance and
19.93 mm between moving layers. Initial seated/interlocking parts are preserved;
this is not a full swept-triangle collision audit.

Camera and surface proofs are complete. Both 450-frame compositions pass the
active callout framing and sightline checks: 84 display, 81 touch and 81 trackball
frames per format. Six Eevee composition proofs per format and two representative
Cycles material close-ups have been visually inspected. One Eevee preview process
reported a Metal shader exception during shutdown after writing its artifacts;
the subsequent Cycles proof process exited successfully.

The full Cycles pair started at approximately 18:04 PDT on 17 October 2026,
using 64 samples and Metal OpenImageDenoise. The landscape pass finished rendering
at 21:34 and its early captioned encode completed at 21:35. Its 450-frame,
15-second export passes the codec, color, dimensions and silence checks. Six key
frames, ten motion frames and full-size details have been visually reviewed.
It played to the end in Polar and can seek to all three close-ups. Both final
exports completed at 00:42:53 PDT on 18 October. The final landscape SHA-256
exactly matches `out/front/early-landscape/validation.json`, so that review
applies to the delivered file.
The Mac entered clamshell sleep at 18:13:35 PDT and woke at 20:41:25; the same
render process continued afterwards. This interrupted the evening estimate.
It entered clamshell sleep again at 21:52:42 on 3% battery, with brief maintenance
wakes afterwards. A 23:42 power check showed 2% battery. The same process remained
alive and advanced during available wake time. AC power was restored by 23:55;
the same process completed all 900 frames and exited successfully. No restart
was needed. [Recovery instructions](recover-front.md) remain available for future
interrupted renders.
The v5 GLB remains a separate downloadable asset; the interactive viewer continues
to use its reviewed v4 model.

Browser review found that the generic local HTTP server did not support video
seeking. `serve.py` now supplies byte ranges, checked through HTTP integration
tests and actual browser seeks. Both new finishers also replace captioned MP4s
atomically; failed-encoder tests preserve the previous export.

The final portrait review inspected six decoded key frames, ten motion samples
and full-size display, touch and trackball close-ups. Its Arc library player
finished all 450 frames at normal speed, with zero dropped or corrupted frames
and no media error. Seeking to 9.2 seconds presented the expected frame. The
landscape and portrait library links match all seven studies' manifests, with
no horizontal overflow in the checked wide and narrow layouts. The existing
browser configuration produced CSS widths of 1309 and 354 pixels; this was not
a physical phone test. See `out/front/final-review.json` and
`out/final-library-review.json` for the evidence and browser limitations.

18 October morning update: the unchanged v5 GLB now also powers the nine-system
interactive viewer. See [the viewer notes](../../webapp/anatomy/README.md) and
[the morning work record](18-october-overnight.md). The films above are unchanged.
