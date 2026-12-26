# Scripts

Run these from anywhere. Those at the top level are for people; the folders hold
what the tests and builds call.

## Build and test

| Script | What it does |
| --- | --- |
| `run_simulator.sh` | Build the desktop simulator and open it |
| `test_all.sh` | Run every test. Add `--host-only` to skip the firmware builds. |
| `build_release.sh` | Build the firmware images into `dist/` |
| `verify_reproducible_release.sh` | Build twice and check that the files are identical |
| `build_ios.sh` | Build the app for the iOS simulator |
| `install_iphone.sh` | Build it for a real iPhone and install it |
| `add_ios_source.py` | Add a Swift file to the Xcode project, which does not pick up new files by itself |

## With a T-Deck plugged in

| Script | What it does |
| --- | --- |
| `preflight_tdeck.sh` | Check everything that can be checked before flashing. Writes nothing. |
| `flash_tdeck.sh` | Flash a verified image to the port you name |
| `smoke_tdeck.py` | Watch one start-up and check that each part came up |
| `listen_tdeck.py` | Report who the deck is and what it can hear |

## Working with captures

| Script | What it does |
| --- | --- |
| `lscap.py` | Check a capture, or print it as JSON |
| `shelby_pointer.py` | Make, read, find and verify Shelby pointers |

## Folders

| Folder | What is in it |
| --- | --- |
| `checks/` | Things no compiler checks, such as the same Bluetooth ids in C++, TypeScript and Swift |
| `generate/` | Anything committed that a script made: fonts, icons, screenshots, diagrams, the website's copy of the docs |
| `maps/` | Map tiles, for the firmware or for a microSD card |
| `receipts/` | The Field Receipts scoring tools |
| `simulator/` | Recording the interface, long runs, and refreshing the expected pixels |
| `tests/` | Tests for the scripts themselves |
