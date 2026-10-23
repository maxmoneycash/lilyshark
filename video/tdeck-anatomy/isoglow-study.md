# ISO-GLOW anatomy study

Reference: https://isoglow.dev/demo/anatomy#tf (inspected 15 October 2026).
The public demo embeds https://isoglow.dev/demo/gallery/anatomy.html#tf.
The public client source was inspected alongside the live Arc render. Source was
read for study; the T-Deck implementation is independent.

## How it works

- **Actual 3D:** Three.js 0.160, WebGLRenderer, OrbitControls, geometry in millimetres.
  It is not a prerecorded video or a flat SVG pretending to rotate. The anatomy
  kit constructs lathes, tubes, slabs, boxes and blade rows as physical parts.
  The normal view uses a 28-degree perspective camera; Iso view switches to a true
  orthographic camera. Pixel ratio is capped at 2 and the compositor uses a
  multisampled half-float render target, followed by output conversion and dither.
- **Illustration finish:** custom shaders select four brightness bands from surface
  orientation. Silhouettes, major folds and small details have different line
  weights. Dark and light palettes preserve that hierarchy. One accent is shared
  by selected edges, functional glow and controls.
- **Assemblies:** every part records an assembly and a separation vector. The
  exploded state moves those groups, preserving internal relationships. Manual
  opening eases toward its target and reframes the camera over 1.1 seconds.
- **Real section view:** a global clipping plane removes geometry; section-cap
  geometry closes exposed cuts with hatching. Hiding the outer shell alone would
  not reproduce this behavior.
  The source enables the hatched caps once the section reaches its fully open
  position; it does not continuously rebuild a cap at every intermediate plane.
- **Part picking:** raycast selection walks up to the owning part, recolors its
  edge lines and displays its explanatory record.
- **Labels:** projected 3D anchors feed a separate 2D annotation layer. Desktop
  labels are sorted into two columns with collision spacing. Below 720 px they
  become numbered pins plus a legend. Labels appear toward the end of opening,
  and disappear during the reveal film.
- **Reveal film:** a deterministic 12.5-second keyframe table drives yaw, pitch,
  roll, zoom, named focus anchors, section state, separation and engine activity.
  Camera zoom interpolates logarithmically. Controls are disabled during the
  film and restored afterward. Projected camera movement feeds a directional/zoom
  smear shader; this is a screen-space blur rather than path-traced motion blur.
- **Functional explanation:** the turbine has startup, throttle and approximate
  spool dynamics. Motion is connected to a mechanism, rather than idle decoration.

## Turbofan film structure, read from its timeline

| Time | Action |
| --- | --- |
| 0–1.75 s | Rotating whole-engine introduction |
| 1.75–2.85 s | Fan macro |
| 2.85–3.95 s | Fuel manifold macro |
| 3.95–6.30 s | Open section, explain combustor, increase activity |
| 6.30–7.45 s | Pull back and separate modules |
| 7.45–8.60 s | Exploded hold |
| 8.60–9.70 s | Compressor macro while separated |
| 9.70–10.70 s | Pull back and close |
| 10.70–12.50 s | Final hero |

## Architecture

```mermaid
flowchart LR
  P[Procedural physical parts] --> A[Named assemblies]
  U[User controls or film timeline] --> S[Scene state]
  S --> A
  S --> C[Camera and section plane]
  A --> R[WebGL shading and outlines]
  C --> R
  R --> F[Motion smear and output conversion]
  A --> L[Projected label anchors]
  C --> L
  L --> D[Collision-spaced HTML labels]
```

The live exploded state was exercised in Arc and reported 2,800 parts in 15
assemblies. The section-cap and film behavior above were checked in the public
client implementation; the complete film and every control were not manually
tested.

## Applied to Lilyshark

Retain named assemblies, physically anchored focus, delayed labels, clear reading
holds and a deterministic timeline. Preserve the realistic v5 material treatment
requested for Lilyshark. Do not substitute the demo's stylized engine appearance
for the approved product reconstruction. Use Blender's real geometry and motion
blur for exported films. Landscape and portrait need separate camera framing and
label layouts, not a center crop of the same export.

The Lilyshark inspector now implements reversible assembly scrubbing, orbit,
anchored picking and six component selections using the v4 GLB. The later
enclosure and GPS additions use manufacturer FCC photographs, documented in
[inside-pass.md](inside-pass.md) and [plus-pass.md](plus-pass.md). They were not
inferred from this demo. A faithful section mode still requires capped cuts and
source geometry for the hidden layers; shield interiors and unseen circuit traces
remain unmodeled.
