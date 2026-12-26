# Video series plan, v2: how Meshtastic actually works, shown with real packets

6 October 2026, revised the same day after an RF and production review. This replaces the word-for-word scripts in [series-plan.md](series-plan.md), which stays for reference. Every radio and protocol fact here comes from [how-to-explain-lilyshark.md](how-to-explain-lilyshark.md) or the claim-by-claim check done for it on 6 October. Three stories come from your own commit messages instead, and each is marked: episode 5's first stranger (`245c4d9`), episode 7's 24-minute listen (`7278f58`) and episode 10's fix (`d42c5b7`). Screen names, keys, labels and behaviour come from the firmware source at `4312a59`. If a point isn't covered by those sources, it stays out of the videos. Production rules are in [editing-preferences.md](editing-preferences.md) and [shoot-sheet.md](shoot-sheet.md).

## The idea

Most Meshtastic videos make the same few points: no cell towers, long range, encrypted. This series explains how it actually works. Each episode covers one mechanism and proves it with a real Lilyshark capture or measurement. You explain it on camera in your own words. The talking points are reminders, not lines to read.

Aim for 45–90 seconds an episode. Episode 1 can run to two minutes and also be cut into four shorts.

## Rules for every episode

- **Real screens only.** Turn simulate mode off (the status bar reads `SIM MODE` while it's on). Show a packet's RAW tab once per episode: `ORIGIN RADIO` means the frame went through this radio, received or sent, and generated frames read `ORIGIN SYNTHETIC / NOT OTA`. Anything that isn't a live screen gets a label on screen: ILLUSTRATION, CALCULATION or SAMPLE.
- **Say what your decks are.** With both decks on Lilyshark, say "two decks running my firmware, speaking Meshtastic's format", not "two Meshtastic nodes". The hardware test so far is Lilyshark to Lilyshark.
- **Say the power once.** Whenever a signal or range number is on screen, mention that your decks transmit at a fixed 10 dBm (10 mW), 12 dB below a stock T-Deck's 22 dBm.
- **Signal numbers** are the chip's own readings and aren't calibrated. They describe the last radio that transmitted the packet.
- **Your own transmitted frames** read `RSSI 0.0  SNR +0.0 DB  CRC OK` in the header of every packet tab, because nothing was measured. Crop that line or say so. (The firmware should probably show `--` there.)
- **The packet screen only tries channel keys.** A DM sealed to the deck opens in Chat (`C`), but its packet screen still reads `ENC` / `HEADER`. Show the text in Chat, and don't call the packet screen broken.
- **Send test traffic as DMs between your two decks**, not as channel messages. A text on LongFast's default channel lands on every nearby Meshtastic user's phone. Never film test sends on MESHTASTIC BAY MF: that's the Bay Area community's live channel.
- **"Test first"** below means the path isn't verified on hardware yet. Try it off camera. If it works, film it as a first test and add a line to the README afterwards. If it doesn't, use the fallback. "Works today" means the README or the guide records it working on your two decks.
- **Reset after every retune.** Keyboard tuning may survive a restart. After using `-`, `+` or `F`, pick MESHTASTIC US LF again with `P` and check the RF tab reads 906.875 MHz, SF11.
- **Record the result after you see it.** Keep failures that teach the point.
- **If you don't know, say "I haven't tested that."** Hams trust that more than a guess.
- **Don't say "nobody on YouTube explains this"** on camera. Someone will link the one video that did. Say "this is the part that surprised me", or just explain it.
- **Filming the deck:** the screen is 320×240 with 6×8-pixel text. Put the camera on a stand over the deck so the screen fills most of the frame, lock focus and exposure, and kill reflections. The `S` key saves a screenshot to microSD, which is untested on hardware, so try it but don't depend on it. A held-up deck is for the face shot only.
- **Voice and naming:** 1.00× speed, no voice presets. No surname anywhere. Your macOS home folder, terminal prompt, git author line, browser profile and editor title bar all show it, so crop them. No smiling end shot: end on the device, the screen, or a 1–2 second lilyshark.com card.
- **Privacy:** use test node names. Keep channel keys and QR codes off screen. Decoded position packets show coordinates, so film away from home or keep GPS off. Don't pair a phone while filming: with no GPS fix, the deck broadcasts the paired phone's location instead. Keep the satellite map off camera at home. When you show a commit, show only that commit: other messages in the log include a precise location.
- **Keep these off screen:** the README's "first field session" image (it's simulate mode), the Shelby "field capture" (synthetic), the "40,000 GitHub stars" line in the lilyshark.com intro (the firmware repo has about 8.4k), any "2–15 km per hop" figure, the spectrum scan as evidence (experimental, restore untested), microSD files, the iOS app, and the official Meshtastic app paired to a Lilyshark deck. None of these are verified on hardware.

## Gear

