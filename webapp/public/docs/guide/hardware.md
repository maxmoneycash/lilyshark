# Lilyshark on real hardware

## What you need

- A LILYGO T-Deck or T-Deck Plus. It has the ESP32-S3, the SX1262 LoRa radio, a
  320x240 colour screen, a keyboard, a trackball and a touchscreen.
- An antenna for the frequencies you will listen on. Don't transmit without one;
  it can damage the radio.
- A microSD card, if you want capture files or screenshots.
- A GPS receiver, if you want the map to know where you are. The Plus has one
  built in.
- A USB data cable for flashing.

The decoders, capture formats and analyzer code don't depend on the T-Deck's
screen or keyboard, so another LoRa device could use them.

## Photos

Every simulator screenshot in these docs is pixel-locked to the firmware, but
a locked render is still a promise. These photos are the promise kept: a
LILYGO T-Deck Plus running Lilyshark `v0.1.0-alpha.7`, flashed from the
merged factory image on 2026-08-15, first field session that same night.

![The first-run tour on the T-Deck, with the Lilyshark web analyzer open on the laptop behind it](../media/photos/tdeck-onboarding-night.jpg)

The guided first run, mid-tour. The device explains its four diagnostic
groups — packets, radio, network, capture — before any configuration is
asked for. Behind it, the web analyzer's intro page is cycling the same
firmware screens the device renders.

![The About screen: wordmark, firmware version, protocol list, license](../media/photos/tdeck-about-night.jpg)

The About screen on hardware: `v0.1.0-alpha.7`, the three supported protocol
families, GPL-3.0, and the repository address. What the simulator renders is
what the panel shows — same layout engine, same fonts, same 320×240.

![The Traffic screen streaming frames, battery and GPS status in the top bar](../media/photos/tdeck-traffic-live-night.jpg)

The Traffic screen streaming in **simulate mode** — the deterministic
synthetic channel the firmware generates on-device for bench work and
demonstrations (always labeled, always logged as an event; see the
[quickstart](quickstart.md)). Battery, GPS state, and capture status ride in
the top bar; RSSI develops per-row exactly as it does for received frames,
because synthetic traffic enters through the same ingest path the SX1262
uses.
