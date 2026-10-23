# Recording the first batch

Use this beside [the scripts](series-plan.md). Working format: short on-camera opening, natural voice, then close-ups or screen footage. Default delivery format is vertical 9:16 for short social posts; change that if the intended destination calls for landscape.

## Start with one pilot

Choose **01** if two working radios are ready. Choose **08** if only a computer or one device is available; the built-in sample is a valid teaching aid when labelled. Save **10** as the next desk episode because the technical story is already documented.

Record a 15-second test first. Play it back at normal speed. Check the microphone, background noise, light, framing, and whether the device screen can be read. Make changes here before recording a full explanation.

Use the camera and microphone already available. Put the mic close enough to capture a clear voice, out of clothing rub and wind. Keep the camera at eye level, use a soft window or shaded light near the camera, and leave space for the device. Avoid an ultra-wide close-up. If the camera supports it, record at 4K/30 fps so the edit can crop gently. A clean 1080p recording is also usable.

## Record each explanation

1. Read the episode once and reduce it to a few cue words. Explain it as if answering a technically curious friend.
2. Record one complete take at your natural pace. Pause when you need to think. An interviewer can use the prompts below and stay off camera.
3. Record a second take only where it helps, then pick up any inaccurate or unclear sentence as a whole sentence.
4. Record the demonstration separately. Capture a readable starting state, the action, and the result, with several seconds of still footage on either side.
5. Record the result sentence after observing the outcome. Keep failures if they teach the intended point.
6. Record ten seconds of the room or outdoor background sound with nobody speaking.

Use separate close-ups for the face and the device when focus or exposure cannot suit both. Screen recordings should concentrate on one panel. Zoom the UI before recording, and move the cursor slowly enough that viewers can follow it.

## Interview prompts

| Episode | Ask Max |
| --- | --- |
| 01 | “Show me a message going from one radio to the other. What connection is carrying it?” |
| 02 | “Which part is the hardware, which part is LoRa, and what does the network software add?” |
| 03 | “What happens when those two nodes can't hear each other directly?” |
| 04 | “They're beside each other. What would you check when a message doesn't arrive?” |
| 05 | “Point to these two readings. What does each tell you?” |
| 06 | “What will you keep fixed while testing a different position?” |
| 07 | “What does a slower radio setting cost the network?” |
| 08 | “Open a packet and walk me through what you can learn from it.” |
| 09 | “How is this scan different from the packet list?” |
| 10 | “Tell me about the receive bug, then show me the exact fix.” |

## Capture list by setup

| Setup | Episodes | Footage to collect |
| --- | --- | --- |
| Quiet desk, device and computer | 02, 04, 05, 07, 08, 09, 10 | Profile picker; readable packet fields; raw bytes; labelled sample; spectrum illustration; two relevant source lines; regression test source |
| Two radios with a controlled connection | 01, 04 | Actual firmware/settings; unique test message; receiver result; one-setting mismatch and restoration |
| Outdoor placement comparison | 06 | Fixed sender; marked A/B positions; A–B–A observations; actual counts and readings |
| Tabletop diagram, optional third radio | 03 | A/B/C diagram; only claim a hardware relay if the route is demonstrated |

Record the pilot before collecting everything in this table. Once its presentation works, batch similar shots to save setup time.

## Keep a short test log

For each real demonstration, record: date, device models, firmware versions, radio profile/settings, channel alias, whether internet gateways and relays are involved, message identifier, result, and any measurements used in the edit. Never put channel keys in the public log or captions.

For the placement episode, use this sheet without filling in numbers until the test:

| Round | Position | Unique messages sent | Unique messages received | Available RSSI/SNR observations | Notes |
| --- | --- | --- | --- | --- | --- |
| 1 | A | | | | |
| 2 | B | | | | |
| 3 | A again | | | | |

Keep a constant message length and allow transmissions to finish between attempts. Record missing messages as missing; do not enter invented RF readings for them.

## Hand footage to the edit

Use folders such as `01-offline-message/originals`, `01-offline-message/audio`, `01-offline-message/screens`, and `01-offline-message/exports`. Preserve original recordings. Use neutral filenames without a surname.

Include a note identifying the preferred take, any face shots to exclude, the observed result, and whether each screen recording is live, recorded, sample, or simulation. The editor should be able to match every claimed result to its source footage.

For the pilot, review a clean dialogue cut before music and graphics. Then review the finished captions, demonstration, opening face shot, end frame, and thumbnail. Follow [the editing preferences](editing-preferences.md) throughout.