| Tier | What | Used in |
| --- | --- | --- |
| **A: you have it** | Deck A and deck B, both flashed from the same image. Laptop with Chrome for lilyshark.com over USB. Camera, a stand that holds it over the deck, and a mic. | Every episode, with fallbacks |
| **B: one reflash** | Deck B flashed with stock Meshtastic from the official flasher (check it lists a T-Deck Plus build), plus the Meshtastic phone app. Afterwards, reflash it from the same image as deck A, for example both from lilyshark.com/flash. Lilyshark decoding a stock node live is itself untested, so deck B's first captured frame is a test. | 4 (rename), 6 (power step), 8 (relay) |
| **Extras** | A stand about 1.2 m tall and a box about 30 cm high. A friend to stay with deck B and film, or a chest mount. A 2 m pole only if the friend sends the pings, because nobody can type on a deck at 2 m. | 5, 6 |

No episode needs a third radio.

## Lineup

| # | Title | Mechanism | Proof | Gear |
| --- | --- | --- | --- | --- |
| 1 | The four questions people ask me | What it is, what it can read, range, Meshtastic vs MeshCore | Live frames between two decks | A |
| 2 | Anyone nearby can read these 16 bytes | The clear header, and length leaking through encryption | Two DMs, frame lengths 38 bytes apart | A |
| 3 | The default key is in the source code | Channel keys vs sealed DMs | A decoded default-channel packet, and a DM the deck opens and the browser can't | A |
| 4 | Rename your channel and your radio moves | Frequency slot hash; one radio hears one setting | Retune and watch packets vanish and return | A, better with B |
| 5 | A packet weaker than the noise | RSSI vs SNR, negative SNR | Walk test with acknowledgement pings | A + walk |
| 6 | Height beats power | Path loss near the ground | Same spot, deck on a box vs on a stand | A + box and stand; B for power |
| 7 | My radio talked too much | Airtime | Airtime per frame, and your own 24-minute listen | A |
| 8 | The radio that heard you worst repeats first | Managed flooding, hop count, relay byte | Your own packet repeated back by a stock node | B (hold without it) |
| 9 | Same chip, different language | Why Meshtastic and MeshCore can't talk | A MeshCore advert's bytes next to a Meshtastic header | A |
| 10 | The bug that made my radio deaf | Half-duplex: going back to receive after transmitting | Code, regression test, receive counter climbing | A |

---

## 1 · The four questions people ask me

**Hook (first 2 seconds):** "Can this read your private Meshtastic messages?" Open on your face, deck in hand, screen toward the camera.

**Talking points:**
- **Can you read private messages?** No. It cracks nothing. It reads the public default channel (that key is published), channels whose key someone gives me, and DMs sent to me. On everything it hears, it sees the envelope: who to, who from, how many hops.
- **So what is it?** Firmware I made for this T-Deck. Think Wireshark, the packet analyzer, but for Meshtastic radio. It shows every packet it hears on the one setting it's tuned to: who it claims to be from, how strong it arrived, whether it got damaged.
- **What's the max range?** There's no single number, and I haven't done a range test. The path decides, not the radio. Handhelds on flat ground get a few km, a hilltop gets tens of km. Height beats power.
- **Meshtastic or MeshCore?** Same radios, different languages, and they can't talk to each other. In Meshtastic almost every node relays. In MeshCore only dedicated repeaters do.
- **Can it hear both at once?** No. One radio chip listens to one setting at a time.
- **Is it just listening?** No. It sends its name, its position and delivery receipts. It just doesn't relay other people's packets.

**The fact most videos skip:** any Meshtastic radio already hears the packets on its frequency that it can't read, and relays them, because the 16-byte header is never encrypted. Lilyshark shows you what your radio was already receiving.

**On screen:**
- Open on your face with the deck in hand, then cut to the screens.
- *Private messages:* a default-channel NodeInfo on the DEC tab reading `DECODED`, then a DM from deck A arriving in deck B's Chat. Works today.
- *What is it:* deck A's Traffic screen with deck B's frames arriving. Works today.
- *Range:* any packet screen at the desk, header reading around −65 dBm, captioned "Two decks a few feet apart. This proves decoding, not range."
- *MeshCore:* the profile picker (`P`) showing MESHTASTIC US LF and MESHCORE US, one active at a time. Caption: "Settings only. Live MeshCore reception isn't tested yet."

**Don't say:** "It's passive." "It sees the whole mesh." "It supports MeshCore and Reticulum." "It decrypts private groups." "Meshtastic does 10 miles." "They can't talk because they're on different frequencies."

**Gear:** A.

**One-radio version:** deck A's own transmitted NodeInfo appears in Traffic (the code ingests every frame the deck sends, and your 3 September listen logged them). Use it for the header shot, say it's your own transmission, and crop the RSSI line. Skip the range shot.

**Caption:** The four questions I get about my Meshtastic packet inspector, answered with what it actually shows.

---

## 2 · Anyone nearby can read these 16 bytes

**Hook:** "Encryption doesn't hide this part of your message." Open on the HEX tab of a real frame with the first 16 bytes highlighted.

**Talking points:**
- The first 16 bytes of every packet are always in the clear: who it's to, who it's from, the packet ID, the hop count, a channel hash, and two routing bytes.
- That's on purpose. A relay has to forward packets it can't read.
- The channel hash is one byte, a hint rather than the name. LongFast on the default key is 0x08.
- "From" is just a claim. On stable firmware, anyone with the channel key can send a message that says it's from you, because channel messages have no tamper check.
- By default your node number comes from the radio's hardware address and stays the same, so the same ID is on every packet you send.
- Encryption doesn't hide length either. There's no padding, so a listener can tell a short message from a long one to within a few bytes. Even a sealed DM.

