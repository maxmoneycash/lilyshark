<p align="center">
  <img src="design/brand/lilyshark-wordmark-pink.svg" alt="Lilyshark" width="520">
</p>

<p align="center"><strong>Wireshark for mesh radio, built for the LILYGO T-Deck.</strong></p>

<p align="center">
  <a href="https://github.com/maxmoneycash/lilyshark/actions/workflows/build.yml"><img alt="Build" src="https://github.com/maxmoneycash/lilyshark/actions/workflows/build.yml/badge.svg?branch=main"></a>
  <a href="docs/development/status.md"><img alt="Status: developer alpha" src="https://img.shields.io/badge/status-developer%20alpha-FF4F9D"></a>
  <a href="docs/guide/hardware.md"><img alt="Runs on the LILYGO T-Deck" src="https://img.shields.io/badge/runs%20on-LILYGO%20T--Deck-66F05A"></a>
  <a href="LICENSE"><img alt="License: GPL-3.0" src="https://img.shields.io/badge/license-GPL--3.0-F0F4EF"></a>
</p>

<p align="center">
  <a href="https://lilyshark.com/flash/"><strong>Flash a T-Deck from the browser</strong></a> ·
  <a href="https://lilyshark.com"><strong>Open the web analyzer</strong></a> ·
  <a href="https://youtu.be/qpdk6I39Zcg"><strong>Watch the demo</strong></a> ·
  <a href="docs/README.md"><strong>Read the docs</strong></a>
</p>

<table>
  <tr>
    <td width="33%"><img src="docs/media/photos/tdeck-onboarding-night.jpg" alt="First run on a T-Deck Plus, with the web analyzer open behind it"></td>
    <td width="33%"><img src="docs/media/photos/tdeck-about-night.jpg" alt="The About screen on a T-Deck Plus"></td>
    <td width="33%"><img src="docs/media/photos/tdeck-traffic-live-night.jpg" alt="The Traffic screen filling with frames on a T-Deck Plus"></td>
  </tr>
</table>

Lilyshark turns a T-Deck into a handheld analyzer for LoRa mesh networks. It
listens on the radio, decodes Meshtastic, MeshCore and Reticulum frames, measures
the signal behind each one, sweeps the band for interference, and saves captures
you can open on a computer. It also watches for nodes that are using somebody
else's identity.

What it can't read, it keeps: every frame stays available as raw bytes with its
radio measurements. No decoder attacks a cipher. A channel you don't have the key
for stays closed.

