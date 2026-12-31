<h1 align="center">
  Havelo Dial<br>
  <img src="docs/images/logo.svg" height="120" alt="">
</h1>

<p align="center">Home Assistant firmware for the Elecrow CrowPanel 1.28" and 2.1" rotary displays.</p>

<p align="center"><img src="docs/images/top.png" width="820" alt="The clock with the weather, a light's color, and a running timer"></p>

## Devices

<p align="center"><img src="docs/images/devices.png" width="820" alt="A light, shades, a thermostat, a speaker, a fan and scenes"></p>

Lights, shades, thermostats, speakers, fans and scenes.

## Install

You need a USB cable and Chrome or Edge on a computer.

1. Connect the dial and open [havelo-app.github.io/havelo-dial](https://havelo-app.github.io/havelo-dial/).
2. Press **Install**, then choose your dial and your Wi-Fi.
3. Add the dial to Home Assistant.
4. In the device's options, turn on **Allow the device to perform Home Assistant actions**.

Rooms and devices are added automatically.

## Controls

| Gesture | Action |
| --- | --- |
| **Turn** | Change the value. Faster turns take bigger steps |
| **Press** | On or off, open or close, play or pause, thermostat mode |
| **Hold** | Rooms, timer and settings |
| **Swipe** | Next or previous device |
| **Tap the name** | All devices in the room |
| **Tap an icon** | Brightness, warmth, color, tilt, previous or next song |

On the clock, the first touch only wakes the dial.

## Timer

<p align="center"><img src="docs/images/timer.png" width="820" alt="A running timer, the same timer on the clock, and a finished one"></p>

Turn to set it. Press to start or pause.

The dial has no speaker. To play a sound, use the **Timer** entity in an automation.

## Clock

<p align="center"><img src="docs/images/clock.png" width="820" alt="The clock on a cloudy day, a clear night, in the rain and in the snow"></p>

Weather comes from Home Assistant. The clock dims after sunset.

## Looks

<p align="center"><img src="docs/images/looks.png" width="820" alt="The same light in Ring, Fill and Shape"></p>

Ring, Fill and Shape.

## Settings

Available on the dial and in Home Assistant.

| Setting | Choices |
| --- | --- |
| Look | Ring, Fill, Shape |
| Color | Standard, Havelo, Multicolor, or one of 12 colors |
| Brightness | 10 to 100% |
| Glow (1.28" only) | Off, Soft, Bright |
| Rest after | 15 seconds to 5 minutes, or never |
| Wake to | Last used, Favorites, This room |
| Clock | 12-hour, 24-hour |
| Night clock | Dim, Off, Same as day |

**Havelo** is the color theme of the Havelo app. Choose it in the app or in Home Assistant the first time. After that, it's on the dial's list too.

**Multicolor** has the colors of the Havelo logo.

**This room** is the area set for the dial in Home Assistant.

## Labels

Create these labels in Home Assistant and add them to devices or entities.

| Label | Effect |
| --- | --- |
| `Dial favorite` | Adds it to Favorites |
| `Dial hidden` | Hides it |

Hidden by default: groups, light strip segments, garage doors, gates, and camera and doorbell speakers. `Dial favorite` shows them.

On a weather entity, `Dial favorite` makes it the one on the clock.

## Favorites for one dial

Labels apply to every dial. To give one dial its own Favorites, use its actions in Home Assistant.

| Action | Effect |
| --- | --- |
| `esphome.<dial>_set_favorites` | Sets the list, in this order |
| `esphome.<dial>_favorites` | Returns the list |
| `esphome.<dial>_use_favorite_labels` | Uses labels again |

```yaml
action: esphome.havelo_dial_a1b2c3_set_favorites
data:
  devices:
    - climate.hallway
    - lights.living_room
    - scene.movie
  all_rooms: true
```

`lights.` or `shades.` and an area ID stand for all of them in that room. With `all_rooms: false`, the dial shows only Favorites.

The list is stored on the dial. Erasing the dial removes it.

## Entities

| Entity | Description |
| --- | --- |
| Firmware | Installs new versions |
| Timer | Off, Running, Paused or Done |
| Favorites | Number of favorites on the dial |
| In use | On from the first touch until the dial rests |
| Restart | Restarts the dial |
| Wi-Fi signal | Disabled by default |

## Development

See [docs/development.md](docs/development.md).

## License

[GPLv3](LICENSE)

Roboto and Roboto Flex are under the [OFL](assets/RobotoFlex-OFL.txt), Material Design Icons under Apache 2.0, and Lucide under ISC. The install page uses esptool-js and the Improv Wi-Fi SDK, both under Apache 2.0. The firmware contains [ESPHome](https://github.com/esphome/esphome).
