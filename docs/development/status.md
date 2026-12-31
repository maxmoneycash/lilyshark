# Project status

Lilyshark is a developer alpha. This page separates what has worked on a real
T-Deck from what has only been shown on a computer.

## Seen working on hardware

Two T-Deck Plus units, used together in the field:

- the screen, keyboard, trackball, touch, battery reading and GPS, with a fix on
  up to 12 satellites
- the USB link to the web analyzer
- live Meshtastic traffic between the two, received and decoded at -65 dBm with
  no CRC errors
- direct messages in both directions

## Not tried on hardware yet

- WATCH
- captures and screenshots written to a microSD card
- MeshCore and Reticulum traffic from a real radio, including MeshCore chat
- chat history written to and read from a microSD card
- getting the radio back after a spectrum scan goes wrong
- radio settings changed from the keyboard surviving a restart
- touch position, battery voltage and spectrum power against a known reference

## How each part is tested

These run on every push. They don't stand in for the list above.

| Part | Test |
| --- | --- |
| Screens | The simulator draws every one and the test compares every pixel. A second test checks that live screens really move, and a third drives them by key and tap. |
| Startup and main loop | The deck's real `setup()` and `loop()` run on a computer against stand-ins for its hardware: first run, missing parts, menus, settings that fail to save, and a radio frame going all the way to the screen and both capture files. |
| Radio | The real radio code runs against a stand-in SX1262: setup, interrupts, CRC failures, retries, scans and recovery. |
| Display startup | Every command, byte and delay is compared with LILYGO's own, at commit `274ddaa`. |
| Decoders | Good and damaged frames for Meshtastic, MeshCore, Reticulum and LXMF. |
| MeshCore chat | Contacts, messages, receipts, retries and hostile input on every push. `firmware/test/meshcore_interop/run.sh` holds the same conversations with MeshCore's own client and repeater code, at a pinned commit. |
| Capture files | `.lscap`, PCAP and BMP are compared byte for byte with their formats. |
| Wire formats shared with other languages | The C++, TypeScript, Swift and Python readers must accept exactly the same bytes. |
| WATCH | Meshtastic's own signature test vectors, every attack staged through the real receive path, and 60 simulated days of honest traffic without an alert. The same tests were also run on an emulated ESP32-S3. |

## Before a stable release

- [ ] Run WATCH on a live mesh.
- [ ] Hold a MeshCore conversation with a stock node, directly and through a repeater.
- [ ] Capture MeshCore and RNode traffic whose contents are known, and compare the
      bytes with a capture made on a computer.
- [ ] Check touch, battery and spectrum power against known references.
- [ ] Try the awkward cases on hardware: cancelled scans, a card pulled out,
      bursts of damaged frames, missing parts, a radio that stops answering.
- [ ] Leave it capturing and scanning overnight.
- [ ] Apply the settings the phone app sends back.
- [ ] Edit sync word and preamble on the deck, and add more regional presets.
- [ ] Publish a tagged release that was tested on hardware, with a field report.
