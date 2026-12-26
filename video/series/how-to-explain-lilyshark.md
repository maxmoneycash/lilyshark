# How to explain Lilyshark

**LoRa** (Long Range): the low-power radio these devices use. **RSSI** (received signal strength indicator): power arriving. **SNR** (signal-to-noise ratio): how far a signal stands above noise. **dBm**: decibels relative to a milliwatt. **PSK** (pre-shared key): a channel's shared key. **SF** (spreading factor): trades speed for sensitivity. **CRC**: a checksum that flags damaged packets. **DM**: direct message.

## "So what is it?"

**Short answer:** Open-source firmware that turns a LILYGO T-Deck into a handheld packet inspector for Meshtastic. It shows every packet it hears on one setting, how each one arrived, and what's inside when it has the key.

**Say it like this:**

> Lilyshark is firmware I made for a little LoRa handheld called the T-Deck. Think Wireshark, the packet inspection tool, but for Meshtastic radio. Any Meshtastic radio already picks up nearby packets on its frequency, even ones it can't read. It just doesn't show you. Lilyshark does: which node each one claims to be from, how strong it arrived from the last radio that sent it, and whether it got corrupted. It reads the message only on the public channel, a channel whose key I've given it, or a DM sent to me. It cracks nothing. And it's a real node, so it transmits too.

**The analogy:** A clerk at one sorting table who reads the outside of every envelope and opens only those it has a key for. *Where it breaks:* one table means one frequency, in range. Faint or collided mail never arrives. And this clerk mails its own cards.

**If a ham radio person pushes back:**

- RSSI, SNR, a frequency-error estimate and the CRC result come from the SX1262 chip. Frequency, bandwidth and SF are just what I tuned to. Frames that fail CRC are kept.
- RSSI and SNR belong to the last hop, so on a relayed packet they describe the relay. Near the floor, trust SNR. The 250 kHz noise floor is −174 + 54 + ~6 (noise figure) ≈ −114 dBm, yet LongFast decodes near −131 dBm.
- One radio, one profile. A US LongFast deck (906.875 MHz, 250 kHz, SF11, sync word 0x2B) never hears MeshCore US (910.525 MHz, 62.5 kHz, SF7, 0x12). It also misses collisions and anything sent while it transmits.
- "Spectrum" is a coarse, experimental power scan in 200 kHz steps, not an analyzer. PCAP (packet capture) export is LoRaTap. Stock Wireshark shows Meshtastic payloads as raw bytes.

**Don't say:**

- "It's passive." It beacons its name and position, sends delivery receipts, and has open Bluetooth with no PIN.
- "It sees the whole mesh."
- "It supports MeshCore and Reticulum." Only Meshtastic is proven live.

## "Does that mean you can read private group messages?"

**Short answer:** No. It reads only the default channel (whose key is published), channels whose key you enter, and modern DMs sent to the deck. It always sees the unencrypted envelope.

**Say it like this:**

> No. Lilyshark doesn't crack anything. Meshtastic's default channel uses a key that's published in the source code, so that traffic was never private. A private channel with its own random key stays scrambled unless someone in the group gives me the key. Modern direct messages are sealed to the recipient, so I only open ones sent to me. What I see on every packet is the envelope: who sent it to whom, how many hops it took, how big it is, and how strong it arrived.

**The analogy:** A channel key is a shared Wi-Fi password, and the default one is printed in the manual, so those messages are postcards. *Where it breaks:* on stable firmware anyone with the password can sign any name. And passwords never change, so old recordings open if a key leaks.

**If a ham radio person pushes back:**

- Stable 2.7.x channels use AES (the standard cipher) in counter mode, with no tamper check. The nonce comes from the 16-byte header, which is always clear: to, from (stable 32-bit IDs), packet ID, hops, channel hash, relay byte. So the PSK alone decrypts. There's no padding, so length leaks. "AQ==" is shorthand for a published key.
- DMs since firmware 2.5 use X25519 key agreement, then authenticated AES-256. Keys are static, so there's no forward secrecy. But 2.7.26 still sends one-to-one position, NodeInfo and traceroute packets under the channel key, and Lilyshark reads those if it holds that key.
- Hearing comes before reading. The frequency slot is a hash of the primary channel name: LongFast is slot 20 at 906.875 MHz, and a channel named "MyGroup" lands on slot 9 at 904.125 MHz. The deck takes only 128-bit keys, but the Android app makes 256-bit keys by default, and only the web analyzer opens those.
- Ham mode strips every PSK, because FCC rule 97.113(a)(4) bans encoding "for the purpose of obscuring their meaning." Unlicensed Part 15 users may encrypt. Lilyshark doesn't decode unencrypted ham traffic yet.

