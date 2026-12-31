# Changelog

## 0.1.11

- **Multicolor** in the Color setting: the colors of the Havelo logo. They move while you use the dial.
- Turning is smoother in the Ring and Fill looks.
- Look setting shows the chosen color.
- Check button in the Fill look is easier to see.
- No row of dots in the Ring look for fans with many speeds.

## 0.1.10

- **Color** setting: Standard, Havelo, or one of 12 colors, for shades, fans, speakers, scenes, the timer and menus. Lights and thermostats keep their own colors. The dial shows each color while you turn through the list.
- **Havelo** follows the color theme of the Havelo app, while the app is open. The dial keeps the last colors when it's closed.

## 0.1.9

- Each dial can have its own Favorites, in any order, set with new actions in Home Assistant. They can include all lights or shades of a room, and the other rooms can be left out. Dials without their own list keep using the `Dial favorite` label.
- New favorites show on the dial right away.
- **Favorites** entity with the number of favorites.
- Less memory used in large homes.
- No short "Allow actions in Home Assistant" while starting, when it's already allowed.

## 0.1.8

- One click changes a fan by exactly one speed. Some clicks skipped a speed or showed "No response".

## 0.1.7

- Support for the Elecrow CrowPanel 2.1" rotary display.
- Smoother animations.

## 0.1.6

- Timer, from 1 minute to 3 hours. The glow goes out light by light as it runs down, the clock shows the time left, and it keeps going without Home Assistant. A **Timer** entity says whether it's off, running, paused or done.
- Previous and next song on speakers.
- The clock dims after sunset. The new **Night clock** setting can also turn it off or leave it as bright as by day.
- **Wake to** can be **This room**, the area set for the dial in Home Assistant. Without favorites, the dial also starts there.
- Scenes show their icon from Home Assistant, or one that fits their name.
- Tapping an icon at the bottom picks that one instead of the next, and the glass around it counts too.
- The [install page](https://havelo-app.github.io/havelo-dial/) is online, and the source is under the GPLv3.

## 0.1.5

- A new lightning bolt on the clock.
- The sun turns slowly without stopping, and the weather alert moves less often.

## 0.1.4

- The value no longer jumps back while you turn, or when you press several times in a row.
- The clock uses Home Assistant's time zone. This needs Home Assistant 2026.3 or newer.
- New weather animations, with the temperature below the time.
- The clock stays on screen when rooms or devices change in Home Assistant.
- With several weather sources, the dial always picks the same one.

## 0.1.3

- The clock shows the weather and temperature from Home Assistant. With several sources it takes the first that works, or the one labeled `Dial favorite`.

## 0.1.2

- Pressing the knob counts once, even when the press also touches the screen.
- A finger on the screen while turning no longer counts as a tap.

## 0.1.1

- The picture is no longer mirrored.
- The dial restarts by itself after installing over USB.
- The list of Wi-Fi networks is no longer empty right after installing.

## 0.1.0

- First version: lights, shades, thermostats, speakers, fans and scenes, with rooms and devices found automatically.
- `Dial favorite` and `Dial hidden` labels choose what it shows.
- Installs over USB from the browser, and updates from Home Assistant.
