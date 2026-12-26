# Lilyshark documentation

**[The system on one page →](../webapp/public/docs/diagrams/lilyshark-architecture.html)**
An interactive map of the whole thing: the air, the radio, the three protocol
decoders, and the three places you can read them from.

**[Pairing a phone to a deck →](../webapp/public/docs/diagrams/pairing-sequence.html)**
The Meshtastic BLE conversation in the order it actually happens — the config
dump, the channel list that carries names and no keys, and which messages the
deck refuses to forward.

Both are generated from typed sources in `diagrams/` by
`scripts/build_diagrams.sh`.

Everything below is grouped by what you are trying to do, because that is how
people arrive at documentation. If you already know the file you want, the
[full list](#every-document) is at the bottom.

---

## I want to try it

| Read this | Why |
| --- | --- |
| [quickstart.md](quickstart.md) | Evaluate the project in ten minutes. **No radio required** — it runs in a simulator. |
| [FLASHING.md](FLASHING.md) | Put the firmware on a real T-Deck. Start here once you have hardware. |
| [hardware.md](hardware.md) | What a T-Deck is, what is inside one, and what else you need. |
| [DEMO.md](DEMO.md) | Driving the demo, for a walkthrough where nothing may go wrong. |

## I want to get on the mesh

| Read this | Why |
| --- | --- |
| [join-the-mesh.md](join-the-mesh.md) | Joining a real network, and what to expect on your first day. |
| [related-networks.md](related-networks.md) | Meshtastic, MeshCore and Reticulum: what each is, and how they differ. |
| [what-you-can-see.md](what-you-can-see.md) | What is actually readable off the air, and what is not. |
| [meridian-gap.md](meridian-gap.md) | Why coverage has holes, and where they are. |
| [coverage-map.md](coverage-map.md) | The native and web map, its data contracts, and verification. |
| [most-wanted.md](most-wanted.md) | Synthetic example of a gap list; no live coverage targets are published yet. |
| [strategy/operator-growth-and-product-plan-2026-09-26.md](strategy/operator-growth-and-product-plan-2026-09-26.md) | Buyer study, wardriving scope, hardware gates, and points decision. |
| [radio-map-visibility.md](radio-map-visibility.md) | How a T-Deck gets a local position or public listing, and the firmware fixes. |

## I want to understand how it works

| Read this | Why |
| --- | --- |
| [architecture.md](architecture.md) | Firmware, tooling, web app and wire formats, on one page. |
| [identity-watch.md](identity-watch.md) | WATCH: how the deck catches a node using somebody else's identity, and what it cannot catch. |
| [channel-key-security.md](channel-key-security.md) | How channel keys are stored and used — and what the deck refuses to do with them. |
| [shelby-off-grid.md](shelby-off-grid.md) | The off-grid design: blobs over a 200-byte pipe, end to end. |
| [why-shelby.md](why-shelby.md) | Why Shelby and not the SD card, S3, IPFS or Arweave. The honest matrix. |

## I am writing code against it

Cross-language wire formats, each pinned by golden test vectors. Every
implementation — C++, TypeScript, Swift, Python — accepts exactly the same
bytes, and a change that breaks that fails a test on a desk rather than a
radio in a field.

| Read this | Format |
| --- | --- |
| [lilyshark-capture-format.md](lilyshark-capture-format.md) | `.lscap` — the native capture format |
| [shelby-pointer-format.md](shelby-pointer-format.md) | `SHLB` — the 82-byte off-grid pointer |
| [lsk-ble-contract.md](lsk-ble-contract.md) | `LSK` over USB and the pending analyzer BLE service |
| [RECORDING_UI.md](RECORDING_UI.md) | Recording the interface, for docs and for regression frames |

## Evidence and method

The quantitative case, kept separate from the claims it supports.

| Where | What |
| --- | --- |
| `analysis/` (repo root) | Scaling model, counterfactual failure models, and **measured evidence from the live Shelby network**. Start at `analysis/README.md`. |
| [whitepaper-traceability.md](whitepaper-traceability.md) | Every claim in the whitepaper, traced to the code or measurement behind it. |
| [protocol/field-receipts.md](protocol/field-receipts.md) | How a field receipt is produced and what it proves. |
| [protocol/witness-graph-method.md](protocol/witness-graph-method.md) | The witness graph, and its method. |
| [protocol/season-0.md](protocol/season-0.md) | Season 0, with its rules in `protocol/season-0-rules.json`. |
| [verification/continuation-2026-09-06.md](verification/continuation-2026-09-06.md) | Recovered work, verification results, and remaining work from the September 6 continuation. |
| [continuation-status.md](continuation-status.md) | Recovered chats, September 13 analyzer changes, validation, and remaining work. |

## Plans and direction

Forward-looking, and therefore the first things to go stale. Dated where it
matters.

| Read this | About |
| --- | --- |
| [strategy/lora-sniffing-market-analysis-2026-09.md](strategy/lora-sniffing-market-analysis-2026-09.md) | September 2026 research on LoRa inspection demand and its relationship to the whitepaper. |
| [meshcore-participation-plan.md](meshcore-participation-plan.md) | Participating in MeshCore properly, rather than merely decoding it. |
| [design-guidance.md](design-guidance.md) | Verified design skills and the shared iOS/web map direction. |
| [strategy/2026-q3-direction.md](strategy/2026-q3-direction.md) | Where this is going. |
| [strategy/meshcore-app-direction-2026-09-14.md](strategy/meshcore-app-direction-2026-09-14.md) | MeshCore app priorities, competitor baseline, and release criteria. |
| [connect-onboarding-2026-09-29.md](connect-onboarding-2026-09-29.md) | First launch, the guided connect flow (radar, live steps, arrival), the trail demo, and when permissions are asked. |
| [glass-chat-ui-2026-09-28.md](glass-chat-ui-2026-09-28.md) | The chat ported to Liquid Glass after Appllama's Astra design: bubbles, runs, composer, node orbs, phone inbox. |
| [meshcore-ux-qa-2026-09-14.md](meshcore-ux-qa-2026-09-14.md) | Inbox, node roles, compose, and room/repeater UI changes with simulator evidence. |
| [overnight-web-qa-2026-09-18.md](overnight-web-qa-2026-09-18.md) | Intro sizing on phones, map footer, Mesh and Config labels, iOS CI fix, and the tunnel-plus-render-service verification loop. |
| [overnight-web-qa-2026-09-16.md](overnight-web-qa-2026-09-16.md) | Simple intro, real web map, explicit demo, draft/history fixes, and 654-test browser/build validation. |
| [mobile-intro-qa-2026-09-15.md](mobile-intro-qa-2026-09-15.md) | Larger mobile T-Deck, scrolling over the model, rotation, and responsive browser checks. |
| [real-mesh-map-qa-2026-09-15.md](real-mesh-map-qa-2026-09-15.md) | Real MeshCore directory, source/freshness evidence, cached nodes, and encrypted offline radio browsing. |
| [node-map-qa-2026-09-15.md](node-map-qa-2026-09-15.md) | Node/map/conversation navigation, explicit layers, position evidence, and consistent text sizing. |
| [message-delivery-qa-2026-09-15.md](message-delivery-qa-2026-09-15.md) | Message evidence, retry details, visible actions, quote sizing, and accessibility verification. |
| [connected-ui-qa-2026-09-14.md](connected-ui-qa-2026-09-14.md) | What the iPhone app lets people do after connecting: Mesh start tab, actions, and navigation. |
| [native-analyzer-qa-2026-09-14.md](native-analyzer-qa-2026-09-14.md) | Native iPhone walkthrough: Spectrum Clear button, named traffic filter menus, Radio rows at large text. |
| [strategy/hardware-offering.md](strategy/hardware-offering.md) | What a hardware offering would be. |
| [strategy/gadgets-sh-and-custom-hardware.md](strategy/gadgets-sh-and-custom-hardware.md) | Gadget gallery plans and the direction for an original hardware product. |
| [strategy/lilyshark-original-device-brief.md](strategy/lilyshark-original-device-brief.md) | Working proposal for a first original Lilyshark device: buyer, defining session, and what the T-Deck stays for. |
| [strategy/premium-tier.md](strategy/premium-tier.md) | What, if anything, is worth charging for. |
| [strategy/season-0-event.md](strategy/season-0-event.md) | The Season 0 event. |
| [strategy/reticulum-announcement.md](strategy/reticulum-announcement.md) | Announcing Reticulum support. |
| [strategy/aptos-grant-application.md](strategy/aptos-grant-application.md) | The grant application, kept for the record. |

## Making the videos

The short video series and the hardware films behind it.

| Read this | About |
| --- | --- |
| [content/series-plan-v2.md](content/series-plan-v2.md) | The current plan: one mechanism an episode, each proved with a real Lilyshark capture. |
| [content/series-plan.md](content/series-plan.md) | The first draft of ten short scripts, kept for reference. |
| [content/shoot-sheet.md](content/shoot-sheet.md) | Recording the first batch: the pilot, sound, light and framing checks. |
| [content/editing-preferences.md](content/editing-preferences.md) | How the edits should sound and look, from Max's feedback. |
| [content/how-to-explain-lilyshark.md](content/how-to-explain-lilyshark.md) | Plain answers to "so what is it?", with the radio terms defined. |
| [content/anatomy-insert-guide.md](content/anatomy-insert-guide.md) | Which T-Deck anatomy film moments go into which episode. |

---

## Every document

Nothing in `docs/` is missing from this page. If you add a file here, add its
row above — an index that silently omits half its directory is worse than no
index, because it reads as complete.

- `DEMO.md`, `FLASHING.md`, `RECORDING_UI.md`
- `architecture.md`, `channel-key-security.md`, `hardware.md`
- `identity-watch.md`, `join-the-mesh.md`, `lilyshark-capture-format.md`, `lsk-ble-contract.md`
- `meridian-gap.md`, `meshcore-participation-plan.md`, `most-wanted.md`, `quickstart.md`
- `related-networks.md`, `shelby-off-grid.md`, `shelby-pointer-format.md`
- `what-you-can-see.md`, `whitepaper-traceability.md`, `why-shelby.md`
- `diagrams/` — diagram sources, rendered by `scripts/build_diagrams.sh`
- `protocol/` — field receipts, witness graph, Season 0 rules
- `strategy/` — direction, offerings, announcements
- `content/` — video series plans, shoot sheet and editing notes
- `media/` — images used above
