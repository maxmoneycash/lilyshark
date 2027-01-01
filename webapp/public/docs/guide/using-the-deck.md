# Using the deck

What every screen is for, which key opens it, and what the deck does on its own
while it is in your pocket. For pictures, see [every screen](screens.md).

## First run

A new deck walks you through setup once: what the tools are, which mesh family
you want to listen to, a radio preset that matches it, the controls, and a check
of the hardware it can and cannot find. It finishes on **Home**, where every
view can be opened without knowing a key.

Setup is only marked done once it has been saved. After that the deck starts on
Home or on the last view you had open, whichever you choose in Settings.

## Screens

| Key | Screen | What it is for |
| :---: | --- | --- |
| `M` or `0` | **Home** | The way to everything else. Press again to go back to where you were. |
| `1` | **Traffic** | Frames as they arrive. The screen is titled RADIO. Up and Down select, Enter opens a frame. |
| `X` in Traffic | **Traffic Filter** | Show only some protocols, decoder results or CRC states. It filters the list, never the capture files. |
| Enter in Traffic | **Packet detail** | One frame in five tabs: PKT, RF, DEC, HEX and RAW. HEX pages through every captured byte. |
| `2` | **Spectrum** | Sweep the band. See [Spectrum](#spectrum) below. |
| `3` | **Nodes** | Who has been heard, how strongly, how long ago and how far away. Enter opens one. |
| `4` | **Map** | Where they are. See [Map](#map) below. |
| `5` | **Survey** | Count what is on the air for 60 seconds: frames, sources, best SNR, CRC errors. |
| `6` | **Airtime** | How busy the channel is. |
| `7` | **Events** | What the deck itself has done: radio, profile, capture, storage and hardware changes. |
| `8` | **Settings** | Radio profile, channel keys, capture and storage, device status, display, startup, Help and About. |
| `9` | **Protocols** | The last 60 seconds by protocol: share of traffic, share decoded, CRC failures. Enter opens one. |
| `T` | **Timeline** | Packet rate, SNR, CRC failures and events on one 60-second clock. |
| `C` | **Chat** | Talk to a channel or to one person, on Meshtastic or MeshCore. See [Chat](#chat) below. On a node's own page, `C` starts a chat with that node and `M` shows it on the map. |
| `E` | **Messages** | Readable text pulled out of captured traffic, LXMF included. |
| `W` | **Watch** | Signs that a Meshtastic node is using somebody else's identity. See [WATCH](../security/identity-watch.md). |
| `P` | **Radio profiles** | Switch between the built-in presets. |
| `?` | **Help** | The short version of this page. |

Left and Right move between the main views, and stop at Home at either end.
Backspace goes back.

## Moving around

| Control | Action |
| --- | --- |
| Trackball, or a swipe | Up and Down move the selection. Left and Right change view, tab or setting. |
| Trackball press, or Enter | Open what is selected, apply a choice, or start and stop a survey or sweep. |
| A tap | Select a row, or press the button drawn on the screen. |
| `S` | Save a screenshot to the microSD card. |

If the touchscreen is not found at startup, the deck says so and carries on with
the trackball and keyboard.

## Tuning the radio

Changes apply at once and are remembered.

| Key | Changes |
| :---: | --- |
| `-` / `+` | Frequency, one step the size of the bandwidth, inside the profile's region |
| `B` | Bandwidth: 62.5, 125, 250 or 500 kHz |
| `F` | Spreading factor, 7 to 12 |
| `R` | Coding rate, 4/5 to 4/8 |

In Traffic Filter, `R` resets the filter instead. Choose settings that match the
network you want to hear and that are legal where you are. The presets are in
[protocols and radio profiles](../reference/protocols.md#radio-profiles).

## Map

| Key | Action |
| :---: | --- |
| Trackball | Pan. A MAP chip appears once you have moved; it takes you back to your own position. |
| Trackball press | Zoom in through neighbourhood, town, streets and houses, then back out wide. |
| `+` / `-` | Zoom one step. |
| `I` / `D` / `G` | Satellite picture, dark road map, or a plain distance grid. |

Where the deck has no picture, it shows the grid and says NO MAP HERE. The lines are
a round distance apart; they are not streets. The firmware carries pictures of one
place. For anywhere else, make a card at [lilyshark.com/map-card](https://lilyshark.com/map-card/).

## Chat

Chat shows the network the radio is tuned to. Press `P` to change network: pick a
MeshCore preset and Chat shows your MeshCore conversations, pick a Meshtastic one and
it shows those.

| Key | Action |
| :---: | --- |
| Letters, then Enter | Write and send. |
| Tab | Next conversation. The first is the one everybody shares: EVERYONE on Meshtastic, PUBLIC on MeshCore. |
| Up / Down | Older and newer messages. |

**DELIVERED** means the other person's radio confirmed that message. Nothing after a
sent message means no confirmation came back; it may still have arrived.

**On MeshCore,** people appear once the deck hears their announcement. The deck
announces itself to direct neighbours when you tune in and every fifteen minutes
after. When you first write to somebody further away, it announces itself across the
mesh so that they can read you. Unanswered messages are tried three times.

**MeshCore # channels:** open Settings, press Right for CHANNEL KEYS, choose ADD A
KEY, and type the name, such as `#test`. Anyone who knows the name can read it.

**History:** the deck keeps your recent messages. With a microSD card in, every
message is also added to `/lilyshark/chats.txt`, which opens in any text editor. That
file is **not encrypted**: whoever has the card can read it, private messages
included. Resetting the deck does not erase it.

## Spectrum

`U` picks the fast scan around the active channel, `D` the deep scan across the
whole region. Enter starts a sweep, and Enter again cancels it.

The T-Deck has one radio, so nothing is received while it sweeps. The deck shows
that traffic and capture are paused, then puts the radio back on its channel.
[How the scan works, and its limits](../reference/protocols.md#spectrum-scanning).

## Timeline filters

`A` shows everything, `H` Meshtastic, `K` MeshCore, `N` Reticulum, and `W`
everything else. On this one screen `W` is a filter, not Watch.

## What it tells you without being asked

- **A message arrives:** a banner for twelve seconds and two rising tones.
- **A node is heard for the first time:** a banner and two quieter blips.
- **A strong sign of an impostor:** a banner and the same two blips. Weaker signs
  wait in Watch without interrupting you.

In Nodes, green means heard in the last five minutes, amber in the last thirty,
red longer ago than that. Conversations are kept across a power cycle.

## Pair a phone

The deck speaks the Meshtastic app's Bluetooth protocol, so the official
Meshtastic app on iOS or Android finds it as **Lilyshark** followed by the deck's
short name. Once paired, the app shows the deck's identity, the nodes it hears
with live SNR, and the primary channel, and keeps them up to date.

- **Messages go both ways.** What the deck hears appears in the app. What you
  type in the app is sent by the deck and lands in its own chat log, marked
  DELIVERED when the other side acknowledges it.
- **Positions go to the app,** so its map shows the nodes the deck's map does.
  It also gets the deck's own exact position, over Bluetooth only.
- **Settings do not come back yet.** Changing the radio in the app has no
  effect. Use the deck's own Settings.

## Your location

The deck doesn't tell anyone where you are unless you ask it to. **Settings →
Display → SHARE POSITION** is off on a new deck. While it is off, no message or
announcement carries a location, whatever the GPS or a paired phone knows.

Turned on, other people see the centre of an area about 5.8 km tall, never your
exact spot. That is what stock Meshtastic shares on a public channel. It goes out
at most once an hour on Meshtastic, and with the deck's announcements on MeshCore.

Versions up to `v0.1.0-alpha.8` sent your exact position as soon as the GPS had a
fix. Update, or turn GPS off.

## Private messages and channel keys

A **direct message** to a node whose public key the deck has heard is encrypted
to that node alone, the way Meshtastic 2.5 does it (Curve25519 and AES-256-CCM).
The deck makes its own key pair once and keeps it, because a new one at every
start would leave everybody holding a key that no longer works. If the deck has
not heard the other node's key, the message goes out under the channel key
instead, where the rest of the channel can read it.

A **channel key** somebody gives you, added under Settings, lets the deck read
that channel and answer on it. Text it opens that way is not passed on to a
paired phone, because the phone protocol has no way to say which key was used.
[Channel key security](../security/channel-key-security.md) has the details.
