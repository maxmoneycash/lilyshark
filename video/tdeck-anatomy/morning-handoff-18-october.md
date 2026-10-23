# Lilyshark — 18 October morning handoff

Completed around 08:03 PDT.

This pass connects the completed film batch to a more useful viewer and editing
workflow. Everything is local. The seven studies and fourteen reviewed films
retain their recorded hashes.

## Open the work

- [Nine-system anatomy viewer](http://127.0.0.1:3015/anatomy/)
- [Episode edit guide](http://127.0.0.1:3016/out/episodes/index.html)
- [Fourteen-clip library](http://127.0.0.1:3016/out/library.html)
- [30 fps insert markers](out/episodes/insert-markers.csv)

The viewer now uses the unchanged v5 model. Front board opens the controls and
display to reveal three selectable systems: the display socket, touch socket
and trackball input. Selection, isolation and anchored labels work alongside
the original six systems. The front layout stacks vertically on narrow screens.
Side changes close one assembly before opening the other. An adaptive camera
depth range fixes the overview flicker on the thin photographic board surface.
During movement, the readout identifies the requested target rather than
reporting that the assembly has already reached it.

The edit guide maps all ten planned episodes to suggested hardware inserts,
with eight useful windows, both formats, sixteen reference stills, source-file
downloads and a CSV of frame numbers/timecodes. It distinguishes an illustrative
insert from the real packet, code or field measurement each episode still needs.
Your speech remains at its natural speed; no new voice or face footage was made.

## Safer future renders

The new [recovery workflow](render-recovery.md) saves each completed frame with
its hash. A stopped process can resume without repeating intact frames. Changed
scenes/settings refuse reuse, damaged frames are regenerated, simultaneous
writers are rejected and failed encodes preserve the completed MP4.

The real proof used twelve frames of the front-board film at low resolution.
After deliberately terminating a process, the next run reused four saved frames
and rendered the remaining eight. The proof video decoded correctly, and a
forced FFmpeg failure left it unchanged. This was a small recovery proof, not
another full-length film. [Verification](out/recovery-proof/verification.json).

## Checks and limits

TypeScript, the four anatomy model/motion tests, scoped Biome checks and the
production build pass. Four recovery tests pass. The library audit checks all
fourteen video hashes, model hashes, seven review pages and 186 local links;
the edit guide has another 64 checked asset links and sixteen marker rows.

Arc checks cover the new desktop focus/isolation states, narrow front layout,
reassembly, direct touch-socket mesh picking, speaker/radio regression views,
reduced motion and side switching. The existing browser configuration produced
CSS widths of 1309 and 354 pixels from requested 1440- and 390-pixel viewports.
This is not a physical phone test. Browser automation sometimes timed out;
completed states were inspected separately. Extension provider warnings are
recorded separately from the anatomy behavior.

The reference model remains an FCC-photographed M10Q variant. Small dimensions
and cable paths are estimates, with the documented 1.84 mm front photo/CAD
trackball-axis difference. No hidden ribbon routes or shield circuitry were
invented. The user's exact GPS revision is still unverified.

Detailed evidence:
[viewer](out/front/viewer-v5-review.json),
[edit guide](out/episodes/review.json),
[library](out/delivery-verification.json),
[work record](18-october-overnight.md).

## Next work that needs the physical setup

Photograph and measure the user's own T-Deck Plus to confirm its revision and
resolve the trackball-axis discrepancy. Record fresh natural-voice explanation
and real two-deck packet screens for the pilot. Retune, field-signal and stock
node relay scenes remain test-first work in the episode plan; these illustrations
do not count as those tests. The first audio/face pilot still needs Max's review.

The local servers are the same ones used for review. Restart commands and model
accuracy notes are in [the viewer README](../../webapp/anatomy/README.md) and
[film README](README.md). No commit, deployment or publishing was performed.

[Completion audit](out/18-october-completion.json) records this pass’s final checks.
