# Every screen

All 45 screens the deck can show. These are not mockups. The simulator runs the
firmware's own drawing code at the deck's 320x240, and the test suite compares
every pixel on every push. The traffic in them is generated.

What each one is for, and how to get to it, is in [using the deck](using-the-deck.md).

![Traffic, Protocols, Spectrum, Nodes, Survey, Airtime, Timeline and Events, moving](../media/live-diagnostics.gif)

## Live views

<table>
  <tr>
    <td width="25%"><img src="../media/screens/traffic.png" alt="Live list of frames with protocol, route and SNR"></td>
    <td width="25%"><img src="../media/screens/traffic-filter.png" alt="Choosing which protocols, decoder results and CRC states to list"></td>
    <td width="25%"><img src="../media/screens/packet-detail.png" alt="One frame opened"></td>
    <td width="25%"><img src="../media/screens/protocols.png" alt="Share of traffic by protocol"></td>
  </tr>
  <tr>
    <td align="center"><sub>Traffic</sub></td>
    <td align="center"><sub>Traffic Filter</sub></td>
    <td align="center"><sub>Packet detail</sub></td>
    <td align="center"><sub>Protocols</sub></td>
  </tr>
  <tr>
    <td width="25%"><img src="../media/screens/protocol-detail.png" alt="Activity, CRC and SNR for one protocol"></td>
    <td width="25%"><img src="../media/screens/spectrum.png" alt="A sweep of the band"></td>
    <td width="25%"><img src="../media/screens/nodes.png" alt="Nodes heard, with age and distance"></td>
    <td width="25%"><img src="../media/screens/node-detail.png" alt="Signal history for one node"></td>
  </tr>
  <tr>
    <td align="center"><sub>Protocol detail</sub></td>
    <td align="center"><sub>Spectrum</sub></td>
    <td align="center"><sub>Nodes</sub></td>
    <td align="center"><sub>Node detail</sub></td>
  </tr>
  <tr>
    <td width="25%"><img src="../media/screens/map.png" alt="Nodes around the deck"></td>
    <td width="25%"><img src="../media/screens/survey.png" alt="A 60 second count"></td>
    <td width="25%"><img src="../media/screens/utilization.png" alt="How busy the channel is"></td>
    <td width="25%"><img src="../media/screens/timeline.png" alt="Packet rate, SNR and CRC failures on one clock"></td>
  </tr>
  <tr>
    <td align="center"><sub>Map</sub></td>
    <td align="center"><sub>Survey</sub></td>
    <td align="center"><sub>Airtime</sub></td>
    <td align="center"><sub>Timeline</sub></td>
  </tr>
  <tr>
    <td width="25%"><img src="../media/screens/events.png" alt="What the deck itself has done"></td>
    <td width="25%"><img src="../media/screens/messages.png" alt="Text messages heard"></td>
    <td width="25%"><img src="../media/screens/watch.png" alt="Signs that nodes are not who they claim to be"></td>
    <td width="25%"><img src="../media/screens/watch-detail.png" alt="One finding and what to do about it"></td>
  </tr>
  <tr>
    <td align="center"><sub>Events</sub></td>
    <td align="center"><sub>Messages</sub></td>
    <td align="center"><sub>Watch</sub></td>
    <td align="center"><sub>Watch detail</sub></td>
  </tr>
  <tr>
    <td width="25%"><img src="../media/screens/chat.png" alt="A Meshtastic conversation"></td>
    <td width="25%"><img src="../media/screens/chat-meshcore.png" alt="A MeshCore direct message, marked DELIVERED"></td>
    <td width="25%"><img src="../media/screens/map-empty.png" alt="The map where the deck has no picture: a grid marked NO MAP HERE"></td>
    <td width="25%"><img src="../media/screens/spectrum-swept.png" alt="Spectrum after a sweep"></td>
  </tr>
  <tr>
    <td align="center"><sub>Chat</sub></td>
    <td align="center"><sub>Chat on MeshCore</sub></td>
    <td align="center"><sub>Map with no picture</sub></td>
    <td align="center"><sub>Spectrum, swept</sub></td>
  </tr>
</table>

## Inside a frame

<table>
  <tr>
    <td width="25%"><img src="../media/screens/packet-pkt.png" alt="Packet tab"></td>
    <td width="25%"><img src="../media/screens/packet-rf.png" alt="Radio measurements tab"></td>
    <td width="25%"><img src="../media/screens/packet-dec.png" alt="Decoded fields tab"></td>
    <td width="25%"><img src="../media/screens/packet-raw.png" alt="Raw record tab"></td>
  </tr>
  <tr>
    <td align="center"><sub>PKT</sub></td>
    <td align="center"><sub>RF</sub></td>
    <td align="center"><sub>DEC</sub></td>
    <td align="center"><sub>RAW</sub></td>
  </tr>
  <tr>
    <td width="25%"><img src="../media/screens/packet-hex.png" alt="Bytes, page 1"></td>
    <td width="25%"><img src="../media/screens/packet-hex-2.png" alt="Bytes, page 2"></td>
    <td width="25%"><img src="../media/screens/packet-hex-3.png" alt="Bytes, page 3"></td>
    <td width="25%"><img src="../media/screens/event-detail.png" alt="One event opened"></td>
  </tr>
  <tr>
    <td align="center"><sub>HEX, page 1</sub></td>
    <td align="center"><sub>HEX, page 2</sub></td>
    <td align="center"><sub>HEX, page 3</sub></td>
    <td align="center"><sub>Event detail</sub></td>
  </tr>
