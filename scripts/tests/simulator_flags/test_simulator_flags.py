import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "firmware"))
import simulator_flags  # noqa: E402


def machine(archs):
    answers = {
        ("sdl2-config", "--cflags"): "-I/sdl/include/SDL2 -D_REENTRANT",
        ("sdl2-config", "--libs"): "-L/sdl/lib -lSDL2",
        ("sdl2-config", "--prefix"): "/sdl",
        ("lipo", "-archs", "/sdl/lib/libSDL2.dylib"): archs,
    }
    return lambda *command: answers[command]


SDL = ["-I/sdl/include/SDL2", "-D_REENTRANT", "-L/sdl/lib", "-lSDL2"]


class SimulatorFlagsTest(unittest.TestCase):
    """The simulator is built for whatever SDL2 on this machine was built for."""

    def test_linux_takes_sdl2s_own_flags(self):
        self.assertEqual(simulator_flags.flags("Linux", machine("")), SDL)

    def test_a_mac_with_intel_sdl2_builds_for_intel(self):
        for archs in ("x86_64", "x86_64 arm64"):
            self.assertEqual(simulator_flags.flags("Darwin", machine(archs)), SDL + ["-arch", "x86_64"])

    def test_a_mac_with_only_apple_silicon_sdl2_builds_for_that(self):
        self.assertEqual(
            simulator_flags.flags("Darwin", machine("arm64")),
            SDL + ["-arch", "arm64", "-ffp-contract=off"],
        )


if __name__ == "__main__":
    unittest.main()
