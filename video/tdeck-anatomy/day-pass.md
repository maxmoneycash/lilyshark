# Lilyshark anatomy — 17 October daytime work

The user extended the overnight work to the whole day while AFK. The planned
handoff target was 19:00 America/Los_Angeles. Power interruptions delayed the
final pair until 00:42 PDT on 18 October; its final review is now complete.
All outputs stay local. Earlier masters and finished videos remain intact.

## Current delivery

- The v4 **Inside the cover** pair completed at 05:49 PDT: 15 seconds, 450 frames,
  30 fps, silent H.264, 1920 × 1080 and 1080 × 1920. Export and annotation checks
  pass. Both encoded films have been visually reviewed.
- The v4 viewer adds Battery, GPS antenna and Speaker to the existing three
  main-board systems. Main-board/Enclosure controls, direct mesh picking and
  cable-aware isolated framing are implemented. Production checks are recorded in `out/inside/viewer-review.json`.
- The continuous ten-second **Open the handheld** companion completed at 10:57 PDT and is visually reviewed.
  It has a 3.5-second open hold and matching loop endpoints.
- The fifteen-second **Behind the controls** pair completed at 00:42 PDT on
  18 October. Its v5 model, decoded frames, playback and seeking are reviewed.
- The local library at `http://127.0.0.1:3016/out/library.html` currently contains
  seven completed studies, fourteen final clips, with a format switch and clean-footage
  downloads. The viewer is at `http://127.0.0.1:3015/anatomy/`.

## Work order followed

1. Finish the encoded-film and production-viewer review, and record the v4 handoff.
2. Render and validate the continuous teardown pair in the shared pipeline.
3. Inspect the front-side FCC references for the next useful technical shot.
   Add geometry only where the photographs or manufacturer CAD support it.
4. Build and review the next shot with separate landscape/portrait compositions,
   while preserving the completed enclosure studies.
5. Finish the library, reproducible commands, provenance and evening handoff.

The same anatomy and awesome-ai-motion skills apply. Each new scene gets an
intent, candidate effects, selected parameters and a visual check against the
reference clips. Keep labels readable and animation deterministic. Avoid spending
the day producing near-duplicate shots or changing unrelated Lilyshark features.

The overnight objective is complete: the v4 pair, viewer checks, library and
handoff are recorded. The daytime continuation adds the continuous teardown
and a source-supported front-side study.

## Evening progress

The teardown pair is complete and reviewed. The front study's v5 master, GLB,
source registration, 3,002 sampled withdrawal poses, 900 camera/annotation frames
and both preview compositions are checked. Representative Cycles close-ups also
pass visual review. Full rendering started around 18:04 PDT, with Metal denoising
and 64 samples. The final library includes both validated exports.

The Mac's power log records clamshell sleep at 18:13:35 PDT and a lid wake at
20:41:25. The render survived and resumed, so the 19:00 handoff target was missed.
The completed work remained available in the local library. Idle-sleep prevention
does not keep this Mac rendering with its lid closed.

At 21:35 the front landscape film was encoded. Its six decoded key frames, ten
motion frames, full-size details and complete browser playback are reviewed.

A second clamshell sleep began at 21:52:42 on 3% battery. By 23:42 the battery
was at 2%; brief maintenance wakes allowed the same portrait process to advance.
AC power was restored by 23:55. All 900 frames and both exports completed in the
original process; no restart was needed. [Recovery notes](recover-front.md)
describe a portrait-only restart for future interruptions.
Browser review also exposed missing byte-range support in
the generic server; the new `serve.py` fixes seeking on the same port. Five HTTP
integration tests and actual browser seeks pass. Failed-encoder tests confirm
that both new finishers preserve the previous captioned export atomically.

Final review confirms seven studies and fourteen clips, with matching export and
model hashes and 185 valid local links. The front landscape file matches its early
reviewed encode exactly. The portrait film played all 450 frames at normal speed
with no dropped or corrupted frames, and its three full-size close-ups are reviewed.
The [final handoff](evening-handoff.md) collects the files, editing notes and evidence.