**The fact most videos skip:** encryption hides what you said. It doesn't hide who sent it, who it's for, how many hops it took, or how long it was.

**On screen:**
- Send two DMs from deck A to deck B: "ok" and a 40-character line. Open each on deck B's PKT tab. The frame sizes should differ by exactly 38 bytes, the difference in text length, and both carry the same 12 bytes of sealing overhead. Works today.
- Check the DM's PKT line reads `CH HASH 00`, which means sealed to the recipient. If it reads `08`, deck A hadn't yet heard deck B's NodeInfo, so it fell back to the channel key. Wait for a NodeInfo and resend.
- A default-channel NodeInfo showing `CH HASH 08  HOPS 3/3`.
- The header on the HEX tab. It shows 10 bytes a row, so the 16 bytes are the whole first row plus the first six bytes of the second. Lay labels over the real bytes (to / from / id / flags / hash / next / relay), captioned "labels added in edit". On frames from your firmware the last two read `00 00`, because Lilyshark leaves them blank on what it sends.

**Don't say:** "Meshtastic is anonymous." "The from field proves who sent it." "It broadcasts your MAC address." Say instead that the node number is derived from the hardware address. "Messages are signed": only the 2.8 prereleases add optional signing. "Wireshark decodes it": stock Wireshark shows Meshtastic payloads as raw bytes.

**Gear:** A.

**One-radio version:** send the two messages from deck A and open its own transmitted frames. The lengths are there without a receiver. Crop the RSSI line.

**Caption:** Meshtastic encrypts the message, not the envelope. These are the 16 bytes anyone nearby can read.

---

## 3 · The default key is in the source code

**Hook:** "Every Meshtastic radio ships with the same key." Open on the 16 key bytes in Meshtastic's `Channels.h`, large, with the file and version (2.7.26) on screen.

**Talking points:**
- And it's printed in the source code. The `AQ==` you see in the settings is shorthand for one byte, 0x01, meaning "use the published default key". Default-channel traffic was never private. Think postcards.
- A private channel key works like a shared Wi-Fi password. Anyone who has it can read the channel, and on stable firmware can send as anyone. Keys don't rotate, so a leaked key opens old recordings too.
- Since firmware 2.5, in fall 2024, direct messages get sealed to the person they're for, with public-key crypto. I can only open the ones sent to me.
- Not every one-to-one packet is sealed. Positions, NodeInfo and traceroutes sent to one node still use the channel key.
- My deck takes 128-bit channel keys. The Android app makes 256-bit keys by default, and only the web analyzer opens those.
- Neither kind of key gives forward secrecy.

**The fact most videos skip:** `AQ==` isn't a key. It's a one-byte code that means "the key everyone already has."

**On screen:**
- Deck B: a default-channel NodeInfo from deck A, `DECODED` on the DEC tab. Works today.
- A DM from A to B: the text appears in deck B's Chat (`C`) because it's the recipient. Check its PKT line reads `CH HASH 00` first (see episode 2). Works today.
- The same DM's packet screen on deck B still reads `ENC` / `HEADER`, because the packet inspector only tries channel keys. Say so in one line: the deck opens it in Chat with its private key, and nowhere else.
- The same DM in lilyshark.com's SNIFFER view, with deck B linked over USB. The payload should read "opaque — N bytes, not readable with the published default key". Same bytes: the deck holds the private key and the browser doesn't. Test first.

**Don't say:** "It decrypts private groups." "Give me any key and the deck reads it." It takes 128-bit keys only. "It's like HTTPS with the key posted online": HTTPS has forward secrecy. "Encryption is illegal on Meshtastic": that applies only in licensed (ham) mode under Part 97, and unlicensed Part 15 users may encrypt. "DMs hide who's talking": the header is in the clear.

**Gear:** A, with the laptop.

**One-radio version:** deck A alone, showing a decoded default-channel frame of its own and the `Channels.h` key bytes. Leave out the DM half.

**Caption:** What's actually private on Meshtastic. The default key is public, channel keys are shared passwords, and DMs are sealed.

---

## 4 · Rename your channel and your radio moves

**Hook:** "Rename your Meshtastic channel and your radio changes frequency." Open on deck A's Traffic going quiet.

**Talking points:**
- There are two separate steps: hearing a packet, then reading it. People blame the key when the radio never heard the packet.
- Unless you set the frequency slot by hand, Meshtastic picks it from a hash of the primary channel's name. LongFast lands on slot 20, 906.875 MHz. A channel called "MyGroup" lands on slot 9, 904.125 MHz.
- Secondary channels share the primary's frequency, so they show up as unreadable frames instead.
- My deck has one radio chip. It listens on one frequency, one bandwidth, one spreading factor and one sync word.
- So a private group with its own name isn't just unreadable to me. Until I retune, I can't hear it at all.
- Retune and the packets appear, still sealed without the key.

**The fact most videos skip:** the channel name picks the frequency. Rename the primary channel and the radio moves.

