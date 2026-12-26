# Lilyshark documentation

Two interactive maps, if you would rather look than read:
[the whole system on one page](../webapp/public/docs/diagrams/lilyshark-architecture.html), and
[what happens when a phone pairs with a deck](../webapp/public/docs/diagrams/pairing-sequence.html).

## Start here

| Read this | For |
| --- | --- |
| [guide/quickstart.md](guide/quickstart.md) | Seeing what it does in ten minutes, with no radio |
| [guide/flashing.md](guide/flashing.md) | Putting it on a T-Deck, and the way back |
| [guide/hardware.md](guide/hardware.md) | What you need, and photos of it running |
| [guide/using-the-deck.md](guide/using-the-deck.md) | Every screen and key, pairing a phone, private messages |
| [guide/captures.md](guide/captures.md) | Capture files, screenshots and Wireshark |
| [guide/screens.md](guide/screens.md) | Pictures of all 41 screens and the web analyzer |

## On the mesh

| Read this | For |
| --- | --- |
| [guide/join-the-mesh.md](guide/join-the-mesh.md) | Adding a deck to a network, and what to expect on the first day |
| [guide/what-you-can-see.md](guide/what-you-can-see.md) | What can be read off the air, and what can't |
| [guide/related-networks.md](guide/related-networks.md) | How Meshtastic, MeshCore and Reticulum differ |
| [guide/radio-map-visibility.md](guide/radio-map-visibility.md) | Why a radio does or doesn't appear on a map |
| [guide/field-demo.md](guide/field-demo.md) | Taking two decks outside, and what went wrong the first time |

## Security

| Read this | For |
| --- | --- |
| [security/identity-watch.md](security/identity-watch.md) | WATCH: catching a node that uses somebody else's identity, and what it can't catch |
| [security/channel-key-security.md](security/channel-key-security.md) | How channel keys are kept and used, and what the deck refuses to do with them |
| [SECURITY.md](../SECURITY.md) | Reporting a problem |

## How it works

| Read this | For |
| --- | --- |
| [reference/architecture.md](reference/architecture.md) | Firmware, tools, web app and formats on one page |
| [reference/protocols.md](reference/protocols.md) | What is decoded, the radio profiles, and spectrum scanning |
| [reference/lilyshark-capture-format.md](reference/lilyshark-capture-format.md) | The `.lscap` file format |
| [reference/shelby-pointer-format.md](reference/shelby-pointer-format.md) | The 82-byte `SHLB` pointer |
| [reference/lsk-ble-contract.md](reference/lsk-ble-contract.md) | The `LSK` link between a deck and the analyzer, over USB and Bluetooth |
| [reference/coverage-map.md](reference/coverage-map.md) | The map on the web and in the app, and where its data comes from |

Each format is pinned by test vectors. The C++, TypeScript, Swift and Python
readers must accept exactly the same bytes.

## Shelby

| Read this | For |
| --- | --- |
| [shelby/why-shelby.md](shelby/why-shelby.md) | Why not just the SD card, S3, IPFS or Arweave |
| [shelby/shelby-off-grid.md](shelby/shelby-off-grid.md) | Moving a large file through a 200-byte pipe |
| [shelby/field-receipts.md](shelby/field-receipts.md) | What a field receipt is and what it proves |
| [shelby/witness-graph-method.md](shelby/witness-graph-method.md) | Spotting people who vouch only for each other |
| [shelby/season-0.md](shelby/season-0.md) | Season 0, with its rules in `shelby/season-0-rules.json` |
| [shelby/most-wanted.md](shelby/most-wanted.md) | An example list of places with no coverage, on made-up data |
| [shelby/meridian-gap.md](shelby/meridian-gap.md) | The protocol the whitepaper describes and this repository does not build |
| [shelby/whitepaper-traceability.md](shelby/whitepaper-traceability.md) | Each claim in the whitepaper, and what backs it |
| [`research/`](../research/README.md) | The network models and the measurements from the live Shelby network |

## Working on it

| Read this | For |
| --- | --- |
| [development/building.md](development/building.md) | Setup, tests, the simulator and release builds |
| [development/status.md](development/status.md) | What has been proven on hardware, and what is left |
| [CONTRIBUTING.md](../CONTRIBUTING.md) | Where things are, and the ground rules |
| [development/recording-ui.md](development/recording-ui.md) | Recording the interface |
| [development/demo.md](development/demo.md) | Making the 90-second demo video |
| [development/design-guidance.md](development/design-guidance.md) | How the map and the apps should look and behave |
| [development/meshcore-participation-plan.md](development/meshcore-participation-plan.md) | Taking part in MeshCore instead of only reading it |

## Plans

These go stale first, so check the date.

| Read this | About |
| --- | --- |
| [strategy/2026-q3-direction.md](strategy/2026-q3-direction.md) | Direction for the third quarter of 2026 |
| [strategy/operator-growth-and-product-plan-2026-09-26.md](strategy/operator-growth-and-product-plan-2026-09-26.md) | Who it is for, and what to build next |
| [strategy/lora-sniffing-market-analysis-2026-09.md](strategy/lora-sniffing-market-analysis-2026-09.md) | Demand for LoRa inspection tools |
| [strategy/meshcore-app-direction-2026-09-14.md](strategy/meshcore-app-direction-2026-09-14.md) | The MeshCore side of the app |
| [strategy/hardware-offering.md](strategy/hardware-offering.md) | Selling pre-flashed decks |
| [strategy/lilyshark-original-device-brief.md](strategy/lilyshark-original-device-brief.md) | A first device of our own |
| [strategy/gadgets-sh-and-custom-hardware.md](strategy/gadgets-sh-and-custom-hardware.md) | The gadget gallery, and where hardware goes from here |
| [strategy/premium-tier.md](strategy/premium-tier.md) | What might be worth charging for |
| [strategy/season-0-event.md](strategy/season-0-event.md) | The Season 0 event |
| [strategy/reticulum-announcement.md](strategy/reticulum-announcement.md) | Telling Reticulum users about it |
| [strategy/aptos-grant-application.md](strategy/aptos-grant-application.md) | A grant application |

## Videos

[`video/tdeck-anatomy`](../video/tdeck-anatomy/README.md) is the film of a T-Deck
coming apart. The short series:

| Read this | About |
| --- | --- |
| [video/series/series-plan-v2.md](../video/series/series-plan-v2.md) | The current plan |
| [video/series/series-plan.md](../video/series/series-plan.md) | The first draft, kept for reference |
| [video/series/shoot-sheet.md](../video/series/shoot-sheet.md) | Recording the first batch |
| [video/series/editing-preferences.md](../video/series/editing-preferences.md) | How the edits should sound and look |
| [video/series/how-to-explain-lilyshark.md](../video/series/how-to-explain-lilyshark.md) | Plain answers to "so what is it?" |
| [video/series/anatomy-insert-guide.md](../video/series/anatomy-insert-guide.md) | Which film moments go in which episode |

---

Every page in `docs/` is listed here, and a test fails if one is missing. The
interactive maps are drawn from `diagrams/` by
`scripts/generate/build_diagrams.sh`; pictures are in `media/`.
