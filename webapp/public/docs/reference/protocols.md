# Protocols and radio profiles

What Lilyshark reads from each protocol, what it leaves closed, and the radio
settings it starts from.

LoRa protocols do not announce themselves, so Lilyshark does not guess. The radio
profile you pick decides which decoder runs. A frame that decoder can't explain is
kept as raw bytes with its radio measurements.

## What is decoded

| Protocol | Read today | Stays closed |
| --- | --- | --- |
| **Meshtastic** | The outer header: source, destination, packet id, channel hash, hop limit and start, next hop, relay, and the broadcast, acknowledge and MQTT flags. Payloads on the default channel, and on any channel whose key you have added. | A channel whose key you don't have. |
| **MeshCore** | Version 1 route and payload type, path, transport codes, group channel, acknowledgement checksum, and a check that the lengths add up. The web analyzer also reads adverts. Chat opens direct messages sent to this deck, Public, and channels you have added. | Other people's direct messages, channels without a key, and anonymous messages. |
| **Reticulum / RNode** | The RNode header, split marker, header type, packet and destination type, context, hops and address hashes. LXMF messages that were sent without encryption: both addresses, time, title, body and field count. | LXMF to a single destination, which is encrypted end to end, and anything under an interface access code. |
| **Anything else** | The bytes, whether the CRC passed, and every radio measurement. | It is labelled unknown, never guessed. |

No decoder attacks a cipher. The default Meshtastic channel is readable because
its key is published. Any other channel needs a key somebody gives you.

Some fields look like identities and are not. MeshCore transport codes are not
node ids, and Reticulum's 32-bit prefixes are not full addresses. The interface
does not present them as such.

What has been tested against live traffic is in
[project status](../development/status.md).

## Radio profiles

Press `P` on the deck to choose one, then [tune it](../guide/using-the-deck.md#tuning-the-radio)
to the network in front of you.

| Name on the deck | Frequency | Bandwidth | SF | CR | Sync word | Preamble |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `MESHTASTIC US LF` | 906.875 MHz | 250 kHz | 11 | 4/5 | `0x2B` | 16 |
| `MESHCORE US` | 910.525 MHz | 62.5 kHz | 7 | 4/5 | `0x1424` | 32 |
| `MESHCORE LEGACY` | 915.000 MHz | 250 kHz | 10 | 4/5 | `0x1424` | 16 |
| `MESHTASTIC BAY MF` | 913.125 MHz | 250 kHz | 9 | 4/5 | `0x2B` | 16 |
| `RNODE EXAMPLE US` | 915.000 MHz | 125 kHz | 8 | 4/5 | `0x1424` | 18 |
| `RNODE EU 868` | 868.000 MHz | 125 kHz | 9 | 4/5 | `0x1424` | 18 |
| `RNODE US FAST` | 915.000 MHz | 500 kHz | 7 | 4/5 | `0x1424` | 94 |

These are starting points. Reticulum networks choose their own settings, so the
RNode entries are examples rather than standard channels. Use settings that match
the network and that are legal where you are. More profiles can be added in
`firmware/src/core/builtin_profiles.cpp`.

## Receiving

The SX1262 listens on one profile at a time. Every frame is recorded, including
those that fail their CRC, and the radio goes straight back to listening.

## Spectrum scanning

The scan uses the SX1262's spectral-scan patch, which reads a 33-bin histogram of
signal power at each frequency step.

| Mode | Covers | Samples per step |
| --- | --- | ---: |
| **Fast** | 11 steps around the active channel | 64 |
| **Deep** | The whole band: 902 to 928 MHz in 200 kHz steps in the US, 863 to 870 MHz in 100 kHz steps in Europe | 512 |

The scan has the radio to itself, so receiving and capture stop until it ends.
Every way out of a scan, finished, cancelled, timed out or failed, puts the active
profile back, and the deck reports it if that fails.

Semtech and RadioLib both call this feature experimental, and putting the radio
back afterwards has not yet been proven on a physical T-Deck.