**On screen:**
- **Tier A (both on Lilyshark):** deck B stays on LongFast. From the Traffic screen, press `-` eleven times on deck A (one 250 kHz slot per press) to reach 904.125 MHz, and deck B's frames stop. Step back up and they return. In the edit, keep the first and last press with the frequency on screen and cut the rest. Test first: keyboard retuning isn't confirmed on hardware yet.
- **Tier B (deck B on stock Meshtastic):** rename deck B's primary channel to "MyGroup" in the app and generate a new random key there. Send a message from the app, because a stock node is otherwise quiet. Deck A on LongFast hears nothing. Step deck A to 904.125 MHz, send again, and the frame arrives with the DEC tab reading `HEADER`, kind `ENC`. That's hearing without reading in one shot. Test first.
- Optional Tier B extra: rename the channel but keep the default key. Once tuned, Lilyshark reads it anyway, because it tries the default key on every frame whatever the channel hash. Renaming moved the channel. It didn't make it private.
- The hash, run on the laptop and labeled CALCULATION (crop the prompt):

```python
def djb2(s):
    h = 5381
    for c in s.encode():
        h = (h * 33 + c) & 0xFFFFFFFF
    return h
for name in ["LongFast", "MyGroup"]:
    i = djb2(name) % 104   # US, 250 kHz: 104 slots
    print(name, "slot", i + 1, f"{902.125 + i * 0.25:.3f} MHz")
```

It prints `LongFast slot 20 906.875 MHz` and `MyGroup slot 9 904.125 MHz`, which matches the guide.

**Don't say:** "Private channels are on a different frequency." That's only true when the primary channel is renamed and the slot is automatic. "The sync word is a password." "Lilyshark scans every channel." It hears one setting at a time, and the spectrum scan is experimental and decodes nothing.

**Gear:** A. Tier B and the phone app for the rename version.

**One-radio version:** the CALCULATION, plus deck A on LongFast with the profile picker open, explained with a diagram (ILLUSTRATION) of two slots.

**Caption:** Your Meshtastic channel name picks your frequency. Rename it and a radio on the default slot hears nothing.

---

## 5 · A packet weaker than the noise

**Hook:** "This packet arrived weaker than the noise." Open on a real frame with a negative SNR, the SNR value large. If you don't catch one, use: "Negative SNR doesn't mean the link failed."

**Talking points:**
- RSSI is the power arriving, in dBm. SNR is how far the signal stands above the noise.
- In a 250 kHz channel, the receiver's own noise floor works out to about −114 dBm in a quiet spot. In town, interference raises it. On paper, LongFast still decodes around −131.
- So SNR can go negative and the packet still arrives. LongFast can decode down to about −17.5 dB.
- Near the floor, RSSI is mostly measuring noise. Read SNR there.
- Near the limit you don't lose everything at once. The signal fades up and down, so some pings come back and some don't.
- Both numbers belong to the last radio that transmitted. On a relayed packet, that's the relay. And Lilyshark keeps frames that fail their CRC check, which a normal radio throws away.

**The fact most videos skip:** a LoRa packet can be decoded below the noise floor. Negative SNR is normal.

**On screen:**
- Walk test. Deck B stays at a base with your friend, or somewhere in the open you can leave it. Not inside a car (the metal body eats the signal), and not at home. You carry deck A. Every DM from A asks for an acknowledgement, and B sends one back by itself. Deck A records the acknowledgement's RSSI and SNR, and deck B records the DM's. Send five short pings per stop ("1" to "5"). Run the ping once off camera first (DMs both ways work today; the acknowledgement path is in the code).
- Stops: next to B, then further out until SNR goes negative or the pings stop coming back. In the open that can take longer than you'd expect at 10 dBm. A building or a rise between you gets there sooner. At each stop, show the PKT tab of the latest acknowledgement.
- The Timeline screen (`T`), with packet rate, SNR and any CRC failures on one clock.
- Note the numbers as you go, and put the real values in a lower third: "chip readings, not calibrated". Show a `CRC BAD` frame if you catch one.
- Keep deck A's antenna vertical and your body in the same position at every stop.
- Optional story, your own record: your 2 September commit (`245c4d9`) says the one stranger the deck had heard from the Bay Area community came in at −115 dBm and SNR −12.7 dB. Check which profile it was on. On MediumFast (SF9) that's right at the typical limit, about −12.5 dB. If you still have that frame or a screenshot, it's a stronger opener than anything from the walk. Confirm it before telling it, and don't repeat the commit's "a decibel or two above the floor".

**Don't say:** "RSSI tells you how far away it is." "−120 means no signal." Any one-size "good SNR" number. "Calibrated." Don't describe a pattern you didn't see on the day. Read a relayed packet's numbers from the packet itself, not the Nodes list, which files them under the original sender.

**Gear:** A, an open walking route, and a friend or chest mount.

**One-radio version:** the RF tab of any desk packet, plus a CALCULATION card: −174 + 54 + 6 = −114 dBm, and −114 − 17.5 = −131.5 dBm. Say the walk is coming.

**Caption:** A LoRa packet can arrive weaker than the noise. Why SNR matters more than RSSI, measured on a walk.

---

## 6 · Height beats power

