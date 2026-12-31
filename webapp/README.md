# Lilyshark web app

The cloud half of Lilyshark: a terminal-style web app that reads the `.lscap` captures the T-Deck
firmware writes, drives a real radio over USB or Bluetooth, and explores the
Shelby network live. Deployed on Vercel.

## Architecture

```
browser (Vite + React)
  ├─ src/mesh/ ............ the terminal analyzer
  │    ├─ radio.ts / store.ts / db.ts ... Web Serial + BLE link, state, history
  │    ├─ screens/ ........ TRAFFIC (the .lscap analyzer), SHELBY, WHITEPAPER,
  │    │                    CHAT, NODES, MAP, MESH, TELEMETRY, CONFIG, DEBUG
  │    ├─ theme.ts ........ one-line color themes; "lilyshark" pink is default
  │    └─ meshterm.css .... the terminal stylesheet, scoped under .meshterm
  ├─ src/lib/lscap.ts ..... .lscap + Shelby pointer reader (byte-exact vs firmware)
  ├─ TRAFFIC ── fetch by blob name ──▶ /api/share/view/... ──▶ pulse-api ──▶ Shelby
  └─ SHELBY screen ── /api/[...path] ── CORS proxy (Vercel serverless)
                                          └─ services/pulse-api ── indexer + API
                                                 └─ SQLite cache ◀── Shelby RPC /
                                                                     Aptos indexer
```

- **`src/lib/lscap.ts`** — the `.lscap` reader and the Shelby off-grid
  pointer decoder, byte-compatible with the firmware (pinned by the golden
  vector in `../docs/shelby-pointer-format.md`). Covered by `node:test`.
- **`src/mesh/screens/Traffic.tsx`** — the TRAFFIC screen: open a capture
  from disk, from the bundled sample, or from Shelby by blob name; readouts,
  frame table, RF detail, hex dump, and inline Shelby-pointer decode.
- **`src/mesh/screens/`** — the rest of the terminal: a full MeshCore client
  (chat, nodes, map, mesh graph, telemetry, config, debug log) plus the
  SHELBY network screen and the WHITEPAPER reader.
- **MAP** — the official MeshCore public directory is the default view, with
  published contacts, repeaters, rooms, and sensors. Full public keys identify
  nodes; advertisement dates and directory update dates stay separate. Saved
  positions remain available after a failed refresh or page reload. My mesh
  shows radio contacts separately. Survey coverage remains an optional feed.
  [Map architecture and verification](../docs/reference/coverage-map.md) covers the
  matching native implementation, authorized data feeds and remaining field checks.
- **`api/[...path].ts`** — Vercel catch-all that proxies API calls to the
  backend with CORS headers. No secrets here; the network data is public.
- **`services/pulse-api/`** — Express service that syncs the chain's `blobs`
  and `blob_activities` indexer tables into SQLite (`better-sqlite3`) and
  serves read endpoints (`/network/stats`, `/blobs/recent`, `/providers`,
  `/economy`, `/analytics`, …) plus the capture share routes
  (`/share/upload`, `/share/view/:address/:filename`) that move `.lscap`
  files to and from Shelby. Wallet signing happens client-side via the
  Aptos wallet adapter; the service never custodies keys.

## Data and sample sessions

Normal startup creates no sample nodes, messages, unread counts, or captures.
Connect → Explore sample data starts a visibly marked, removable demo. Sample
records never persist as radio history. Public map browsing needs no radio and
works with the optional internet relay off. The relay is off by default; enabling
it shares received packet content with the public relay.

Chat drafts stay with their conversation and radio identity, and survive reload
when browser storage is available. After reload, radio-specific drafts return
when that radio is identified again. Saved message history retains failure details
and reception measurements. A pending send interrupted by reload is shown as
unconfirmed and requires an explicit retry.

## 3D introduction

[IntroTab.tsx](src/components/IntroTab.tsx) preserves the original twelve chapters
and 33 selected device screens. The original copy and screen assets
were restored from `/assets/main-BwMualIR.js` on 2026-09-08, with the matching
production PNGs in `public/intro/fw/`. The tour opens with Splash and Home, then
visits traffic, radio measurements, packets, setup, controls, and storage.
Every screen has a reachable scroll stop. The sequence and scroll calculations
live in [intro-sequence.ts](src/components/intro-sequence.ts); tests cover the
full order, asset presence, chapter positions, and reachable endpoints.
Each chapter contains only a title, a short paragraph, and the device. Routing
diagrams and chapter action rows have been removed. On portrait phones, a
moderately sized device sits above the text; on desktop and landscape it sits
beside the text. Vertical swipes over the canvas scroll the tour in both
directions; horizontal drags rotate the handset. Short screens shrink the
device to give the paragraph room.

For a future firmware-image update, regenerate the web and iOS Deck images below.
This replaces the restored production PNGs with current simulator output:

```sh
python3 scripts/generate/generate_intro_frames.py
python3 scripts/generate/generate_intro_frames.py --check
```

Run these commands from the repository root. The exporter builds the simulator,
checks its pixel goldens, then exports 42 frames at 320×240 to both apps. It needs
`uvx` and ImageMagick (`magick`). `--check` reports stale images without replacing
them. The live previews come from deterministic telemetry, including a sweep in
progress and a selected packet while reception continues.

