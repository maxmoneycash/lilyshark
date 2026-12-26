#!/usr/bin/env python3
"""Print the compiler flags the desktop simulator needs on this machine.

platformio.ini runs this. SDL2 knows its own flags, except for one: which Mac
processor it was built for. The simulator has to match it.
"""

import platform
import subprocess
import sys


def output(*command):
    return subprocess.run(command, check=True, capture_output=True, text=True).stdout.strip()


def flags(system=None, run=output):
    found = run("sdl2-config", "--cflags").split() + run("sdl2-config", "--libs").split()
    if (system or platform.system()) == "Darwin":
        built_for = run("lipo", "-archs", run("sdl2-config", "--prefix") + "/lib/libSDL2.dylib").split()
        if "x86_64" in built_for:
            found += ["-arch", "x86_64"]
        else:
            # The render test compares exact pixels. Fused multiply-add rounds
            # differently from the machines the expected ones came from.
            found += ["-arch", built_for[0], "-ffp-contract=off"]
    return found


if __name__ == "__main__":
    try:
        print(" ".join(flags()))
    except FileNotFoundError as error:
        sys.exit(f"{error.filename} not found. The simulator needs SDL2: "
                 "brew install sdl2, or apt install libsdl2-dev")