**Hook:** "Sixteen times the power. Only double the range." Put "16× power = 2× range (near the ground)" on screen from the first frame, so the qualifier is there before anyone can object. Open on deck A sitting on the box, then on the stand.

**Talking points:**
- There's no single range number. The path decides, not the radio.
- In free space, a stock T-Deck's link budget, about 153 dB, would reach over 1,000 km on paper. Power isn't what stops it.
- Near the ground, the signal fades much faster: 40 dB every time the distance goes up ten times. So 16 times the power, 12 dB, only doubles the range.
- Height works the other way. Double the antenna height and you gain about 6 dB. Four times the height is about 12 dB, the same as sixteen times the power.
- The 206 km Meshtastic contact to a balloon used stock antennas. Height did that.
- My decks both transmit at 10 dBm, so this link has 12 dB less margin than two stock T-Decks would. Stock radios hear my deck about half as far as it hears them.

**The fact most videos skip:** near the ground, doubling antenna height buys about as much as four times the power.

**On screen:**
- Pick a spot on episode 5's route, well away from deck B, where pings from deck A on the stand come back with SNR between about 0 and +8 dB. That leaves room for the low position to still get through. Deck B stays at its base.
- Deck A on the box (about 30 cm), then on the stand (about 1.2 m), then on the box again (A–B–A). That's four times the height, so flat ground predicts about 12 dB. You can type on the deck at both heights, so this works alone. Keep the antenna vertical and your body in the same spot each round. Send five pings per round. Afterwards, read the acknowledgements from Traffic (it keeps the last 64 frames) and show the median SNR for each round. Report what happened, including "no clear difference here".
- With a friend at deck B instead, they send the five pings to deck A on a call, and deck A can go on a 2 m pole, because it answers by itself.
- **Tier B (at the desk or in the yard):** with deck B on stock Meshtastic, set its TX power in the app to 10 dBm, then 22 dBm. Send five DMs from the app to deck A each time. Deck A should see about 12 dB more RSSI. That's 16 times the power on screen, next to what four times the height bought. Test first.
- CALCULATION cards: free space (153.5 dB reaches about 1,246 km at 906.875 MHz), the horizon (about 10 km between two people at chest height, about 76 km from chest height to a 300 m hill), and the clear zone (the first Fresnel zone is about 20 m in radius at the middle of a 5 km link; you want at least 60% of it, about 12 m, clear).

**Don't say:** "Meshtastic does 10 miles." "Turn up the power" or "ham mode adds range": the SX1262 tops out at 22 dBm, about 0.16 W. "It's legal at 1 watt": the FCC's 1 W rule is written for frequency-hopping systems or ones at least 500 kHz wide, and a fixed 250 kHz channel is a gray area. "The record is 331 km" without adding "with outdoor antennas, on a slow setting that's since been retired". "Power doesn't matter": say height beats power. "My deck gets X km": there's no range test. "The balloon link was on today's LongFast": it was on older firmware, when LongFast used a slower coding rate.

**Gear:** A, a box and a stand. A friend for the pole version. Tier B for the power step.

**One-radio version:** the CALCULATION cards and the RF tab, presented as math, not as a test.

**Caption:** Why antenna height beats transmit power for Meshtastic range. The math, and one real test.

---

## 7 · My radio talked too much

**Hook:** "My radio was announcing itself 120 times too often." Open on your 3 September commit message (author line cropped), then the deck.

**Talking points:**
- A LoRa channel is shared. While one radio talks, everyone else nearby on that setting waits or collides.
- On LongFast, a 40-byte packet holds the channel for about half a second. Every repeat spends that again, so a packet that uses all three hops goes out at least four times.
- The story: my early firmware sent its name, a NodeInfo packet, every 90 seconds, and its position every 60. Stock Meshtastic sends NodeInfo every 3 hours. That's 120 times as often.
- In a 24-minute listen on the Bay Area slot, my deck logged 42 transmissions. All 42 were its own. It heard nobody else that day.
- To be fair, that was still under half a percent of the channel. The problem is scale: on MediumFast, a hundred decks like mine would use nearly half the channel before anyone relayed anything.
- Now it's NodeInfo every 3 hours and position every 15 minutes when it has a fix. Current stable Meshtastic defaults position to an hour, so mine is still chattier there.

**The fact most videos skip:** airtime is the shared budget. A chatty node spends everyone's, and each relay spends it again.

**On screen:**
- Send a 5-character DM and a 100-character DM from deck A to deck B on MESHTASTIC US LF. Show the RF tab's `AIR … MS` on each of your own frames, labeled "computed from length and settings". Expect roughly half a second and a bit over a second. Your own frames carry airtime in the code, so this works on one deck.
- The same short DM at a slower and a faster spreading factor: press `F` on deck A until the RF tab reads SF9 (four presses: 12, 7, 8, 9), send it again, and compare AIR. Deck B won't hear it, and that doesn't matter, because the airtime is on your own frame. Press `F` twice more to get back to SF11. Test first, since keyboard tuning isn't confirmed on hardware. Fallback: a CALCULATION card (40 bytes: 559 ms on LongFast, 160 ms on MediumFast).
- Don't switch to MESHTASTIC BAY MF to film test sends. That's the community's live channel, and an airtime episode that spends their airtime will get called out.
- The Airtime screen (`6`), showing the last 60 seconds of channel use, your own sends included.
- Your 3 September commit (`7278f58`) describing the 24-minute listen, with the author line cropped. The story comes from that commit, not from the guide, so check you remember the setup before telling it. Its duty-cycle figures (0.24% for position and 0.21% for NodeInfo at the old spacing) are the source for "under half a percent". The "hundred decks" line is a CALCULATION from them.