[TDeckModel.tsx](src/components/TDeckModel.tsx) owns the React lifecycle.
[tdeck-scene.ts](src/components/tdeck-scene.ts) starts parsing the GLB as soon
as the app module graph loads, then clones that scene onto the intro canvas.
One scene persists while screens change. The device rests at a three-quarter
tilt and can be dragged through a full yaw orbit with pitch. Arrow keys rotate
and Home restores the rest pose. Reduced motion disables idle movement; drag
still works. The camera frames the handset for readable LCD content, with no
view controls over the model. Intro never paints `/intro/tdeck.webp`; a WebGL
failure is a status line. The chassis is revealed as soon as the GLB parses —
the first LCD image may fill in a frame later. The display uses unlit source
colors to keep text and black levels clear.

The development camera and lighting tuner is opt-in: open `/?tdeck-tune#intro`.
It is excluded from production builds.

The versioned model is
[`public/models/tdeck-plus/tdeck-plus-v5.glb`](public/models/tdeck-plus/tdeck-plus-v5.glb)
(4.1 MB). See the [asset README](public/models/tdeck-plus/README.md) for provenance,
LCD material/UV conventions, validation, and reproduction commands for
[`scripts/generate/model/optimize-tdeck.mjs`](../scripts/generate/model/optimize-tdeck.mjs).
Use a new versioned filename when changing the model so caches cannot keep an
older asset.

## Map card

`/map-card/` ([`src/mapcard/`](src/mapcard/)) builds the microSD map folder in the
browser. It writes the same files as `scripts/maps/build_map_card.py`, with no
server of ours involved.

- `grid.ts` holds the tile and pixel arithmetic. Its tests compare against
  `vectors.json`, which `python3 webapp/scripts/map-card-vectors.py` (run from the
  repository root, needs Pillow) writes from the Python tool. Regenerate it if that
  tool changes.
- `sources.ts` is the only file that names a map server. Most tile servers forbid
  offline copies, so read the terms before adding one and record them there.
  OpenFreeMap allows offline areas of up to 3,000 tiles and 50 MB with four
  requests at a time, and `requests.ts` enforces those numbers.
- Streets are drawn from vector tiles by an off-screen MapLibre map using
  `streets-style.ts`, the same style the page previews.
- A tile that did not arrive is left off the card and counted on the page.

## Develop

```sh
npm install
npm run dev        # Vite dev server
npm test           # node:test suites (lscap, theme, i18n, mesh, alerts, battery, fmt)
npm run build      # production build into dist/
```

The backend service (`services/pulse-api/`) has its own package:

```sh
cd services/pulse-api
npm install
npm run dev        # tsx watch; DATA_DIR and LOG_LEVEL env vars supported
```

Format and lint with Biome (`npm run fmt`, `npm run lint`).

## USB telemetry and message evidence

The `LSK ID` node field supplies the linked deck's identity. Older firmware
that omits it stays unidentified; the web app does not assign a substitute
node number. A successful USB transmission or TX echo means **sent, delivery
unconfirmed**. It does not establish that a recipient received the message.

In `LSK T`, `frames` is the newest capture sequence and includes transmissions.
`rx` is the radio's receive counter. The separate `drop_crc`, `drop_bad` and
`drop_nosrc` counters explain frames the analyzer cannot attribute to nodes.
Their lifetimes can differ from `rx`, so the UI does not subtract them to
invent an attributed total. Missing counters remain unknown; explicit zeros
are retained. The unattributed total is shown only when all three counters
are present.

`latest_pf` carries the newest frame's RF presence mask, and `latest_dir`
uses 0 for unknown, 1 for receive and 2 for transmit. RSSI and SNR are shown
only for a received frame with that measurement's presence bit. For older
firmware, a recent `LSK F` with exactly the same sequence can supply this
metadata. A receive count alone cannot certify a signal measurement.
`BAT --` means the battery reading is unavailable, even when the firmware
also sends its numeric zero defaults.

Traffic decodes cleartext opportunistic LXMF messages only within eligible
Reticulum data packets. Reference-generated fixtures in `../test/lxmf/`
pin the timestamp/title/content/fields order, optional stamp, and both
stored and opportunistic framing. Signature and stamp presence does not
claim cryptographic verification.

## Deploy

**Pushing to `main` deploys lilyshark.com. Nothing else does.**

The Vercel project is connected to `maxmoneycash/lilyshark`, so a push to
`main` builds and promotes to production and a push to any other branch gets
a preview URL. Two settings make that work, and both matter:

| Setting | Value | Why |
| --- | --- | --- |
| Root Directory | `webapp` | The repository root is a PlatformIO firmware tree with no `package.json`. Left at the default, every Git build fails immediately. |
| Ignored Build Step | `git diff --quiet HEAD^ HEAD -- .` | Most commits here are firmware. Exit 0 skips the build, so only changes under `webapp/` spend a build. |

Do **not** deploy with `vercel --prod`. It works, which is the problem: it
publishes whatever is in the working tree, so production stops matching any
commit and the drift is invisible until someone checks. This project sat 19
hours behind `main` that way. If you ever need a one-off, deploy from a
clean tree at the commit you intend to ship.

`api/` becomes serverless functions. `services/pulse-api/` runs as a
long-lived Node process (any VM; `npm run build && npm start`) and the
proxy target in `api/[...path].ts` points at it.

## Shelby touchpoints

- Capture fetch by blob name on the TRAFFIC screen (`/api/share/view/...`).
- The SHELBY screen is a live read index of Shelby storage activity and the
  ShelbyUSD economy.
- `scripts/shelby-upload.ts` and friends (`npm run shelby:upload`, …) push
  assets to Shelby through the SDK.
- The Shelby off-grid pointer (`../docs/shelby-pointer-format.md`) is
  decoded inline when a capture's frames carry one — press **Sample** on the
  TRAFFIC screen and select frame 9.
