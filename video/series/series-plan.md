# Ten short videos with Max

Draft recording pack, 6 October 2026. Written for fresh footage. No new video has been recorded or rendered.

The format is a short explanation from Max, followed by a readable demonstration with his own voice continuing over it. Aim for 45–65 seconds per finished video, allowing the demonstration time to breathe. The scripts are prompts to speak from; natural wording is welcome. If a take runs long, shorten the script before changing the audio speed.

Start with **01, 08, and 10**: an understandable radio demo, a look inside Lilyshark, and a specific engineering story. Record and review one pilot before shooting the whole series.

Hardware availability and preferred amount of face footage are still awaiting confirmation. The working format uses a brief on-camera opening, hands and devices, and screen recordings. Two compatible nodes are needed for the live messaging and comparison tests; a third is only needed for an actual relay demonstration. Single-device and labelled-sample alternatives are included below.

Companion documents: [editing preferences](editing-preferences.md) and [shoot sheet](shoot-sheet.md).

## The lineup

| Episode | Working title | What the viewer sees |
| --- | --- | --- |
| 01 | Send a message without a cell tower | A fresh test message arriving on a second radio |
| 02 | What LoRa does, and what Meshtastic adds | A physical device and a simple stack diagram |
| 03 | How a message gets another hop | A clearly labelled relay diagram or a verified three-node test |
| 04 | Why two nearby radios can miss each other | Mismatched settings, then a successful controlled retest |
| 05 | Reading RSSI and SNR | One packet's actual measurements, enlarged and explained |
| 06 | Does moving the antenna help here? | A small repeatable placement test with honest results |
| 07 | What a slower radio setting costs | Airtime illustrated at a fixed bandwidth |
| 08 | Inside a LoRa packet with Lilyshark | Header fields, RF measurements, and payload bytes |
| 09 | What a spectrum scan tells you | A sweep beside a packet view, with each identified correctly |
| 10 | The bug that made my radio stop hearing | The missing interrupt handler and the regression test |

## 01 · Send a message without a cell tower

**Say:**

> I'm sending a message between these two radios without a cell tower. This one is the sender, and this one is the receiver. They use LoRa to carry a small packet over the air. For this test, both devices have matching Meshtastic settings, and I've disabled their internet connections. I'll send a message we haven't used before, so you can match it on both screens. This is a direct link between two nodes. Distance, obstacles, and the radio settings all affect whether it arrives. Let's see what happens here.

**Film:** Hold both devices for the opening. Show the test setup, including disabled Wi-Fi and MQTT paths, without showing keys. Record sending a unique harmless message such as `BENCH 01`, and hold on the receiver long enough to read it. Finish with a spoken observation recorded after the attempt: “That message arrived,” or an accurate description of the failure.

**End frame:** The receiving screen with the test text. No portrait outro.

**Before recording:** Confirm what firmware is actually on each device. If both run Lilyshark, say “matching Meshtastic radio profiles in Lilyshark” instead of implying official Meshtastic firmware. Use an isolated pair with a matching custom channel configuration and no gateway; disabling internet on a phone alone does not prove the RF route stayed offline. Bluetooth can remain on if it is the phone-to-node connection.

**One-node alternative:** Explain the connection with a diagram and say “This is the setup for a two-radio test.” Do not edit in an unrelated incoming message as the result.