**Don't say:** "Measured airtime." It's computed. "Meshtastic sends position every 15 minutes." The docs say that, but stable 2.7.26 defaults to an hour, so it depends on version. Stick to NodeInfo every 3 hours. "My radio was flooding the channel": it used under half a percent. "Nobody else is on the Bay Area mesh." Your deck heard nobody that day, from where you were.

**Gear:** one deck works; two is better.

**One-radio version:** this is already a one-deck episode.

**Caption:** My radio was announcing itself every 90 seconds. Stock Meshtastic does it every 3 hours. What airtime is, and why a mesh runs out of it.

---

## 8 · The radio that heard you worst repeats first

**Hook:** "The radio that heard you worst repeats you first." Open on your own packet and its echo, one above the other in Traffic.

**Talking points:**
- Meshtastic floods broadcasts, and almost every node can repeat them.
- Before repeating, each node waits a little. The weaker it heard you, the shorter the wait, so the farthest node tends to go first.
- Normal clients cancel their repeat when they hear someone else's. Routers never cancel.
- Every packet starts with three hops, and each repeat uses one. The header also keeps the starting number, so you can count how many were used.
- The relay byte is the last byte of whoever repeated it. And the signal numbers you see belong to that relay, not the sender.
- DMs flood first, and since 2.6 they remember a next hop. MeshCore is different: your own radio doesn't relay, only repeaters do.

**The fact most videos skip:** the wait before repeating is shorter for weaker signals, so the radio that barely heard you is usually the one that carries it on.

**On screen:**
- **Tier B:** deck B on stock Meshtastic in the CLIENT role, a few metres from deck A. Make deck A broadcast something that lands in nobody's chat: reboot it, and it sends its NodeInfo at boot. Deck B repeats it, and deck A hears its own packet come back with the same packet ID and `HOPS 2/3` instead of `3/3`. Show both frames in Traffic, then both PKT tabs side by side. The relay byte isn't labeled on the deck. It's byte 15, the sixth byte of the HEX tab's second row: `00` on your original (Lilyshark leaves it blank) and the last byte of deck B's node number on the echo. lilyshark.com's SNIFFER view labels it "Relay node". The echo's signal numbers are deck B's. Test first.
- The wait itself, as a source shot: the SNR-weighted delay function in Meshtastic's `RadioInterface.cpp`, with the version on screen. Two decks can't race, so this part is shown in code, not on air.
- **Tier A fallback:** a direct packet's `HOPS 3/3` (no hops used), plus an ILLUSTRATION of three nodes and the SNR-weighted wait. Lilyshark doesn't relay, so two Lilyshark decks can't show a real repeat. If the reflash day doesn't happen, hold this episode rather than run it on an illustration alone.

**Don't say:** "Meshtastic floods everything" or "MeshCore doesn't flood": group messages flood in both, and DMs flood first in both. "Seven hops is the hard limit": since 2.7.11, favorited routers can pass a packet on without using up a hop, so 7 is the field's maximum. "My deck relays": it doesn't. "The farthest node always goes first": the wait is random within a window, and the window is shorter for weaker signals.

**Gear:** Tier B. Tier A for the fallback.

**One-radio version:** the Tier A fallback works with one deck, using one of its own frames to show `HOPS 3/3` (crop the RSSI line).

**Caption:** In a Meshtastic flood, the radio that heard you worst repeats first. Here's my own packet coming back through another radio.

---

## 9 · Same chip, different language

**Hook:** "Same radio chip, and they still can't talk." Open on the two RF tabs side by side, `SYNC 002B` and `SYNC 1424`.

**Talking points:**
- Meshtastic and MeshCore are two firmwares for the same cheap LoRa boards, and they can't exchange messages.
- It isn't the frequency. MeshCore's old EU setting used exactly Meshtastic's EU LongFast frequency, bandwidth and spreading factor. Only the sync word differed. And even if you matched that, the packet format, routing and encryption don't match.
- The sync word is one byte: 0x2B for Meshtastic, 0x12 for MeshCore. It's a filter that helps a radio ignore the other network, not a password.
- Who relays: in Meshtastic almost every node does. In MeshCore only repeaters do, and once a route is learned, a direct message carries the list of repeaters with it.
- Range: same chip, same physics. On paper LongFast hears about 4 dB deeper than MeshCore's US setting, less than one S-unit. The Bay Area's MediumFast is about 1 dB worse than MeshCore US.
- Neither has forward secrecy. Meshtastic DMs use authenticated AES-256. MeshCore uses AES-128 one block at a time (ECB mode), with a 2-byte tamper check.

