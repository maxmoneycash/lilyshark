# T-Deck Plus anatomy viewer

Open `/anatomy/` on the Lilyshark Vite server. This is a separate React entry
point, using the existing Three.js dependency. The analyzer and flasher do not
request the anatomy GLB.

```sh
cd webapp
pnpm dev
# http://localhost:3002/anatomy/
```

The page starts with the rear cover and battery separated. Drag to orbit,
scroll or pinch to zoom, or use the Front, Rear and zoom buttons. The Assembly
slider scrubs a reversible lift, slide and turn path. Main board offers Brain,
Radio and GPS; Enclosure offers Battery, GPS antenna and Speaker; Front board
offers Display, Touch and Trackball. Switching sides closes the current
assembly before opening the other. The front layers stack vertically on a
narrow canvas. During physical motion the readout marks the requested target;
settled views report their open state. Buttons,
numbered pins, and clicks on their meshes share the same selection state.
Isolate component hides everything except that system, including its own leads
and plug in the framing. The antenna's isolated camera angle reveals its full
metallized face. Fit antenna includes
the long external whip in the camera framing; the default frames the handset.

The canvas supports arrow keys for orbit, `+`/`-` for zoom and `0` for reframe.
All other controls are ordinary buttons, a range input and a checkbox. Motion
preferences are observed live. The scene renders on changes, sleeps when idle
or offscreen, and releases its graphics resources on unmount or retry.

## Source and accuracy

`public/models/tdeck-plus/tdeck-anatomy-v5.glb` is an unchanged copy of
`video/tdeck-anatomy/out/front/tdeck-plus-v5.glb`, the assembled model used for
the **Behind the controls** films. SHA-256:
`fc7b5eb1b132ffe26aed3220c9b2b4d91cb16d4efe0d0faee0702776fe7a8b27`.
The earlier v3 and v4 models remain in place.

The GLB stores metres with Y vertical, named assemblies, embedded textures and
the original component anchors in scene extras. Selection uses glTF's original
names, retained in `userData.name` by GLTFLoader. It does not rely on sanitized
Three.js node names or array order. Labels project those same anchors and hide
when an intervening assembly occludes them.

The enclosure follows the approved Lilyshark model. Internal geometry follows
the FCC-photographed MIA-M10Q variant. Package heights, contact dimensions and
connector sections are estimates; fine markings use photographic surfaces.
The page is a visual study, not fabrication CAD or a disassembly guide. Wires
travel with their assembly without simulating unplugging. The user's physical
GPS revision remains unverified. The front photo and older CAD differ by 1.84 mm at the trackball axis. The
18-contact display and six-contact touch sockets follow the photo and LilyGO
schematic. Hidden ribbon routes are not reconstructed. Full source notes:
[front pass](../../video/tdeck-anatomy/front-pass.md),
[enclosure pass](../../video/tdeck-anatomy/inside-pass.md),
[macro pass](../../video/tdeck-anatomy/macro-pass.md) and
[Plus pass](../../video/tdeck-anatomy/plus-pass.md).

The implementation applies the assembly, picking and anchored annotation
patterns from the [ISO-GLOW study](../../video/tdeck-anatomy/isoglow-study.md),
using realistic GLB materials. It does not implement section cuts or invent
circuitry under the shields. OrbitControls and GLTFLoader are used according to
the [Three.js controls documentation](https://threejs.org/docs/pages/OrbitControls.html)
and [loader documentation](https://threejs.org/docs/pages/GLTFLoader.html).

## Validation

```sh
pnpm exec tsc --noEmit
node --import tsx --test src/anatomy/model.test.ts
pnpm exec biome lint src/anatomy/
pnpm build
```

The model test reads the actual shipped GLB, verifies all nine selectable
systems and their anchors, counts the actual socket contacts, and checks 1,001
rear and front opening positions per layout. Interrupted side changes are
checked for a return through the assembled pose before opening the other side. The clearance
check is the same rear-floor plane/envelope check used for the films; it is not
a full swept-mesh collision audit.

On this Mac, the shell's default `/usr/local/bin/node` is Intel while the
installed Vite native packages are Apple Silicon. Use the existing native
runtime when needed:
`PATH="$HOME/.nvm/versions/node/v22.23.2/bin:$PATH" pnpm dev`.

Visual checks use authorized browser extension sessions. The earlier v3 checks
used Arc; the overnight v4 checks use Polar. Review artifacts live in
`video/tdeck-anatomy/out/viewer/` and `out/inside/viewer-*.png` (ignored output).

The earlier v3 pass covered desktop (1440 × 1060) and narrow (390 × 844)
viewports, all three focus/isolation states, direct mesh picking, assembly and
keyboard controls, reset, full-antenna framing, reduced motion, HTTP 503 retry
and recovery from a simulated WebGL context loss. The narrow viewport check
is not a physical iOS or Android device test. Wallet extensions emitted provider
warnings; no anatomy runtime errors appeared during normal interactions.

The v4 production build, TypeScript and focused model tests pass. Narrow-screen
checks cover the three enclosure parts, patch and speaker isolation with their
leads, and closing the handset while retaining the Enclosure selection. Production checks also cover desktop battery and patch mesh picking, speaker
focus, patch isolation with its complete lead, reduced-motion GPS focus, Reset
and assembly state. The 390-pixel viewport has no horizontal overflow. The
local library switches to a 9:16 media frame and plays the final portrait film
to its 15-second end. See `out/inside/viewer-review.json` for the evidence and
automation limitations; some browser calls timed out under concurrent render
load and were checked separately.

## 18 October v5 review

The unchanged v5 GLB is now served by the production viewer. All three new
systems were focused and isolated on desktop; narrow checks cover the stacked
front overview, touch focus, display/trackball isolation and reassembly. Direct
touch-socket mesh picking works. Speaker and radio regression views, reduced
motion, and the staged rear-to-front transition were inspected. The requested
viewports were 1440 × 1060 and 390 × 844; the existing browser configuration
produced CSS widths of 1309 and 354 pixels, with no horizontal overflow.

An overview-only depth artifact was fixed by scaling the camera near plane with
the orbit radius. This preserves depth precision for the photographic cap,
which sits 18 µm above the substrate, without moving any model surface. The
projection is updated when that plane changes, following the
[PerspectiveCamera documentation](https://threejs.org/docs/pages/PerspectiveCamera.html).

TypeScript, the four focused model/motion tests, scoped Biome checks and the
production build pass. Evidence and limitations are recorded in
`video/tdeck-anatomy/out/front/viewer-v5-review.json`. Earlier v3/v4 checks above
remain historical; the complete old interaction suite was not repeated.
