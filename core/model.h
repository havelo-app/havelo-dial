// What the dial knows about a home, and the commands it can send. Nothing here depends on Home Assistant.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "icons.gen.h"

namespace dial {

enum class Type : uint8_t { light, shade, climate, speaker, fan, scenes, setting, timer };
enum class Mode : uint8_t { heat, cool, both, off };
constexpr uint8_t kAllModes = 15;  // one bit for each Mode

struct Device {
  std::string id, room, name, title;
  Type type = Type::light;
  bool on = true, offline = false;
  float level = 100;       // brightness, volume or fan speed in percent. For a shade, where it is heading
  bool levels = true;      // false when it can only be on or off, or open or closed
  // lights
  bool hasWarm = false, hasColor = false, colored = false;
  float warm = 2700, warmMin = 2000, warmMax = 6500, color = 30;
  float rich = 100;        // how strong the color is, in percent: 0 is white
  // shades
  bool hasTilt = false;
  float tilt = 0, pos = 0;
  int8_t moving = 0;       // 1 opening, -1 closing
  // thermostats
  Mode mode = Mode::heat;
  uint8_t modes = kAllModes;
  float temp = 70, low = 68, high = 74, now = 70, min = 50, max = 90;
  bool single = false;     // one target even when it both heats and cools
  float step = 1;          // degrees for a thermostat, percent for a fan
  // speakers
  bool playing = false, idle = false, tv = false;
  bool next = false, previous = false;  // can skip to another song
  // whole-room pages
  bool group = false;
  int count = 0, active = 0;
};

struct Page {
  enum Kind : uint8_t { device, lights, shades, scenes } kind = device;
  int index = 0;           // a device, or the room the page is about
};
struct Room {
  std::string name;
  bool favorites = false;
  std::vector<Page> pages;
  std::vector<int> scenes;
  int last = 0;            // the page that was open last
};
struct SceneItem { std::string id, name; Icon icon = Icon::color; };
struct Home {
  std::vector<Device> devices;
  std::vector<Room> rooms;
  std::vector<SceneItem> scenes;
  std::string weather;     // where the clock's weather comes from
  int start = 0;
  int near = -1;           // the room the dial itself is in, if Home Assistant says so
  bool alone = false;      // someone wants only Favorites, so the other rooms aren't shown
  int shown() const { return alone ? 1 : (int)rooms.size(); }
};

// Home Assistant's words for the weather
enum class Sky : uint8_t { none, sunny, night, partly, cloudy, rainy, pouring, snowy, sleet, hail, lightning, storm, fog, windy, gusts, alert };
struct Weather {
  Sky sky = Sky::none;
  bool dark = false, known = false;  // the sun is down, and the temperature is known
  float temp = 0;
  bool operator==(const Weather&) const = default;
};

struct Settings {
  uint8_t look = 0, bright = 100, glow = 1, rest = 1, wake = 0, clock = 0, night = 0, color = 0;  // new ones go last, see load_settings_
  bool operator==(const Settings&) const = default;
};

// The colors Havelo sends: a control, text on it, and a container.
struct Colors {
  uint32_t main = 0, on = 0, box = 0;
  bool operator==(const Colors&) const = default;
};

struct Command {
  enum Kind : uint8_t { power, level, warm, color, tilt, stop, target, range, mode, play, skip, scene } kind;
  int index = 0;           // a device, or a scene
  float value = 0, value2 = 0;
  bool on = false;
  Mode to = Mode::heat;
};

// Whatever connects the dial to a home: a pretend house in the simulator, Home Assistant on the real dial.
class Backend {
 public:
  virtual ~Backend() = default;
  virtual void send(const std::vector<Command>& together) = 0;
  virtual void save(const Settings&) {}
  virtual void restart() {}
};

}  // namespace dial