**The fact most videos skip:** even on the same frequency, bandwidth and spreading factor they can't talk. The sync word filters first, and the protocol is the real wall.

**On screen:**
- The two RF tabs: `SYNC 002B` on MESHTASTIC US LF and `SYNC 1424` on MESHCORE US. Say that Lilyshark shows Meshtastic's word as the one-byte value and MeshCore's in the chip's register form. 0x12 is stored as 0x1424, and 0x2B would be 0x24B4. A ham will notice the two are in different forms.
- Both decks on MESHCORE US. Reboot deck B and pick MESHCORE US with `P`. Its first advert after boot goes out at once (later ones wait 15 minutes). If nothing goes out, the Events screen (`7`) says why. Deck A should capture it, with the PKT tab's `ROUTE … TYPE … PATH` line in place of Meshtastic's `CH HASH … HOPS`. If it does, say exactly that: "my two decks exchanged a MeshCore-format advert; I haven't tried this against a real MeshCore network." If it doesn't, show that instead. Test first.
- The advert's first bytes on the HEX tab next to a Meshtastic frame's first bytes, with labels laid over (ILLUSTRATION over real bytes). Meshtastic starts with a 4-byte destination. MeshCore starts with one header byte (route type, payload type, version) and a path length. A Meshtastic radio that somehow heard this would read the first four bytes as an address. That's the different language, byte by byte.
- Keep GPS off. A MeshCore advert carries the deck's name, and its location when it has a fix, signed but not encrypted.

**Don't say:** "They can't talk because they're on different frequencies." "Lilyshark reads MeshCore." It decodes structure only, and even MeshCore's Public channel stays opaque. "MeshCore has more range," or the reverse. "MeshCore doesn't use public-key crypto." It does, like Meshtastic DMs; the cipher is what differs. "The sync word encrypts."

**Gear:** A.

**One-radio version:** both profiles' RF tabs on one deck, plus an ILLUSTRATION of who relays in each.

**Caption:** Meshtastic and MeshCore run on the same radios and still can't talk. It isn't the frequency.

---

## 10 · The bug that made my radio deaf

**Hook:** "My radio went deaf after its first transmission." Open on your face, then the first line of the fix's commit message: "The radio had never received a frame."

**Talking points:**
- The symptom: the radio said it was receiving, but its receive counter sat at zero. That's after an hour next to another deck beaconing every minute.
- The chip can't listen while it talks. After every transmission, the firmware has to put it back into receive.
- The chip tells the firmware "a packet is ready" on a pin called DIO1. Transmitting unhooked the code listening on that pin, and going back to receive never hooked it up again.
- The deck announces itself at boot, so it went deaf before it had heard anything.
- The fix hooks the handler back up before receive starts. Right after flashing it, a deck that had heard nothing started getting its neighbour's position beacons at −43 dBm, and the counter went 0, 1, 2, 3.
- A test now transmits, fires the interrupt, and requires the frame to reach the capture. Undoing the one-line fix fails it.

Optional, if you want to mention it: how you build with AI coding agents, and that the two-deck tests are where you find out what's real.

**The fact most videos skip:** a LoRa radio is half-duplex. Every transmission takes it out of receive, and every one is a chance to forget to switch back.

**On screen:**
- `resumeReceive()` in `firmware/src/device/radio_service.cpp` calling `setDio1Action()` before `startReceive()`, and `testTransmitLeavesReceiverAbleToDeliverPackets()` in `firmware/test/radio_service_integration/`. Show two or three lines of each, large.
- The test output, labeled "host test, fake radio".
- Live: deck A sends a DM, and the counter in the status bar's right corner (`MT` and a number) keeps climbing as deck B's frames arrive. Unplug USB first: while the analyzer is linked, that corner reads `USB LINKED` instead. Works today.
- Your 21 August commit (`d42c5b7`) for the −43 dBm and 0, 1, 2, 3 details, author line cropped. Your own record.
- Crop the editor title bar and the terminal prompt.

**Don't say:** "The test proves it works on hardware." It's a host test, and the live shot is the hardware evidence. Don't recreate a broken deck for the camera.

**Gear:** laptop and two decks.

**One-radio version:** the code and the test only, without the live shot.

**Caption:** My LoRa radio went deaf after its first transmission. The missing step, and the test that catches it now.

---

## Filming order

**Before filming (one evening, off camera):**
- Flash both decks from the same image. Turn simulate mode off, set test node names, turn GPS off indoors, and don't pair a phone.
- Try every "test first" item you plan to use and write down what happened: keyboard retuning (`-`, `+` and `F`), the DM acknowledgement ping, the SNIFFER view of a DM, the MeshCore advert between decks, and the `S` screenshot key.
- Send one DM each way and check it reads `CH HASH 00`.
- Do a 15-second camera and mic test, including the overhead screen shot, and play it back at normal speed on a phone.
- Do the practice questions below out loud.