Technical basis: [Meshtastic radio configuration](https://meshtastic.org/docs/configuration/radio/lora/) and the project's [hardware status](../../README.md#project-status). The current repository reports two-device exchanges; this episode still needs its own recorded attempt.

## 02 · What LoRa does, and what Meshtastic adds

**Say:**

> There are a few different pieces inside this little device. The T-Deck is the hardware. Its radio chip can use LoRa to send bits through the air. Meshtastic adds a network protocol and software for things like messages and relaying. MeshCore is another system that can use LoRa. Reticulum can use a LoRa radio through an RNode interface, and it also supports other transports. Using the same kind of radio doesn't make those networks automatically understand each other. In Lilyshark, I choose a radio profile and inspect the packet format that matches it.

**Film:** A close-up of the device, followed by a simple diagram: `T-Deck hardware → LoRa radio link → chosen network protocol`. Show Meshtastic, MeshCore, and Reticulum as separate alternatives above the link, with no arrows implying automatic bridging. End on Lilyshark's profile picker.

**End frame:** The selected profile and its actual settings.

**Accuracy note:** A device can run different firmware or support different profiles without participating in every network simultaneously. Reticulum is not limited to LoRa. GPS provides positioning; it is not a transport carrying the chat in this setup. Lilyshark's live MeshCore and RNode paths remain unverified according to the current README.

Technical basis: [Lilyshark protocol coverage and profile boundaries](../../README.md#protocol-coverage). Show only the available hardware; the diagram covers the other systems.

## 03 · How a message gets another hop

**Say:**

> Suppose this radio can reach the middle node, but can't reach the one over here. A relay can give the packet another hop. For Meshtastic broadcasts, eligible nodes use managed flooding. They may repeat a packet, while timing and duplicate suppression limit unnecessary repeats. The hop limit bounds how far that process can continue. Each retransmission also takes time on the shared radio channel. Adding a useful relay can extend a path, but adding nodes doesn't guarantee better delivery. You still need a working radio link between each part of the route.

**Film:** Point to three labelled objects on a table: A, B, C. Animate A → B → C with the label `ILLUSTRATION`. A real relay demonstration is optional and requires evidence that A–C was not already a direct link. Record firmware versions and relay settings if using hardware.

**End frame:** The full illustrated route, or the receiver's actual result.

**Accuracy note:** This script is specifically about broadcasts. Current Meshtastic documentation describes next-hop routing for direct messages as well. A two-node exchange cannot prove a relay occurred, and a node appearing on a map does not establish a usable route.

Technical basis: [Meshtastic mesh broadcast algorithm](https://meshtastic.org/docs/overview/mesh-algo/).

## 04 · Why two nearby radios can miss each other

**Say:**

> These radios can be right next to each other and still miss a message. Before changing antennas, I check their configuration. The actual frequency and modem settings need to match. In Meshtastic, the preset controls things like bandwidth and spreading factor. I also check the frequency slot, because the channel name can affect it when the slot is automatic. Once packets are getting through, I check the chat channel's name and key. Those are separate things to troubleshoot: receiving the radio packet, and being able to read the message inside it.

**Film:** Record both initial configurations. On your own test pair, change one setting, demonstrate the resulting failure, then restore the known-good configuration and repeat the same test. Do not expose the channel key or sharing QR code. Enlarge the relevant setting instead of showing an entire unreadable screen.

**End frame:** The restored setting and the successful retest, if it succeeds.

**Accuracy note:** Show the actual firmware's settings. For Lilyshark profiles, also account for protocol-specific sync word and framing. Frequency labels must come from the device being filmed, rather than a generic “915 MHz” overlay.

Technical basis: [LoRa configuration](https://meshtastic.org/docs/configuration/radio/lora/) and [channel configuration](https://meshtastic.org/docs/configuration/radio/channels/).

## 05 · Reading RSSI and SNR

**Say:**

> When I open a packet in Lilyshark, I look at RSSI and SNR together. RSSI describes received signal strength, usually in dBm. SNR compares the signal with the noise, in decibels. They're different measurements. LoRa can decode some packets with a negative SNR, depending on the modem settings. So a minus sign by itself doesn't mean the link has failed. I'll point out both values on this packet, then check several more from the same setup. These readings help explain reception, but they don't give me a dependable distance measurement on their own.

**Film:** Open one real received packet or an explicitly labelled sample. Point to each field as it is named. Speak the values from the screen in a separate pickup sentence. Show a few more packets from the same source and settings if you have them.

**End frame:** A readable pair of values with units.

**Accuracy note:** Do not invent a universal “good SNR” threshold. On relayed traffic, these RF measurements describe the last received radio transmission, not the entire journey from the original sender.

Technical basis: [Semtech's explanation of sensitivity and negative SNR](https://blog.semtech.com/long-range-with-lora), plus Lilyshark's [RF metadata and packet inspector](../../README.md#what-lilyshark-shows).

## 06 · Does moving the antenna help here?

**Say:**

> I'm testing whether moving this radio gives it a clearer path. The other node stays in the same place. I'll keep the antenna, transmit power, and modem settings the same, then compare two positions here. At each position, I'll send the same number of numbered messages and record how many arrive. I'll also save the signal readings for the packets we receive. Then I'll repeat the first position to check whether conditions changed during the test. I want to see what placement does at this location before changing the hardware.

**Film:** Show the fixed node and mark both receiving positions. Use A–B–A order with five deliberately spaced messages per round. Log unique messages sent and received, antenna orientation, settings, and available RF readings. Allow each exchange to settle. Record the result line only after counting.

**Result pickup:** “At A, [received] of [sent] arrived. At B, [received] of [sent] arrived. Back at A, [received] of [sent] arrived.” Add what that small test actually suggests, including no clear difference if that is the result.

**End frame:** A small results table containing the actual counts.

**Accuracy note:** Five messages per round make a demonstration, not a reliable coverage estimate. Keep the operator's body position and antenna orientation consistent. If relays are involved, say so; you cannot attribute end-to-end improvement solely to one direct link. An unreceived packet has no receiver RSSI or SNR to average.

Technical context: [Meshtastic's site planner](https://site.meshtastic.org/) models placement, terrain, antenna height, and link margin. The filmed result comes from your test, not the model.

## 07 · What a slower radio setting costs

**Say:**

> A small message can still spend a long time on the radio channel. One setting behind that is spreading factor. Keep bandwidth fixed, and increasing the spreading factor lengthens each symbol. That can help a receiver recover a weaker signal, but it also costs airtime. Here, the same payload is shown with two different settings. The longer transmission occupies the shared channel for longer, and a relay has to transmit it again. When I compare settings, I look at whether messages arrive and how much airtime they use.

**Film:** Use two clearly labelled calculated examples with identical payload length, bandwidth, coding rate, preamble, header mode, and CRC setting. Change only spreading factor. If exact packet airtimes have not been calculated and checked, show symbolic bars labelled `ILLUSTRATION`, with no invented timing values.

**Optional technical insert:** At 125 kHz bandwidth, symbol duration is `2^SF / bandwidth`: SF7 is 1.024 ms and SF10 is 8.192 ms. Label these as **symbol duration**, not total packet duration. Packet duration also depends on framing and the number of payload symbols.

**End frame:** The two settings and the measured or calculated airtime, with its origin labelled.

Technical basis: [Semtech's modem-parameter FAQ](https://www.semtech.com/design-support/faq) and the project's [airtime implementation](../../firmware/src/core/lora_airtime.cpp). Do not imply a specific range gain without a range test.

## 08 · Inside a LoRa packet with Lilyshark

**Say:**

> This is the part of Lilyshark I want to show you: opening one packet and seeing what the receiver learned. Here's the header, here are the radio measurements, and these are the raw bytes. For Meshtastic, the outer header can expose things like sender, destination, and hop information even when the message content is protected. Reading that content depends on the encryption and the keys available. The default channel has a publicly known key; a private channel with an unknown key stays opaque. I can still inspect the packet's structure and reception measurements.

**Film:** Select a packet from your own test devices. Move between header, RF, and raw views, pausing for readability. If fresh capture is unavailable, use Lilyshark's existing sample with a persistent `SAMPLE DATA` label and say “I'm using a sample capture to show the inspector.” Record this as a replacement opening, not a tiny caption contradicting a live claim.

**End frame:** The packet detail with a small `lilyshark.com` label.

**Accuracy note:** Source and destination fields are protocol identifiers, not verified human identities. This explanation concerns channel traffic; modern Meshtastic direct messages use a separate public-key mechanism. Lilyshark does not break encryption. Show only test messages, aliases, and locations suitable for publication.

**Optional later insert:** Demonstrate saving and reopening a real capture. The README marks microSD writes as untested on hardware, so check that path before filming it as working. Native `.lscap` can retain synthetic provenance; LoRaTap PCAP intentionally skips synthetic frames and has bandwidth-representation limits. Do not turn a sample into apparent over-air PCAP evidence.

Technical basis: [Lilyshark protocol coverage](../../README.md#protocol-coverage), [capture formats](../../README.md#capture-files-and-screenshots), and [Meshtastic encryption](https://meshtastic.org/docs/overview/encryption/).

## 09 · What a spectrum scan tells you

**Say:**

> These two views answer different questions. A spectrum scan shows how received energy is distributed across the frequencies being sampled. A packet view shows frames the radio received with a particular configuration. A bright spot in a scan doesn't identify a sender or tell me what a message says. In Lilyshark, both views share the T-Deck's single radio, so scanning pauses packet reception. The firmware then attempts to restore the receive profile. That scan path is still experimental, and checking that reception comes back is part of testing it.

**Film:** Put a labelled sweep and a packet inspector side by side. Explain one visible feature in each. Use `SIMULATION` for generated sweeps. If filming real hardware, show packet reception before the scan, the scan state, and the actual restoration outcome afterward.

**End frame:** Either the actual return to reception or the accurately labelled simulation view.

**Accuracy note:** The current README says physical scan recovery is unverified. A code path or simulated animation does not establish that it worked on the device. A frequency sweep samples over time; it does not capture every frequency simultaneously. Do not call scan energy “all the Meshtastic messages nearby.”

Technical basis: [Lilyshark radio capture and spectrum scanning](../../README.md#radio-capture-and-spectrum-scanning) and [radio service implementation](../../firmware/src/device/radio_service.cpp).

## 10 · The bug that made my radio stop hearing

**Say:**

> I had a bug where the radio said it was receiving, but no packets reached the app. Sending a packet cleared the DIO1 interrupt handler, which tells the firmware when the radio has something ready. After transmitting, I restarted receive mode without reconnecting that handler. The device sends an announcement during boot, so it could stop reporting packets almost immediately. The fix reconnects the handler before receive starts. The regression test sends first, triggers a receive interrupt, and checks that a packet reaches the capture code. That checks the behavior I had missed.

**Film:** Start holding the device. Show `transmit()` clearing the handler, then `resumeReceive()` reattaching it before `startReceive()`. Finish on the existing regression test, with only the relevant lines large enough to read. A simple diagram can show `transmit → restore handler → receive → capture`.

**End frame:** The fixed two-line sequence or a newly recorded successful packet reception.

**Accuracy note:** This story is documented in the repo, and the current source contains both the fix and the test. No test was executed while preparing this recording pack. The regression uses a fake radio on the host; label that if showing test output. Do not fabricate an old broken-device recording or present a host test as new hardware validation.

Technical basis: [field notes](../../docs/guide/field-demo.md#the-radio-was-deaf), [`resumeReceive()`](../../firmware/src/device/radio_service.cpp), and [`testTransmitLeavesReceiverAbleToDeliverPackets()`](../../firmware/test/radio_service_integration/test_radio_service_integration.cpp).

## Research and scope

The previous session's record and the local edit README document word-level time compression and roughly 220 words per minute in the second summary. Those records explain the old edit settings; this planning pass did not perform a listening assessment.

Lilyshark was inspected at commit `4312a59`. The README, field notes, capture boundaries, radio service, and receive regression test informed these scripts. Some older demo copy makes broader claims than the current status section supports; it is not the claims source for this series. Official Meshtastic and Semtech references were checked on 6 October 2026. Recheck software-dependent details against the firmware used for the shoot.

No posting, hardware flashing, new recording, or external messaging is part of this preparation. The remaining work is to confirm available devices, record the pilot, and review its natural audio and chosen face shots before repeating the format.