**Don't say:**

- "It decrypts private groups."
- "Give me any key and the deck reads it." It can't use 256-bit keys.
- "It's like HTTPS with the key posted online." Modern HTTPS has forward secrecy, so a leaked key doesn't open old sessions.

## "What's the max range?"

**Short answer:** There's no single number. The path decides, not the radio: a few blocks downtown, a few km between handhelds on flat ground, tens of km from a hilltop.

**Say it like this:**

> There's no single number. Range depends on the path, not the radio. In empty space my T-Deck could reach hundreds of kilometers. On Earth, hills, buildings, trees and your own body eat the signal, so height beats power. Two people on flat ground usually get a few kilometers, and the Earth's curve stops it around ten. Downtown, sometimes a few blocks. From a hilltop, tens of kilometers. The record is 331 kilometers, mountain to mountain, with outdoor antennas on a slow setting that's since been retired. And the mesh relays messages further, three hops by default.

**The analogy:** A lighthouse is bright enough to carry far beyond where anyone sees it, because height and the Earth's curve set the limit. *Where it breaks:* radio needs a fat zone around the line kept clear (the Fresnel zone, about 20 m radius midway on a 5 km link). It also bends over ridges and has to beat local noise.

**If a ham radio person pushes back:**

- Sensitivity: −174 + 54 (250 kHz) + 6 (noise figure) − 17.5 (SNR needed at SF11) = −131.5 dBm. Link budget: 22 dBm − (−131.5) = 153.5 dB. Meshtastic's own table says 153. Antenna, hand and fade losses leave about 150 dB or less.
- Free space at 906.875 MHz: path loss = 20·log(d km) + 91.59, so 153.5 dB reaches about 1,246 km. Power isn't the limit.
- Horizon ≈ 4.12·√h(m) km per end. Two people at 1.5 m: about 10 km. 1.5 m to a 300 m hill: about 76 km. Near the ground, loss grows 40 dB per decade, so two 1.5 m antennas with a 10 dB margin run out near 5.8 km. 16x the power only doubles range. Doubling antenna height buys +6 dB.
- Records: 331 km at 868 MHz on Very Long Slow (62.5 kHz, SF12, deprecated in 2.5), and 206 km to a balloon on LongFast with stock antennas. Lilyshark transmits at a fixed 10 dBm, 12 dB below a stock T-Deck. So near the ground, other radios hear it about half as far as it hears them.

**Don't say:**

- "Meshtastic does 10 miles."
- "Turn up the power" or "ham mode adds range." The SX1262 tops out at 22 dBm (about 0.16 W).
- "It's legal at 1 watt." The FCC's 1 W rule (15.247) is written for frequency-hopping systems or ones at least 500 kHz wide. A fixed 250 kHz channel is a gray area.

## "What's the difference between Meshtastic and MeshCore?"

**Short answer:** They're two firmwares for the same LoRa boards, and they can't talk to each other. The main difference is who relays: in Meshtastic nearly every node does, in MeshCore only dedicated repeaters do.

**Say it like this:**

> Same radios, different languages. Meshtastic and MeshCore are two firmwares for the same cheap LoRa boards, and they can't talk to each other. Even on identical radio settings, the packet format, routing and encryption don't match. The real difference is who repeats. In Meshtastic almost every node helps relay. In MeshCore your own radio doesn't relay. Only dedicated repeaters do. Group chats flood through the mesh in both. Direct messages flood once, then follow a learned route. Range? Same chip, same physics. That comes down to settings, antennas and height, not the brand.

**The analogy:** Meshtastic is a crowd passing along a shout. MeshCore is a chain of relay towers: after your first letter, you write the list of towers on the envelope. *Where it breaks:* everyone in range still hears routed MeshCore packets, and Meshtastic 2.6+ also learns shortcuts for DMs.

**If a ham radio person pushes back:**

