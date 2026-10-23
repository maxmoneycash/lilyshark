# Inside the enclosure — overnight pass

Started 2026-10-17 at 02:14 America/Los_Angeles. Morning handoff target: 07:00.
Continue the approved exterior and FCC M10Q reconstruction as a separate v4
master. Deliver a silent 15-second clip in 1920 × 1080 and 1080 × 1920, with
clean footage, editable Blender scenes, a portable model and a review gallery.

## Object and evidence

The rear cover lifts clear, slides aside and turns to expose its interior.
The battery follows after the cover has cleared it. Three close-ups explain
the power pouch, ceramic satellite antenna and speaker. The cable plugs travel
with their disconnected assemblies; this is an explanatory assembly animation,
not a recorded disassembly procedure.

Use the existing FCC photographs in `out/plus/references/`: `opened-case`,
`separated-parts`, `battery` and `gps-antenna`. Preserve the approved 59 exterior
meshes and their rest transforms. Existing v1–v3 masters and clips remain intact.
Add only photo-supported internal details: pouch seal folds and terminal tape,
the patch antenna's ceramic bevel, metallized face and feed, and the speaker's
rim and surround. Small dimensions and material parameters remain estimates.
Do not invent hidden battery circuitry, speaker internals or electrical nets.

## Film plan

| Time | Scene intent | Candidates | Choice |
| --- | --- | --- | --- |
| 0–3.5 s | Reveal what the rear cover contains | flip-reveal, mask-reveal, annotation-callout | A physical flip after clearance; title stays still |
| 3.5–6.3 s | Read the battery and its capacity | focus-handoff, annotation-callout | One chapter and one leader |
| 6.3–9.7 s | Locate the ceramic GPS antenna in its bracket | focus-handoff, annotation-callout | Withdraw the patch and coax, then tip the face toward the camera |
| 9.7–12.8 s | Locate the speaker at the other end of the cover | focus-handoff, annotation-callout | Travel along the same cover, then hold |
| 12.8–15 s | Return the pieces to the handset | flip-reveal, mask-reveal | Reverse the clearance path; final 0.5 s still |

Motion guide: [awesome-ai-motion](https://github.com/gongnyang/awesome-ai-motion).
Read `references/decision-tables.md`, `references/recipes.md`, the video-editing
route, and the four candidate cards before implementing. Adapt **Concept
Explainer** to three real physical subjects. **Flip Reveal** uses approximately
0.7–0.9 s rotations after translation has stopped; the physical 180/205-degree
turn replaces the card's 90-degree reveal. Smoothstep gives zero endpoint
velocity in both forward and reverse playback. Keep successive flips staggered.
**Focus Handoff**: 150 ms power2.inOut, inactive opacity 0.35, one active chapter.
**Annotation Callout**: 0.65 s line, label after the line, 0.35 s power3.out,
0.12 s subtitle stagger, at least 0.5 s fully readable. Omit Mask Reveal to
leave the opening object readable. Compare rendered holds and transitions
against the local reference clips before accepting the batch.

The three reference clips were inspected as a contact sheet at approximately
0.5, 1.5 and 2.5 seconds. The flip resolves before the content hold; the focus
handoff has one active item; the annotation follows the leader. The physical
opening uses 0.72/0.90-second cover/battery turns. The return gives the turns
roughly 0.6 seconds, then closes the translation gap, leaving the last 0.5 s still.

Landscape separates the cover and battery sideways. Portrait stacks them below
and above the board, with a small cover cant that moves the long whip aside.
Both layouts lift normally before lateral travel and use the same staged
rotations. Ray tests found that the seated antenna's center feed is hidden by
the case rim above 20 degrees. During its close-up, the whole antenna and coax
assembly lifts 55 mm out of the bracket, then tips 60 degrees about the ceramic
center. A dense additional audit requires the complete assembly to clear the
case rim before turning. The film camera can then show the full face at roughly
30 degrees. The interactive viewer retains the seated view at 20 degrees.

## Acceptance

- Original mesh preservation and rest-pose battery clearance pass.
- Sample the complete motion densely; check floor clearance while the cases
  overlap and separating bounds once rotation starts. Report the check's limits.
- Inspect full-size key frames and transition contact sheets in both formats.
- Confirm every label anchor stays in its intended clear region.
- Verify final dimensions, 450 frames, 30 fps, 15 seconds, silent H.264/BT.709.
- Keep a reproducible render command and file hashes with the local gallery.
- Reuse the model in the interactive viewer only after model and visual checks.

## Overnight progress

Full-resolution preview frames were inspected for the battery, patch and speaker
in both formats. Cycles gives useful reflected shading on the seals, ceramic
bevel and speaker rim. The final render uses 64 samples, Metal on the M1 Max,
AgX Medium High Contrast and a 0.30-frame motion-blur shutter. The rear fill is
raised from 0.40 to 0.70 W for the dark speaker surround; model materials remain
the same in the reusable master.

The native Blender 4.5.13 distribution was downloaded from the NLUUG Blender
release mirror, checked against its release SHA-256 and verified with macOS
code signing. It is installed separately in `~/.cache/lilyshark-tools/` and does
not replace the installed Intel application. The DMG SHA-256 is
`663ce944257c61ff1d6aa09e15c8f57bbd8d59023adb2fa7edde33a9ed960b53`.

The dense motion audit passed 2,002 main-assembly poses and 1,001 antenna poses.
Minimum rest/floor clearance is 1.38 mm. The tested rotating assembly envelopes
remain at least 18.47 mm apart; the complete tipped patch and coax stay at least
28.90 mm beyond the conservative case-rim envelope. These are targeted plane
and bounds checks, not a complete triangle collision or manufacturing audit.

## Completed films

The full two-format render started at 02:51 PDT and the captioned exports and
review gallery completed at 05:49. Both contain exactly 450 frames at 30 fps,
15 seconds, the intended 1080p orientation, H.264/YUV 4:2:0, BT.709 and no audio.
Both animated scenes and clean footage are saved beside the captioned exports.

The baked timelines passed 72 battery, 67 patch and 63 speaker sightline checks
per format. The finished encoded films were reviewed at six key frames and ten
opening/closing points per format. Full-size GPS and speaker frames confirm that
leaders meet the visible surfaces and labels remain clear. The ending returns
to the assembled handset. Small dimensions and cable shapes retain the source
limits stated above.

Landscape SHA-256:
`6a53bcac106a8c96c8a90e44619e1d7dc33d0f1b5214ceb57be3a25a37833401`

Portrait SHA-256:
`23178106ee70190d9a33f80b07b799fa570884b7752efddc78807f6caddb1669`

The preservation report confirms that all eight earlier finished videos are
unchanged and the viewer's v4 GLB is identical to the assembled master export.
Reports and extracted frames live in `out/inside/`; the combined local library
is `out/library.html`. Daytime continuation is recorded in [day-pass.md](day-pass.md).
