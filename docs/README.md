# Lilyshark documentation

**[The system on one page →](../webapp/public/docs/diagrams/lilyshark-architecture.html)**
An interactive map of the whole thing: the air, the radio, the three protocol
decoders, and the three places you can read them from.

**[Pairing a phone to a deck →](../webapp/public/docs/diagrams/pairing-sequence.html)**
The Meshtastic BLE conversation in the order it actually happens — the config
dump, the channel list that carries names and no keys, and which messages the
deck refuses to forward.

Both are generated from typed sources in `diagrams/` by
`scripts/generate/build_diagrams.sh`.

Everything below is grouped by what you are trying to do, because that is how
people arrive at documentation. If you already know the file you want, the
[full list](#every-document) is at the bottom.

---

## I want to try it

| Read this | Why |
| --- | --- |
| [guide/quickstart.md](guide/quickstart.md) | Evaluate the project in ten minutes. **No radio required** — it runs in a simulator. |
| [guide/flashing.md](guide/flashing.md) | Put the firmware on a real T-Deck. Start here once you have hardware. |
| [guide/hardware.md](guide/hardware.md) | What a T-Deck is, what is inside one, and what else you need. |
| [development/demo.md](development/demo.md) | Driving the demo, for a walkthrough where nothing may go wrong. |

## I want to get on the mesh

| Read this | Why |
| --- | --- |
| [guide/join-the-mesh.md](guide/join-the-mesh.md) | Joining a real network, and what to expect on your first day. |
| [guide/field-demo.md](guide/field-demo.md) | Two decks in the field: flashing both, what to expect, and what went wrong the first time. |
| [guide/related-networks.md](guide/related-networks.md) | Meshtastic, MeshCore and Reticulum: what each is, and how they differ. |
| [guide/what-you-can-see.md](guide/what-you-can-see.md) | What is actually readable off the air, and what is not. |
| [shelby/meridian-gap.md](shelby/meridian-gap.md) | Why coverage has holes, and where they are. |
| [reference/coverage-map.md](reference/coverage-map.md) | The native and web map, its data contracts, and verification. |
| [shelby/most-wanted.md](shelby/most-wanted.md) | Synthetic example of a gap list; no live coverage targets are published yet. |
| [strategy/operator-growth-and-product-plan-2026-09-26.md](strategy/operator-growth-and-product-plan-2026-09-26.md) | Buyer study, wardriving scope, hardware gates, and points decision. |
| [guide/radio-map-visibility.md](guide/radio-map-visibility.md) | How a T-Deck gets a local position or public listing, and the firmware fixes. |

## I want to understand how it works

| Read this | Why |
| --- | --- |
| [reference/architecture.md](reference/architecture.md) | Firmware, tooling, web app and wire formats, on one page. |
| [security/identity-watch.md](security/identity-watch.md) | WATCH: how the deck catches a node using somebody else's identity, and what it cannot catch. |
| [security/channel-key-security.md](security/channel-key-security.md) | How channel keys are stored and used — and what the deck refuses to do with them. |
| [shelby/shelby-off-grid.md](shelby/shelby-off-grid.md) | The off-grid design: blobs over a 200-byte pipe, end to end. |
| [shelby/why-shelby.md](shelby/why-shelby.md) | Why Shelby and not the SD card, S3, IPFS or Arweave. The honest matrix. |

## I am writing code against it

Cross-language wire formats, each pinned by golden test vectors. Every
implementation — C++, TypeScript, Swift, Python — accepts exactly the same
bytes, and a change that breaks that fails a test on a desk rather than a
radio in a field.

| Read this | Format |
| --- | --- |
| [reference/lilyshark-capture-format.md](reference/lilyshark-capture-format.md) | `.lscap` — the native capture format |
| [reference/shelby-pointer-format.md](reference/shelby-pointer-format.md) | `SHLB` — the 82-byte off-grid pointer |
| [reference/lsk-ble-contract.md](reference/lsk-ble-contract.md) | `LSK` over USB and the pending analyzer BLE service |
| [development/recording-ui.md](development/recording-ui.md) | Recording the interface, for docs and for regression frames |

## Evidence and method

The quantitative case, kept separate from the claims it supports.

| Where | What |
| --- | --- |
| `research/` (repo root) | Scaling model, counterfactual failure models, and **measured evidence from the live Shelby network**. Start at `research/README.md`. |
| [shelby/whitepaper-traceability.md](shelby/whitepaper-traceability.md) | Every claim in the whitepaper, traced to the code or measurement behind it. |
| [shelby/field-receipts.md](shelby/field-receipts.md) | How a field receipt is produced and what it proves. |
| [shelby/witness-graph-method.md](shelby/witness-graph-method.md) | The witness graph, and its method. |
| [shelby/season-0.md](shelby/season-0.md) | Season 0, with its rules in `shelby/season-0-rules.json`. |

## Plans and direction

Forward-looking, and therefore the first things to go stale. Dated where it
matters.

| Read this | About |
| --- | --- |
| [strategy/lora-sniffing-market-analysis-2026-09.md](strategy/lora-sniffing-market-analysis-2026-09.md) | September 2026 research on LoRa inspection demand and its relationship to the whitepaper. |
| [development/meshcore-participation-plan.md](development/meshcore-participation-plan.md) | Participating in MeshCore properly, rather than merely decoding it. |
| [development/design-guidance.md](development/design-guidance.md) | Verified design skills and the shared iOS/web map direction. |
| [strategy/2026-q3-direction.md](strategy/2026-q3-direction.md) | Where this is going. |
| [strategy/meshcore-app-direction-2026-09-14.md](strategy/meshcore-app-direction-2026-09-14.md) | MeshCore app priorities, competitor baseline, and release criteria. |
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
| [video/series/series-plan-v2.md](../video/series/series-plan-v2.md) | The current plan: one mechanism an episode, each proved with a real Lilyshark capture. |
| [video/series/series-plan.md](../video/series/series-plan.md) | The first draft of ten short scripts, kept for reference. |
| [video/series/shoot-sheet.md](../video/series/shoot-sheet.md) | Recording the first batch: the pilot, sound, light and framing checks. |
| [video/series/editing-preferences.md](../video/series/editing-preferences.md) | How the edits should sound and look, from Max's feedback. |
| [video/series/how-to-explain-lilyshark.md](../video/series/how-to-explain-lilyshark.md) | Plain answers to "so what is it?", with the radio terms defined. |
| [video/series/anatomy-insert-guide.md](../video/series/anatomy-insert-guide.md) | Which T-Deck anatomy film moments go into which episode. |

---

## Every document

Nothing in `docs/` is missing from this page. If you add a file here, add its
row above — an index that silently omits half its directory is worse than no
index, because it reads as complete.

- `diagrams/` — diagram sources, rendered by `scripts/generate/build_diagrams.sh`
- `strategy/` — direction, offerings, announcements
- `media/` — images used above
