# Firmware

What runs on the T-Deck, and the desktop simulator that runs the same screens on a
simulated radio. This folder is a complete PlatformIO project.

```sh
./scripts/run_simulator.sh        # from the repository root
./scripts/build_release.sh        # firmware images, in dist/
```

[Building and testing](../docs/development/building.md) ·
[Flashing a T-Deck](../docs/guide/flashing.md) ·
[How the system fits together](../docs/reference/architecture.md)

## Where things are

| Path | What is in it |
| --- | --- |
| `src/app/` | The app: everything you see on the deck, and what drives it |
| `src/core/` | Decoders, radio profiles, WATCH, settings and statistics |
| `src/device/` | The T-Deck's hardware: radio, touch, card, speaker, Bluetooth |
| `src/export/` | Writing `.lscap` and PCAP files |
| `src/crypto/` | AES, SHA-256, Curve25519 and Ed25519 |
| `src/shelby/` | The Shelby pointer |
| `src/simulator/` | The simulated radio traffic |
| `src/ui/` | The app's navigation rules and packet labels |
| `include/lilyshark/` | The headers for all of those, in matching folders |
| `src/fonts/`, `src/assets/` | Fonts and pictures turned into C by a script |
| `assets/` | What those were made from, and the map tiles |
| `boards/` | The T-Deck board definition |
| `test/` | The C++ tests, one folder each |

Only `src/app/` and `src/device/` know about the T-Deck. The rest is plain C++17
that builds and is tested on any computer.

## The app

`src/app/app.cpp` lists every part of the app in order, and is the only file there
that is compiled on its own.

| Part | What is in it |
| --- | --- |
| `state.h`, `layout.h`, `drawing.h` | What the deck is doing, where things sit on the screen, and the pieces screens are drawn from |
| `screens/` | One file for each analyzer screen |
| `shell/` | First run, Home, Settings and channel keys |
| `chat/` | Conversations, the chat log and the chat screen |
| `map/` | Positions, tiles and drawing the map |
| `input/` | What keys and taps do |
| `device/` | Radio, storage, USB and Bluetooth. Compiled only for the deck. |
| `simulator/` | The desktop window, and the tests that drive it |

To add a screen, write `screens/yours.h`, add it to `app.cpp`, give it a name in
`enum class Screen` in `state.h`, and draw it from `current_screen.h`. The render
test then fails until its pixels are
[recorded as expected](../docs/development/building.md#run-the-tests).

## House rules

No allocation once the deck is running and no exceptions. Buffers have a fixed
size, and functions report failure by what they return.
