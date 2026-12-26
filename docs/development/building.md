# Building and testing

Every tool version is pinned. Install [`uv`](https://docs.astral.sh/uv/) and it
fetches the right PlatformIO and esptool for you, without touching anything else
on your computer.

```sh
brew install uv sdl2                    # macOS
sudo apt install libsdl2-dev            # Linux, plus uv
```

SDL2 is only for the simulator.

## Run the simulator

The firmware's real interface in a window, on a simulated radio. No T-Deck needed.

```sh
./scripts/run_simulator.sh
./scripts/run_simulator.sh --screen spectrum
```

The arrow keys are the trackball, Enter is its button, and a click is a tap.
Everything else is as on [the deck](../guide/using-the-deck.md). The traffic is
generated and is the same on every run.

[Recording the interface](recording-ui.md) covers the scripted tour.

## Run the tests

```sh
./scripts/test_all.sh --host-only       # every test that needs no firmware build
./scripts/test_all.sh                   # those, the simulator, and the T-Deck firmware
```

The full run is what CI does on every push. To work on one part:

```sh
firmware/test/host_tests.sh identity_watch lxmf             # C++ tests, by name
python3 -m unittest discover -s scripts/tests/lscap_reader  # one Python suite
cd webapp && npm test                                      # the web app
```

The C++ tests run with address and undefined-behaviour checking on, and warnings
are errors. [What is tested how](status.md#how-each-part-is-tested).

If you change what a screen looks like, the render test fails on purpose. Look at
the new screen, then record it as the expected one:

```sh
./scripts/run_simulator.sh --render-test
python3 scripts/simulator/regen_golden_hashes.py
```

## Build the firmware

```sh
./scripts/build_release.sh
```

| File in `dist/` | What it is |
| --- | --- |
| `lilyshark-tdeck.factory.bin` | The complete image, for address `0x0` |
| `lilyshark-tdeck.bin` | The application alone, for address `0x10000` |
| `lilyshark-tdeck.elf` | Symbols for debugging. Don't flash it. |
| `SHA256SUMS` | Checksums of the three |

Then [flash it](../guide/flashing.md).

To run PlatformIO yourself, point it at the `firmware` folder:

```sh
uvx --with pip==25.2 --with intelhex==2.3.0 --from platformio==6.1.19 \
  platformio run -d firmware -e t-deck
```

### The same bytes every time

A release build takes its date from the Git commit, so building the same commit
twice on the same computer gives identical files. This checks it:

```sh
./scripts/verify_reproducible_release.sh
```

Another operating system can put different tool paths in the image. Published
releases come from GitHub Actions on `ubuntu-24.04`, so compare with those
downloads when the checksum matters.

### Pinned dependencies

The display library is TFT_eSPI 2.5.43 plus the upstream one-line fix for the
ESP32-S3's second SPI bus, pinned at
[`880ec0e`](https://github.com/maxmoneycash/TFT_eSPI/commit/880ec0e4657c0de56d28cc250bdbbe863386021e).
The build stops if that register address is ever wrong again.

## Build the apps

The web app is in [`webapp/`](../../webapp/README.md). The iOS, macOS and watchOS
app is in [`ios/`](../../ios/README.md) and builds with `./scripts/build_ios.sh`.
