# Contributing

## Where things are

| Folder | What is in it |
| --- | --- |
| [`firmware/`](firmware/README.md) | The T-Deck firmware, the desktop simulator, and their C++ tests |
| [`webapp/`](webapp/README.md) | The web analyzer: Vite, React and TypeScript |
| [`ios/`](ios/README.md) | The iOS, macOS and watchOS app |
| [`scripts/`](scripts/README.md) | Tools for people at the top, tools for the build in folders, and the Python tests |
| [`docs/`](docs/README.md) | Guides, protocol and format references, security notes |
| [`samples/`](samples/README.md) | Demo captures, the same bytes every time |
| [`research/`](research/README.md) | The network models and their results |
| [`contracts/`](contracts/) | The Move contracts |
| [`design/`](design/README.md) | Logo, early screen studies, and an interface lab |
| [`video/`](video/tdeck-anatomy/README.md) | The films and the series |

## Ground rules

- **Everything testable runs on the host.** Decoders, the capture runtime,
  writers, and tooling are plain C++17 / Python 3 with no Arduino
  dependency. If a change cannot be tested on the host, that is a design
  smell, not a test gap.
- **Firmware style: no allocation, no exceptions, `noexcept` boundaries.**
  Buffers are fixed-size; results are enums. The target is a $50 handheld
  running for days.
- **C++ tests run under ASan/UBSan.** `scripts/test_all.sh` builds them with
  `-fsanitize=address,undefined`; keep them clean.
- **Wire formats are pinned by golden vectors.** `.lscap` and the `SHLB`
  pointer are shared across C++, TypeScript, and Python. The byte-exact
  vectors live in the format docs (`docs/`) and are asserted by every
  implementation. Changing a format means changing the spec, the vector,
  and all implementations in the same change.
- **Tests are found by folder.** A C++ test is a folder in `firmware/test/` and an
  entry in `firmware/test/host_tests.sh`. A Python test is
  `scripts/tests/<name>/test_*.py`, and needs no registering.
- **Keep app controls consistent.** Native actions use the shared mesh button
  styles; web actions use the shared button classes. Check 44-point native and
  44-pixel mobile web targets, narrow layouts, and larger text. Labels and
  readings should stack before they squeeze into narrow columns.
- **Use symbols for interface icons.** Authored web and iOS copy contains no
  emoji decorations. Use SF Symbols or SVG icons, preserving user message text
  and legacy payload compatibility. Missing readings say what is unknown;
  never substitute a plausible zero or position.

## Everyday commands

```sh
./scripts/run_simulator.sh               # the deck's interface, in a window
./scripts/test_all.sh --host-only        # every test that needs no firmware build
./scripts/test_all.sh                    # those, the simulator and the firmware
cd webapp && npm test && npm run build   # the web app
```

[Building and testing](docs/development/building.md) has the setup. The icon
checks also need Pillow and `rsvg-convert`: `python3-pil librsvg2-bin` on Ubuntu,
or `librsvg` from Homebrew on a Mac. On a Mac with Xcode, the host tests build the
macOS app too.

## Pull requests

- Keep changes scoped: a bug fix is not a cleanup pass.
- Match the surrounding code's conventions rather than importing new ones.
- Update the page that describes what you changed: keys and screens in
  `docs/guide/using-the-deck.md`, formats in `docs/reference/`, workflow here.
- If you touch a wire format, say so in the PR description and point at the
  updated golden vector.
- CI runs `scripts/test_all.sh` on every push; it must be green.
