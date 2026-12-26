# Captures and screenshots

Put a writable microSD card in before you turn the deck on. Lilyshark creates a
`lilyshark` folder on it and starts new capture files by itself.

| File | Name | What it is |
| --- | --- | --- |
| Lilyshark capture | `capture-####.lscap` | Every frame, with every radio measurement. Works for every radio setting. [Format](../reference/lilyshark-capture-format.md) |
| PCAP | `capture-####.pcap` | The same frames for Wireshark and similar tools, as LoRaTap (DLT 270). |
| Screenshot | `screenshot-####.bmp` | The 320x240 screen, exactly as drawn, when you press `S`. |

Open a `.lscap` in the [web analyzer](https://lilyshark.com), or read it on a
computer with the script below. The deck keeps the newest 64 frames on screen;
the files keep everything.

## What a PCAP cannot hold

- **Narrow channels.** LoRaTap has no exact way to write a 62.5 kHz bandwidth,
  which one of the MeshCore presets uses. The `.lscap` keeps recording, and
  Events says that the PCAP stopped.
- **Simulated frames.** Frames made by simulate mode are marked as such in a
  `.lscap` and left out of the PCAP, so generated traffic can't be mistaken for
  something heard on the air.
- **The date.** The deck has no clock it can trust, so times count from when it
  was turned on. Wireshark may show a date in 1970; use its relative time column.

## If the card has a problem

The deck writes to the card every five seconds. If a write comes up short, it
closes that file and shows a storage error rather than carrying on with a damaged
one. Fix the card, then retry from **Settings, Capture**, which starts new files.
If you took the card out and put it back, restart the deck.

Taking a screenshot uses the same wiring as the card, so frames that arrive while
it is being written can be missed. Events shows how long the gap was.

## Reading a capture on a computer

```sh
python3 scripts/lscap.py validate capture-0001.lscap
python3 scripts/lscap.py dump capture-0001.lscap
python3 scripts/lscap.py dump --pretty capture-0001.lscap
```

`validate` checks the file. `dump` prints the header and then one JSON object a
line, which suits `jq`. `--pretty` prints a single indented document instead. It
needs Python 3 and nothing else.

Files written before format version 1.1 can't say whether a frame was simulated.
In those, the missing mark does not prove a frame came off the air.