</table>

## First run and Home

<table>
  <tr>
    <td width="25%"><img src="../media/screens/splash.png" alt="The Lilyshark wordmark"></td>
    <td width="25%"><img src="../media/screens/setup-welcome.png" alt="Setup, step one"></td>
    <td width="25%"><img src="../media/screens/setup-capabilities.png" alt="Setup, the tools explained"></td>
    <td width="25%"><img src="../media/screens/setup-network.png" alt="Setup, choosing a mesh family"></td>
  </tr>
  <tr>
    <td align="center"><sub>Start</sub></td>
    <td align="center"><sub>Welcome</sub></td>
    <td align="center"><sub>What it does</sub></td>
    <td align="center"><sub>Network</sub></td>
  </tr>
  <tr>
    <td width="25%"><img src="../media/screens/setup-profile.png" alt="Setup, choosing a radio preset"></td>
    <td width="25%"><img src="../media/screens/setup-controls.png" alt="Setup, the controls"></td>
    <td width="25%"><img src="../media/screens/setup-ready.png" alt="Setup, the hardware check"></td>
    <td width="25%"><img src="../media/screens/home.png" alt="Home"></td>
  </tr>
  <tr>
    <td align="center"><sub>Radio profile</sub></td>
    <td align="center"><sub>Controls</sub></td>
    <td align="center"><sub>Ready</sub></td>
    <td align="center"><sub>Home</sub></td>
  </tr>
</table>

## Settings

<table>
  <tr>
    <td width="25%"><img src="../media/screens/settings.png" alt="Settings"></td>
    <td width="25%"><img src="../media/screens/radio-profile.png" alt="Choosing a radio profile"></td>
    <td width="25%"><img src="../media/screens/storage.png" alt="Capture files and card state"></td>
    <td width="25%"><img src="../media/screens/device-status.png" alt="Hardware state"></td>
  </tr>
  <tr>
    <td align="center"><sub>Settings</sub></td>
    <td align="center"><sub>Radio profile</sub></td>
    <td align="center"><sub>Capture and storage</sub></td>
    <td align="center"><sub>Device status</sub></td>
  </tr>
  <tr>
    <td width="25%"><img src="../media/screens/display-input.png" alt="Brightness, keyboard light, GPS and startup"></td>
    <td width="25%"><img src="../media/screens/help.png" alt="Keys and controls"></td>
    <td width="25%"><img src="../media/screens/about.png" alt="Version, protocols and license"></td>
    <td width="25%"><img src="../media/screens/spectrum-warning.png" alt="Warning that a scan pauses reception"></td>
  </tr>
  <tr>
    <td align="center"><sub>Display and input</sub></td>
    <td align="center"><sub>Help</sub></td>
    <td align="center"><sub>About</sub></td>
    <td align="center"><sub>Before a scan</sub></td>
  </tr>
  <tr>
    <td width="25%"><img src="../media/screens/reset-setup.png" alt="Confirming a setup reset"></td>
  </tr>
  <tr>
    <td align="center"><sub>Run setup again</sub></td>
  </tr>
</table>

## The web analyzer

[lilyshark.com](https://lilyshark.com), with its built-in demo data.

<table>
  <tr>
    <td width="50%"><img src="../media/web/intro.png" alt="The device, cycling through its own screens"></td>
    <td width="50%"><img src="../media/web/traffic.png" alt="A capture open, with one frame carrying a Shelby pointer"></td>
  </tr>
  <tr>
    <td align="center"><sub>Intro</sub></td>
    <td align="center"><sub>Traffic</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="../media/web/chat.png" alt="Channel messages with SNR and hops"></td>
    <td width="50%"><img src="../media/web/nodes.png" alt="Nodes with signal, battery, position and last heard"></td>
  </tr>
  <tr>
    <td align="center"><sub>Chat</sub></td>
    <td align="center"><sub>Nodes</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="../media/web/map.png" alt="Demo nodes across the Bay Area"></td>
    <td width="50%"><img src="../media/web/mesh.png" alt="Hop counts and a link graph"></td>
  </tr>
  <tr>
    <td align="center"><sub>Map</sub></td>
    <td align="center"><sub>Mesh</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="../media/web/telemetry.png" alt="Readings from one node over time"></td>
    <td width="50%"><img src="../media/web/config.png" alt="Device, radio, alert and backup settings"></td>
  </tr>
  <tr>
    <td align="center"><sub>Telemetry</sub></td>
    <td align="center"><sub>Config</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="../media/web/shelby.png" alt="Why the pointer is 82 bytes"></td>
    <td width="50%"><img src="../media/web/paper.png" alt="The whitepaper"></td>
  </tr>
  <tr>
    <td align="center"><sub>Shelby</sub></td>
    <td align="center"><sub>Paper</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="../media/web/debug.png" alt="The serial console"></td>
  </tr>
  <tr>
    <td align="center"><sub>Debug</sub></td>
  </tr>
</table>

## Making these again

```sh
./scripts/generate/generate_readme_media.sh
```

This builds the simulator, checks the render and animation tests, and writes the
deck's screens and the animation above.
