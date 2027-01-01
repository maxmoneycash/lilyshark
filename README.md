<h1 align="center">Lilyshark</h1>

<p align="center">
  <strong>Talk on the mesh. See who's out there. Read every packet in the air.</strong><br>
  Open-source firmware that turns a LILYGO T-Deck into a messenger, a map and a radio analyzer.
</p>

<p align="center">
  <a href="https://lilyshark.com/flash/"><strong>Install it from your browser</strong></a>
  &nbsp;·&nbsp;
  <a href="https://lilyshark.com"><strong>Try the analyzer, no hardware</strong></a>
  &nbsp;·&nbsp;
  <a href="https://youtu.be/qpdk6I39Zcg"><strong>Watch the demo</strong></a>
</p>

<p align="center">
  <a href="https://github.com/maxmoneycash/lilyshark/actions/workflows/build.yml"><img alt="Build" src="https://github.com/maxmoneycash/lilyshark/actions/workflows/build.yml/badge.svg?branch=main"></a>
  <a href="#where-it-stands"><img alt="Status: alpha" src="https://img.shields.io/badge/status-alpha-FF4F9D"></a>
  <a href="LICENSE"><img alt="License: GPL-3.0" src="https://img.shields.io/badge/license-GPL--3.0-F0F4EF"></a>
</p>

<p align="center">
  <img src="docs/media/hero.jpg" alt="Lilyshark running on a LILYGO T-Deck Plus, held up against a city at night" width="620">
</p>

Mesh radios send texts for kilometres with no phone network and no internet. Most
firmware shows you a chat window, and when a message doesn't arrive you're left
guessing. Lilyshark gives you the chat window, and then shows you why.

<table>
  <tr>
    <td width="33%"><img src="docs/media/screens/chat-meshcore.png" alt="A direct message on MeshCore, marked DELIVERED"></td>
    <td width="33%"><img src="docs/media/screens/map.png" alt="Nodes on a satellite map, with range and bearing"></td>
    <td width="33%"><img src="docs/media/screens/traffic.png" alt="Every frame the radio hears, as it arrives"></td>
  </tr>
  <tr>
    <td valign="top"><strong>Talk</strong><br>Channels and encrypted direct messages on <strong>Meshtastic</strong> and <strong>MeshCore</strong>, with delivery receipts.</td>
    <td valign="top"><strong>Find</strong><br>Who's around, how far, and in which direction, on maps that work offline.</td>
    <td valign="top"><strong>Understand</strong><br>Every packet, its signal and its raw bytes, for Meshtastic, MeshCore and Reticulum.</td>
  </tr>
</table>

## Why people run it

- **Two networks, one device.** Switch between Meshtastic and MeshCore from the
  keyboard. Conversations stay with their own network, so nothing goes out on the
  wrong one.
- **It answers "why didn't that get through?"** Sweep the band for interference,
  watch how busy the channel is, and see the signal behind every packet.
- **It opens in Wireshark.** Record to a microSD card as PCAP, or as `.lscap`, which
  keeps every radio measurement.
- **It catches impostors.** On Meshtastic's default channel anyone can write as
  anyone. [WATCH](docs/security/identity-watch.md) lists forged signatures, swapped
  keys and radios using somebody else's number.
- **It keeps your location to itself.** Position sharing is off until you turn it on,
  and even then it gives an area a few kilometres wide, never your exact spot.
- **It says when it doesn't know.** No map for this spot means a grid marked NO MAP
  HERE. A packet it can't read stays listed, as raw bytes. It never tries to break
  encryption.

<table>
  <tr>
    <td width="33%"><img src="docs/media/screens/watch.png" alt="WATCH listing a node using your number, a swapped key and a rewritten message"></td>
    <td width="33%"><img src="docs/media/screens/spectrum-swept.png" alt="A finished sweep of the band, with its peaks"></td>
    <td width="33%"><img src="docs/media/screens/nodes.png" alt="Nodes heard, with age, signal and distance"></td>
  </tr>
  <tr>
    <td align="center"><sub>Who is pretending to be whom</sub></td>
    <td align="center"><sub>What else is on the band</sub></td>
    <td align="center"><sub>Who you can hear, and how well</sub></td>
  </tr>
</table>

These are the firmware's own screens, showing simulated traffic.
[See all of them](docs/guide/screens.md).

## Get started

**You have a T-Deck or T-Deck Plus.** Plug it in, open
[lilyshark.com/flash](https://lilyshark.com/flash/) in Chrome or Edge, and press
install. [Installing another way, and going back](docs/guide/flashing.md).

**You don't.** Open [lilyshark.com](https://lilyshark.com), go to **TRAFFIC** and
press **SAMPLE** to explore a demo capture. Or run the deck's real interface in a
window:

```sh
git clone https://github.com/maxmoneycash/lilyshark.git && cd lilyshark
./scripts/run_simulator.sh      # needs uv and SDL2
```

Then: [your first ten minutes](docs/guide/quickstart.md) ·
[every key and screen](docs/guide/using-the-deck.md) ·
[joining a network near you](docs/guide/join-the-mesh.md)

## Where it stands

Lilyshark is an alpha. This is what has been proven, and how.

| | Tested |
| --- | --- |
| Meshtastic: receiving, decoding, direct messages both ways | On the air, between two T-Deck Plus units |
| MeshCore: contacts, direct messages, receipts, channels, routing through repeaters | Against [MeshCore's own code](firmware/test/meshcore_interop/), on a computer. Not on the air yet. |
| WATCH, captures and chat history on a card, live Reticulum | In tests on a computer. Not on a real deck yet. |

**Updating from alpha.8 or earlier?** Please do: those versions broadcast your exact
GPS position. [What changed](CHANGELOG.md) · [The full list](docs/development/status.md)

## More than the deck

- **[Web analyzer](webapp/)**: open a capture in your browser, inspect frames, and
  export PCAP, CSV or JSON. Your files stay on your computer.
- **[iPhone, Mac and Watch app](ios/)**: connect to a deck from an iPhone. Built on
  [PommeCore](https://github.com/mbedworth/PommeCore) by Michael P. Bedworth.
- **[Tamper-evident captures](docs/shelby/why-shelby.md)**: an experiment in storing a
  capture so anyone can check it hasn't changed.

## Help out

The most useful thing you can do is try it near a real mesh and
[say what happened](https://github.com/maxmoneycash/lilyshark/issues), especially on
MeshCore. If you write code, [CONTRIBUTING.md](CONTRIBUTING.md) is short, and nearly
everything can be tested without a radio. [All documentation](docs/README.md)

If Lilyshark is useful to you, a star helps other people find it.

## License

[GPL-3.0](LICENSE). Fonts are under the SIL Open Font License; see
[NOTICE.md](NOTICE.md). Security problems: [SECURITY.md](SECURITY.md).

Meshtastic, MeshCore, Reticulum, Wireshark and LILYGO are named to describe
compatibility. Lilyshark is independent and is not a release from any of them.
