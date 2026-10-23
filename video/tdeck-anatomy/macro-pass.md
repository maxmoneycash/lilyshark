# Brain, Radio, GPS — macro pass

Continue the approved Plus reconstruction as a separate v3 master and a silent
15-second film in 1920 × 1080 and 1080 × 1920, 30 fps. The original 59 meshes and
the two earlier batches remain source assets.

## Geometry and evidence

Use the same FCC exhibits, 8633124 and 8633125, documented in `plus-pass.md`.
The PCB overview establishes placement; the separate GPS photograph supplies
the daughterboard's higher resolution surface and visible component arrangement.
The MIA-M10Q package is 4.5 × 4.5 × 1.0 mm, from u-blox's MIA-M10Q data sheet.

The part list for this pass is: two shield-lid perimeter seams and substrate
ledges; solder fillets at the existing module contacts and passive ends; three
hollow connector housings with contacts and mounting tabs; a high-resolution
GPS daughterboard surface, ten observed small packages with terminations,
backup-cell rim and welded tab, four daughterboard solder connections, and an
RF socket with an annular contact, insulator and center pin. Add the observed
main-board radio RF socket. These details receive separate metal, resin,
ceramic and solder materials. Heights and small radii remain estimates.

Keep the photographed markings. Do not invent etched routing, pin assignments,
shield interiors or hidden flex paths. A display ribbon is visible in the
opened-case and separated-parts photographs, but its full assembled path is
not reconstructed in this pass.
The user's own GNSS revision is unconfirmed: identify the M10Q variant in the
film and gallery. This is a visual reconstruction, not a manufacturing model.

The GPS region of the overview photograph is covered beneath the new
daughterboard, preventing a second baked-in socket from appearing behind it.
That surface repair is not another physical board. RF rings have open centers
and outward-facing closed geometry. Original exterior preservation, sampled
battery clearance and visible print handedness are checked before rendering.
The open-case photograph also establishes the side-entry connectors: Grove
opens toward the adjacent board edge; the battery and speaker headers open
parallel to the board. Roofs, back walls, contacts and tails follow that direction.

## Film intent and timing

| Time | Intent | Motion |
| --- | --- | --- |
| 0–2 s | Locate the electronics inside the handset | Rear shell and battery withdraw; camera approaches the processor |
| 2–6 s | Identify the processor module | A small camera drift, then a settled ESP32-S3 callout |
| 6–10 s | Identify the LoRa radio | Camera travels along the same board; SX1262 module hold |
| 10–13 s | Read the GPS daughterboard | Approach the MIA-M10Q; preserve surrounding cell and RF socket |
| 13–15 s | Reconnect the details to the complete object | Pull back and close; final still hold |

Motion guide: [awesome-ai-motion](https://github.com/gongnyang/awesome-ai-motion).
Candidates from its decision tables: **focus-handoff**, **annotation-callout**,
and **mask-reveal**. Use the first two; omit mask-reveal so the object is visible
immediately. Recipe: **Concept Explainer**, expanded to three physical subjects
over 15 seconds. Follow the video-editing route's single claim per beat and
readable holds. The first five seconds reveal where the processor sits.

Focus Handoff: one active chapter at a time, inactive opacity 0.35, 150 ms
power2-in-out transition. Extend the card's short holds to the film's 3–4 second
beats. Do not scale physical parts. Annotation Callout: 0.65 s leader, then
0.35 s power3-out label and a 0.12 s subtitle stagger; at least 0.5 s fully
readable hold. Labels begin after the macro camera has settled. Movement is
deterministic; landscape and portrait use separate framing and annotation space.

Anatomy and Anatomy Reveal supply the assembly, anchor and physical-part
approach. Their default SVG/paper style is adapted to the user's requested
realistic Blender materials and existing photographic surface references.

The local Focus Handoff and Annotation Callout reference clips were inspected
at their completed states. Compare against the film's 4.3, 8.3 and 11.9 second
holds: one active chapter, one anchored leader, and a clear label after the
line completes. The reference's red accent is adapted to Lilyshark green.

The cover lifts 50 mm normal to the board before sliding aside; the battery
lifts 26 mm before lateral travel. The return seats the battery before the
cover descends. Every baked frame checks rear-floor plane separation when the
battery and case X envelopes overlap. This targeted check prevents the obvious
rear-wall crossing; it is not a complete mesh collision audit or service sequence.
Final animations use Eevee at 32 samples, matching the earlier batches;
the full-size macro stills use 48 samples.

## Rebuild

Requires the completed packed v2 master in `out/plus/`, Blender 4.5, FFmpeg and
Python with Pillow. Run `sh video/tdeck-anatomy/render-macro.sh` from the repo.
`macro_pipeline.py -- --preview-first` emits three full-size macro stills per
aspect before the two animations. `--stills` renders only the requested times;
`--skip-build` reuses the v3 master. Both commands preserve earlier batches.

The gallery links captioned MP4s, clean footage, packed animated scenes and the
unanimated v3 master. `export-validation.json` records final stream checks and
hashes. Each film also has an annotation report checking every active anchor
against the clear image area and recording the completed-label hold duration.

## Completed review

Both captioned exports passed stream validation: 450 frames, 15 seconds, 30 fps,
H.264, YUV 4:2:0, BT.709, silent, in their respective 1080p orientations. Six
extracted frames and ten opening/closing frames per format were visually
reviewed. The final opening lifts the cover clear before lateral motion, and
the final closing returns the battery before the cover seats.

The three callouts have approximately 2.11, 1.51 and 1.01 seconds of fully
revealed hold before fading. Their projected anchors remain in the clear macro
area throughout their active frames. All 59 original meshes retain their
geometry and rest placement, the sampled rear battery gaps and label orientation
checks pass, and the six earlier videos retain their original recorded hashes.
The GLB's embedded buffers/images, named assemblies and source-master hash were
checked. No interactive browser viewer was built or tested in this pass.