**Order:**
1. **Pilot: episode 2**, at the desk. It's one setup and two messages. Review the audio, the face shots and the screen shots against the editing preferences before you film more.
2. **Desk day:** 3, 4 (tier A version), 7, 9, 10, then **episode 1 last**. That order goes from both decks on LongFast, to retuning deck A, to both on MeshCore, then code. By episode 1 you'll have real footage of every screen it uses and will have explained each topic once. If your voice or the light changes, stop after 4 and do the rest another day.
3. **Outdoor day:** 5 (the walk), then 6 (box vs stand) at a spot on the same route, on the same outing. Bring the friend if you can: they keep deck B safe and film.
4. **Optional reflash day (tier B):** 8 (relay), the rename version of 4, and the power step for 6, all at the desk or in the yard. Reflash deck B from the same image as deck A afterwards.

**Release order:** 1 to 10 as numbered. Post episode 1 once 2 and 3 are edited, so the follow-ups are ready when people start asking. Without the reflash day, hold 8 and release 9 and 10 after 7.

---

## Practice before filming

Answer each question out loud, in under 20 seconds, without notes. Record it on your phone and play it back at normal speed. If you reach for a "don't say" phrase, try again. If you can't answer one without notes, don't film the episode that depends on it yet.

1. **"So it's a passive sniffer?"**
   Cover: no. It sends its name and position, acknowledges DMs, and has open Bluetooth with no PIN. It doesn't repeat other people's packets.
   Trap: "it just listens."

2. **"Whose signal is that −65 dBm?"**
   Cover: the last radio that transmitted it, which is the relay if the packet was relayed. It's the chip's own reading and isn't calibrated. −65 is close range, so it proves decoding, not range.
   Trap: treating RSSI as distance.

3. **"So you can decrypt Meshtastic?"**
   Cover: nothing is cracked. The default key is published. It reads channels whose 128-bit key I'm given (256-bit keys only in the web analyzer), and DMs sealed to me. Anyone can read the header.
   Trap: "give me any key and I can read it."

4. **"What range do you get?"**
   Cover: I haven't done a range test. The path decides, and height beats power. My decks transmit at 10 dBm, 12 dB below stock.
   Trap: quoting any km figure as your own.

5. **"Does it work with MeshCore and Reticulum?"**
   Cover: the decoders exist and pass tests, but only Meshtastic is proven live on hardware. It listens to one profile at a time, and MeshCore content stays opaque, even the Public channel.
   Trap: "it supports all three."

6. **"Why only 10 dBm?"**
   Cover: it's fixed in my firmware right now, with no power setting yet. It means other radios hear me about half as far as I hear them.
   Trap: inventing a reason after the fact.

Also be ready for "Did you write this, or did AI?" Decide on one honest sentence before you film.

**Numbers worth knowing cold:**

| | |
| --- | --- |
| US LongFast | 906.875 MHz, 250 kHz, SF11, sync word 0x2B, slot 20 |
| MeshCore US | 910.525 MHz, 62.5 kHz, SF7, sync word 0x12 |
| Transmit power | Lilyshark 10 dBm (10 mW, fixed), stock T-Deck 22 dBm (about 0.16 W) |
| Noise floor / sensitivity (250 kHz, SF11) | about −114 dBm / about −131.5 dBm, on paper |
| Lowest SNR that decodes (typical) | SF7 −7.5 dB, SF9 −12.5 dB, SF11 −17.5 dB |
| Height near the ground | 2× height ≈ +6 dB, 4× ≈ +12 dB (flat ground, far apart) |
| Header | 16 bytes, always in the clear |
| Hops | default 3, the field's maximum is 7 |
| Default key | `AQ==` is one byte, 0x01, meaning the published key |
| Channel keys | the deck takes 128-bit; the Android app makes 256-bit |
| 40-byte packet | LongFast 559 ms, MediumFast 160 ms, MeshCore US 213 ms |
| LongFast vs MeshCore US | about 4 dB apart, less than one S-unit (6 dB) |
| Lilyshark beacons now | NodeInfo every 3 h, position every 15 min with a fix |

---

## What changed from v1

- Talking points instead of scripts, so you can say it your own way.
- One mechanism per episode, each proved with a real capture or measurement.
- Episode 1 is the four questions people actually ask.
- The hedging moved out of the spoken lines and into the "don't say" and "test first" notes.
- Dropped: the spectrum-scan episode (experimental, restore untested) and "send a message without a cell tower", because most Meshtastic videos already do that one.

**Fixed in the 6 October review:**

- Episode 7's hook said the deck "talked 120 times more often". Only NodeInfo was 120 times stock. Overall it was about 23 times the documented rate and still under half a percent of airtime, and the episode now says so.
- Screen details checked against the firmware: the header spans one and a half HEX rows, the relay byte is unlabeled on the deck, opaque frames read `HEADER` / `ENC`, a DM to the deck opens only in Chat, and the deck's own advert command has no lilyshark.com button (the site's advert buttons drive a MeshCore companion radio), so episode 9 now uses the deck's first advert after boot.
- Episode 9's main shot showed silence across two different frequencies, the reason the episode says isn't the real one. It now compares the two protocols' bytes.
- Episode 6's pole test needed someone to type on a deck held 2 m up. It's now box vs stand, which works alone and lines up with the 16× hook.
- Test sends moved off the public channel and the Bay Area community channel. Phone pairing, the commit log and deck B's base were added to the privacy rules. Episode 10's unsourced "one-way traffic" line was replaced with the commit's own hardware result.
