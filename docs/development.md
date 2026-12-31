# Development

Run these from the main folder.

## Simulator

```sh
cmake -S . -B build/sim -G Ninja && cmake --build build/sim
./build/sim/havelo-dial
```

It needs CMake, Ninja and SDL2. It opens `my-home/home.json` if there is one, otherwise a made-up home. It doesn't reach real devices.

| On the dial | In the window |
| --- | --- |
| Turn | Scroll, the arrow keys, or drag the outer ring |
| Press | Space, or click the outer ring |
| Hold | Hold Space, or hold the mouse on the screen |
| Tap and swipe | Click and drag on the screen |

## Simulator with a real Home Assistant

Make a private file such as `my-home/dial.yaml`. `esphome/simulator.yaml` shows how. There are two ways:

- **List no devices**, and the dial asks Home Assistant for every room and device.
- **List some devices**, and it can only control those.

```sh
python3 -m venv .venv && .venv/bin/pip install esphome
ESPHOME_PREFDIR=my-home/prefs .venv/bin/esphome run my-home/dial.yaml
```

Then add an ESPHome device in Home Assistant with this computer's address and port 6053, and turn on "Allow the device to perform Home Assistant actions" in its options.

`core/arrange.cpp` has the rules for rooms, names and what is left out. The dial asks for the list of devices about every two minutes, and changes its rooms once nobody has touched it for 20 seconds.

## The firmware

```sh
.venv/bin/esphome compile esphome/dial.yaml        # 1.28"
.venv/bin/esphome compile esphome/dial-2.1.yaml    # 2.1"
python3 site/firmware.py esphome/.esphome/build/havelo-dial            # puts them next to the install page
python3 site/firmware.py esphome/.esphome/build/havelo-dial-2.1 2.1
```

One firmware fits every home. Wi-Fi comes from the install page over USB, or from the dial's own "Havelo dial" network. Everything else comes from Home Assistant.

The dial looks for new versions every six hours, in `firmware/firmware.json` at the address after `updates` in `esphome/dial.yaml`. That address is built into every dial. For a new version, raise `version` in the same file, add its section to `CHANGELOG.md` and push to `main`. `.github/workflows/page.yml` tests and builds everything, puts the page online and makes a GitHub release with the firmware and that section.

The time zone comes from Home Assistant 2026.3 or newer.

`esphome/dial-measure.yaml` and `esphome/dial-2.1-measure.yaml` play the animations with made-up devices and write their speed to the log.

## The install page

`site/` is a static page for GitHub Pages. It installs the firmware over USB from Chrome or Edge, sets up Wi-Fi and leads to Home Assistant. It loads nothing from other websites. The dials on it are the real dial code, compiled for the browser.

```sh
sh site/build.sh                                    # after a change in core/; needs Zig or "pip install ziglang"
python3 -m http.server -d site 8300 --bind 127.0.0.1   # then open http://127.0.0.1:8300
```

Add `?preview` to the address to go through the steps without a dial.

Installing over USB again writes only the firmware, so Wi-Fi and settings stay. A first install also clears the place where settings go. `site/firmware/` and `site/dial.wasm` are built files and stay out of git.

## Pictures

```sh
npm install --no-save playwright-core
node tools/pictures/make.mjs       # makes docs/images from tools/pictures/dials.txt; needs SDL2 and Chrome
```

## Use your own device list

```sh
node design/home.mjs devices.json my-home/home.json
```

`my-home/` stays out of git, because it holds the names of your rooms and devices.

## Folders

- `core/`: the dial itself in C++. It draws, reacts and decides what to send, and knows nothing about the Mac or the ESP32.
- `esphome/`: the connection to Home Assistant, as an ESPHome component.
- `site/`: the install page.
- `sim/`: the window, and a pretend house that answers like Home Assistant.
- `design/`: the interactive design, in JavaScript. The simulator is checked against it.
- `tests/`: every page of a home, plus slow answers, silent devices and lost Wi-Fi.
- `tools/`: turns the font and icons into `core/assets.gen.cpp`, makes the pictures in the README, and compares pictures.

## Test it

```sh
./build/sim/dial-test design/homes/demo.json
./build/sim/dial-test --mash 30 design/homes/demo.json    # random gestures for 30 seconds
./build/sim/arrange-test                                  # how a list of devices becomes rooms
python3 tests/connection_test.py URL TOKEN_FILE PROGRAM PORT lights  # and "others" and "heat"; needs a throwaway Home Assistant with the demo integration
.venv/bin/python tests/whole_home_test.py URL TOKEN_FILE PROGRAM PORT  # the same, for a dial that finds its devices itself
.venv/bin/python tests/favorites_test.py URL TOKEN_FILE PROGRAM PORT   # the same dial's own Favorites
.venv/bin/python tests/colors_test.py URL TOKEN_FILE PROGRAM PORT      # and its colors
node design/homes.test.mjs design/homes/demo.json
sh tools/chip/install.sh fresh 2.1                         # and "update": installs on a virtual ESP32-S3 through the page
node tests/touch_test.mjs                                  # fingers and the mouse on the dials of the page
python3 tests/chip_test.py URL TOKEN_FILE CONTAINER PORT   # the firmware of tools/chip/dial.yaml on a virtual ESP32-S3
python3 tests/update_test.py URL TOKEN_FILE CONTAINER PORT NEW_FIRMWARE SERVER   # the same, installing a new version from Home Assistant
```

The virtual chip sometimes crashes by itself. If the log ends with "corrupted double-linked list", Docker says exit 139, or the log has a `LoadStorePIFAddrError` at `0x600200..` (its watchdog's registers) or `0x600230..` (its system timer's), run the test again.