> [!NOTE]
> This is a developer alpha that runs on real hardware. Two T-Deck Plus units
> receive, decode and message each other over live Meshtastic. WATCH, saving
> captures to a card, and live MeshCore and Reticulum traffic have not been tried
> on hardware yet. [What has been proven, and what hasn't](docs/development/status.md)

## Try it

| You have | Do this |
| --- | --- |
| **A browser** | Open [lilyshark.com](https://lilyshark.com), go to **TRAFFIC** and press **SAMPLE** to look through a demo capture. Nothing to install. |
| **A T-Deck** | Plug it in and open [lilyshark.com/flash](https://lilyshark.com/flash/) in Chrome or Edge. For a scripted install or a way back, see [flashing](docs/guide/flashing.md). |
| **A Mac or Linux computer** | `./scripts/run_simulator.sh` runs the deck's real interface in a window, on a simulated radio. [What it needs](docs/development/building.md) |

## WATCH: is that node who it says it is?

A Meshtastic node number is a claim. The channel key proves that a sender belongs
to the channel, not which member it is, so anyone who can read a channel can speak
in it as anyone else. On the default channel, that is everybody.

Press `W` and the deck lists the evidence that somebody is doing it: forged
signatures; swapped, withdrawn or shared keys; a forged ham-mode claim that turns
a node's private messages off
([CVE-2025-55292](https://nvd.nist.gov/vuln/detail/CVE-2025-55292)); messages
rewritten under the same packet id; a radio sending under your own node number;
two radios taking turns on one number; and floods of invented nodes. It only
listens.

The hard part is that LoRa lets damaged frames through, and the damage lands where
Meshtastic puts the signature. WATCH tells a signature the radio damaged from one
that was forged, so sixty simulated days of honest traffic raise no alerts.
[How it works, and what it cannot catch](docs/security/identity-watch.md)

It is not in a published release yet. Build from source to try it.

<table>
  <tr>
    <td width="50%"><img src="docs/media/screens/watch.png" alt="WATCH listing a node using your number, a swapped key and a rewritten message"></td>
    <td width="50%"><img src="docs/media/screens/watch-detail.png" alt="One WATCH finding opened: what was heard and what to do"></td>
  </tr>
</table>

## On the deck

<p align="center">
  <img src="docs/media/live-diagnostics.gif" width="640" alt="Traffic, Protocols, Spectrum, Nodes, Survey, Airtime, Timeline and Events, moving">
</p>

- **Traffic** lists frames as they arrive. Open one for its packet, radio, decoded,
  hex and raw views.
- **Spectrum** sweeps the active channel or the whole band.
- **Nodes** and **Map** show who has been heard, how strongly, how long ago and
  how far away.
- **Protocols**, **Airtime** and **Timeline** show how busy and how healthy the
  channel is. **Survey** counts a spot for 60 seconds.
- **Chat** sends and receives, with private messages encrypted to one node. The
  official Meshtastic phone app can pair with the deck.
- **Captures** go to a microSD card as `.lscap`, which keeps every radio
  measurement, and as PCAP for Wireshark.

[Every key and screen](docs/guide/using-the-deck.md) ·
[Pictures of all 41 screens](docs/guide/screens.md) ·
[Working with captures](docs/guide/captures.md)

## Protocols

| | Read today | Stays closed |
| --- | --- | --- |
| **Meshtastic** | Headers, routing and flags. Payloads on the default channel and on channels whose key you have added. | Channels without a key |
| **MeshCore** | Routes, payload types, paths and checksums | Direct, group and anonymous messages |
| **Reticulum / RNode** | Headers, hops and address hashes. LXMF messages that were sent unencrypted. | LXMF to a single destination, and access-coded interfaces |
| **Anything else** | Raw bytes and every radio measurement | Labelled unknown, never guessed |

[Details, radio profiles and spectrum scanning](docs/reference/protocols.md)

## The analyzer and the app

**[lilyshark.com](https://lilyshark.com)** ([`webapp/`](webapp/)) opens captures
with a frame list, a protocol tree, hex and statistics, and exports PCAP, CSV and
JSON. It also draws live sweeps from a deck on USB. Files you open stay in your
browser, and it keeps working offline once installed.

**The iOS, macOS and watchOS app** ([`ios/`](ios/)) reaches a deck from an iPhone,
which a web page can't, because Apple doesn't allow Web Bluetooth. It is built on
[PommeCore](https://github.com/mbedworth/PommeCore) by Michael P. Bedworth
(Apache 2.0).

## Captures nobody can quietly change

A capture on a card can be edited. Lilyshark can store one in
[Shelby](https://shelby.xyz) under a fingerprint of its contents, so anyone can
check that the bytes are the ones that were stored. A LoRa node has no internet
connection, so the radio carries an 82-byte pointer to the file inside an ordinary
mesh message, and any node with a connection fetches it.

It runs today on Shelby's test network:
[watch one resolve](https://lilyshark.com/#resolve), or read
[the design](docs/shelby/shelby-off-grid.md) and
[why not just the SD card](docs/shelby/why-shelby.md).

## Build it

```sh
./scripts/test_all.sh --host-only   # every test that needs no firmware build
./scripts/build_release.sh          # firmware images, in dist/
```

[Building and testing](docs/development/building.md) has the setup, and
[CONTRIBUTING.md](CONTRIBUTING.md) the ground rules.

| Folder | What is in it |
| --- | --- |
| [`firmware/`](firmware/) | The T-Deck firmware and its desktop simulator |
| [`webapp/`](webapp/) | The web analyzer at lilyshark.com |
| [`ios/`](ios/) | The iOS, macOS and watchOS app |
| [`scripts/`](scripts/) | Build, flash, test and capture tools |
| [`docs/`](docs/) | Guides, protocol and format references, security notes |
| [`samples/`](samples/) | A demo capture |
| [`research/`](research/) | The network models behind the numbers in the docs |
| [`contracts/`](contracts/) | Move contracts that record captures on chain |
| [`design/`](design/) | Logo, early screen studies and an interface lab |
| [`video/`](video/) | The T-Deck films and the series about the project |

## License and names

[GPL-3.0](LICENSE). The bundled fonts are under the SIL Open Font License; see
[NOTICE.md](NOTICE.md). Report a security problem as described in
[SECURITY.md](SECURITY.md).

Meshtastic, MeshCore, Reticulum, RNode, Wireshark and LILYGO are named to describe
compatibility. Lilyshark is independent and is not a release from any of them.
