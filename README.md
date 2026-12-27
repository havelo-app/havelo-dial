# havelo-dial

A Home Assistant dial for the Elecrow CrowPanel 1.28" rotary display, written from scratch. It controls lights, shades, thermostats, speakers, fans and scenes.

The simulator can connect to a real Home Assistant, find every room and device by itself, and control them. The firmware for the dial runs on a virtual ESP32-S3, and its first tests on a real dial have started.

## Try it

```sh
cmake -S . -B build/sim -G Ninja && cmake --build build/sim
./build/sim/havelo-dial
```

It needs CMake, Ninja and SDL2. It opens `my-home/home.json` if you have one, otherwise a made-up home. Nothing in it reaches real devices.

| On the dial | In the window |
| --- | --- |
| Turn | Scroll, the arrow keys, or drag the outer ring |
| Press | Space, or click the outer ring |
| Hold | Hold Space, or hold the mouse on the screen |
| Tap and swipe | Click and drag on the screen |

## Connect it to Home Assistant

Make a private file such as `my-home/dial.yaml`. `esphome/simulator.yaml` shows how. There are two ways:

- **List no devices**, and the dial asks Home Assistant for every room and device.
- **List some devices**, and it can only control those.

```sh
python3 -m venv .venv && .venv/bin/pip install esphome
ESPHOME_PREFDIR=my-home/prefs .venv/bin/esphome run my-home/dial.yaml
```

Then add an ESPHome device in Home Assistant with this computer's address and port 6053, and turn on "Allow the device to perform Home Assistant actions" in its options.

The dial looks for new, moved and renamed devices about every two minutes, and changes its rooms once nobody has touched it for 20 seconds. To choose what it shows, make these labels in Home Assistant and put them on devices or entities:

| Label | What it does |
| --- | --- |
| Dial favorite | Shows it in Favorites, above the rooms, even if the dial would normally leave it out |
| Dial hidden | Leaves it off the dial |

The clock shows the weather if Home Assistant has it. With several sources it takes the first that works, unless one has the label "Dial favorite". The time zone comes from Home Assistant 2026.3 or newer.

Rooms are in alphabetical order. Entities hidden in Home Assistant stay hidden here too. Some other things are left out unless they are favorites: groups, light strip segments, garage doors and gates, camera and doorbell speakers, and players that are offline, have no room or have no volume control. `core/arrange.cpp` has all the rules.

## The firmware

```sh
.venv/bin/esphome compile esphome/dial.yaml
python3 site/firmware.py esphome/.esphome/build/havelo-dial   # puts it next to the install page
```

One firmware fits every home. Wi-Fi comes from the install page over USB, or from the dial's own "Havelo dial" network. Everything else comes from Home Assistant.

On its page in Home Assistant, the dial has its settings, plus:

| Entity | What it does |
| --- | --- |
| Firmware | Shows a new version and installs it |
| In use | On from the first touch until the dial rests, or for a minute if it never rests |
| Restart | Restarts the dial |
| Wi-Fi signal | Turned off until someone enables it |

The dial looks for new versions every six hours, in `firmware/firmware.json` at the address after `updates` in `esphome/dial.yaml`. That address is built into every dial, so it has to be right before the first release. For a new version, raise `version` in the same file, build, and put `site/` online.

## The install page

`site/` is a static page for GitHub Pages. It installs the firmware over USB from Chrome or Edge, sets up Wi-Fi and leads to Home Assistant. It loads nothing from other websites. The dials on it are the real dial code, compiled for the browser.

```sh
sh site/build.sh                                    # after a change in core/; needs Zig or "pip install ziglang"
python3 -m http.server -d site 8300 --bind 127.0.0.1   # then open http://127.0.0.1:8300
```

Add `?preview` to the address to go through the steps without a dial.

Installing over USB again writes only the firmware, so Wi-Fi and settings stay. A first install also clears the place where settings go. `site/firmware/` and `site/dial.wasm` are built files and stay out of git.

## Use your own device list

```sh
node design/home.mjs devices.json my-home/home.json
```

`my-home/` stays out of git, because it holds the names of your rooms and devices.

## What's where

- `core/`: the dial itself in C++. It draws, reacts and decides what to send, and knows nothing about the Mac or the ESP32.
- `esphome/`: the connection to Home Assistant, as an ESPHome component.
- `site/`: the install page.
- `sim/`: the window, and a pretend house that answers like Home Assistant.
- `design/`: the interactive design, in JavaScript. The simulator is checked against it.
- `tests/`: every page of a home, plus slow answers, silent devices and lost Wi-Fi.
- `tools/`: turns the font and icons into `core/assets.gen.cpp`, and compares pictures.

## Test it

```sh
./build/sim/dial-test design/homes/demo.json
./build/sim/dial-test --mash 30 design/homes/demo.json    # random gestures for 30 seconds
./build/sim/arrange-test                                  # how a list of devices becomes rooms
python3 tests/connection_test.py URL TOKEN_FILE PROGRAM PORT lights  # and "others" and "heat"; needs a throwaway Home Assistant with the demo integration
.venv/bin/python tests/whole_home_test.py URL TOKEN_FILE PROGRAM PORT  # the same, for a dial that finds its devices itself
node design/homes.test.mjs design/homes/demo.json
sh tools/chip/install.sh fresh                             # and "update": installs on a virtual ESP32-S3 through the page
python3 tests/chip_test.py URL TOKEN_FILE CONTAINER PORT   # the firmware of tools/chip/dial.yaml on a virtual ESP32-S3
python3 tests/update_test.py URL TOKEN_FILE CONTAINER PORT NEW_FIRMWARE SERVER   # the same, installing a new version from Home Assistant
```

The virtual chip sometimes crashes by itself right after an update. If the log ends with "corrupted double-linked list" or Docker says exit 139, run the test again.

Fonts and icons: Roboto and Roboto Flex (OFL, see `assets/RobotoFlex-OFL.txt` and `site/fonts/`), Material Design Icons (Apache 2.0) and Lucide (ISC). The install page uses esptool-js and the Improv Wi-Fi SDK (Apache 2.0, see `site/vendor/`). The firmware contains ESPHome, whose C++ code is GPLv3, so anyone who gets the firmware must be able to get its source too.