- Both sync words are one byte, 0x2B and 0x12 (0x12 is stored as 0x1424 in the chip's registers). A sync word is a filter, not a password. The real barrier is the protocol: MeshCore's old EU preset matched Meshtastic's EU LongFast exactly, and they still couldn't talk.
- Range math: SF7 needs 10 dB more SNR than SF11, but a 62.5 kHz channel has a 6 dB lower noise floor. So LongFast (≈ −131.5 dBm) beats MeshCore US (≈ −127.5 dBm) by only about 4 dB, less than one S-unit (6 dB). MeshCore sends 40 bytes in 213 ms, against 559 ms on LongFast.
- Meshtastic floods with a delay based on SNR, so distant nodes go first. Normal clients cancel when they hear someone else repeat it. Routers never cancel. Hops: default 3, max 7.
- DMs flood first in both. Meshtastic 2.6+ then remembers one next hop per node. MeshCore puts the full repeater list (up to 63 one-byte IDs) in each packet.
- Neither has forward secrecy. Meshtastic DMs use authenticated AES-256. MeshCore uses AES-128 one block at a time (ECB mode) with a 2-byte tamper check.

**Don't say:**

- "They can't talk because they're on different frequencies."
- "MeshCore doesn't flood" or "Meshtastic floods everything."
- "Lilyshark reads MeshCore." Live MeshCore reception hasn't been tested, and it decrypts no MeshCore content.

## What's verified on real hardware

Tested on two T-Deck Plus units, according to the README:

- **Works:** screen, keyboard, trackball, touch, GPS, battery, and the USB link to the web analyzer. Live Meshtastic position and NodeInfo packets were decoded between the two decks at −65 dBm with zero CRC errors. DMs work both ways.
- **Caveat:** −65 dBm is a strong, close-range signal. It proves the decoding works, not the range. No range test exists.
- **Not verified:** microSD capture, the spectrum scan, live MeshCore or Reticulum reception, pairing with the official app, the iOS app, and calibration.
- **Fix before filming:**
  - The "first field session" image is simulate mode.
  - The Shelby "field capture" is synthetic.
  - "40,000 GitHub stars" is wrong. The firmware repo has about 8.4k.
  - "2-15 km per hop" has no source.
  - A MeshCore doc claims live decoding that the README says hasn't happened.

## Sources

- Lilyshark @4312a59: README.md:26-59, 480-496, 856-893; firmware/src/device/radio_service.cpp:225-498; firmware/src/core/meshtastic_payload.cpp:432-479; firmware/src/core/builtin_profiles.cpp:26-70; firmware/src/sim_main.cpp:503-548, 3797-3824, 10585-10606; firmware/src/device/tdeck_ble.cpp:225-262; firmware/include/lilyshark/core/channel_keys.h:119; webapp/src/components/intro-copy.ts:24-29; docs/development/meshcore-participation-plan.md:44-45
- Meshtastic firmware v2.7.26: https://github.com/meshtastic/firmware/tree/v2.7.26.54e0d8d (src/mesh/RadioInterface.h:21-54, RadioInterface.cpp:834-862, CryptoEngine.cpp:88-272, Channels.cpp:27-241, Router.cpp:478-677, SX126xInterface.cpp:248-249, MeshTypes.h:38-41)
- Meshtastic docs: https://meshtastic.org/docs/overview/encryption/, https://meshtastic.org/docs/overview/radio-settings/, https://meshtastic.org/docs/overview/range-tests/
- MeshCore @a366955: https://github.com/meshcore-dev/MeshCore/tree/a366955cb2f67b8e6842d4f00d2b6a554dddd88a (src/Mesh.cpp, src/Utils.cpp, docs/faq.md); presets: https://api.meshcore.nz/api/v1/config
- Semtech SX1261/2 datasheet Rev 2.2: https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1198/DS_SX1261_2_V2-2.pdf
- RadioLib 7.7.1: https://github.com/jgromes/RadioLib/tree/7.7.1/src/modules/SX126x
- FCC: https://www.ecfr.gov/current/title-47/section-15.247, https://www.law.cornell.edu/cfr/text/47/97.113
- Wireshark LoRaTap dissector: https://gitlab.com/wireshark/wireshark (epan/dissectors/packet-loratap.c)
- HTTPS (TLS 1.3) forward secrecy: https://www.rfc-editor.org/rfc/rfc8446
- Android key size: https://github.com/meshtastic/Meshtastic-Android/blob/main/core/model/src/commonMain/kotlin/org/meshtastic/core/model/Channel.kt#L72