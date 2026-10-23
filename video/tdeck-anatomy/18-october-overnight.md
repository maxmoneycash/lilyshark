# Lilyshark — 18 October overnight work

Started about 03:15 PDT after the first fourteen clips were completed and
reviewed. The next pass connects those assets to the viewer and production
workflow. All work stays local; completed films and original models are preserved.

## Work for the morning

1. Extend the anatomy viewer from six to nine systems with the existing v5
   model: display socket, touch socket and trackball input. Review desktop and
   narrow layouts, selection, isolation, labels, side changes and interrupted
   motion. Estimated scope: a two-to-four-hour anatomy extension including QA.
2. Add a resumable path for expensive Blender renders. A completed frame should
   survive a stopped process, and a changed scene must not silently reuse it.
   Verify interruption and recovery on a short local proof, preserving finished
   exports throughout.
3. Map the completed inserts to the ten-episode plan. Supply useful edit points
   and a local reference sheet without claiming the illustrations prove radio
   behavior or hardware tests that still need to happen.

## Viewer design and motion

The front-board scene explains where the display, touch and trackball interfaces
sit beneath the familiar controls. It uses the approved v5 GLB unchanged.
The display socket has 18 contacts, touch has six, and the trackball input has
the photographed center switch and four surrounding AN48841B packages.

Candidates from awesome-ai-motion: **Stagger**, **Focus Handoff** and
**Annotation Callout**. Retain the existing **Concept Explainer** structure:
open an assembly, select one component, hold for inspection. Stagger supplies
ordered withdrawal; Focus Handoff supplies a single active selection. The
front withdrawal follows the already verified film path rather than applying
the card's 24 px / 0.55 s entrance to physical parts. The camera uses the
existing 0.85 s minimum focus move; labels remain attached to projected model
anchors. Side changes close the current assembly before opening the other.
Reduced motion snaps to the requested pose. No autoplay is added.

The cards' reference clips were compared in the earlier film pass. This pass
requires actual browser inspection of each new completed state and the
switching sequence. The video-editing route applies to the editorial mapping:
one explanatory claim per insert, enough hold to read, natural voice at 1×,
and separate portrait composition.

## Accuracy retained

This is the FCC-photographed M10Q variant, with photograph-estimated small
dimensions. The documented 1.84 mm trackball-axis mismatch remains visible in
the source notes. No hidden ribbon route, under-shield circuit or sensor field
is invented. Exploded assemblies are explanatory views, not service steps.
The user's exact hardware revision and live radio tests still require the
physical devices.

## Results

- The viewer now serves v5 with nine selectable systems. New desktop/narrow
  states, isolation, reassembly, mesh picking and side switching were reviewed.
  The near-plane correction removes the overview surface interference.
- Four model/motion tests, TypeScript, scoped Biome and the production build pass.
- The checkpoint renderer passed a real SIGTERM/restart proof: four frames
  reused, eight remaining frames rendered. Corruption, changed-settings,
  concurrent-writer and failed-encoder checks also pass.
- The episode guide supplies ten mappings, eight windows, sixteen stills and
  sixteen 30 fps marker rows. All twenty episode/format mappings use the correct
  sources; the narrow layout has no horizontal overflow.
- All fourteen completed films retain their validated hashes. No full rerender,
  firmware change, commit or deployment was performed.

See the [morning handoff](morning-handoff-18-october.md) for links, evidence,
remaining hardware work and browser limitations. The earlier
[evening handoff](evening-handoff.md) records the preceding film batch.
