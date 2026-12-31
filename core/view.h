// One drawn screen. View holds everything the drawing needs, and draw() has no memory of its own.
#pragma once
#include "canvas.h"
#include "model.h"
#include "theme.h"

namespace dial {

enum class Look : uint8_t { ring, fill, shape };
enum class Tone : uint8_t { off, amber, heat, cool, blue, prim };

struct Control {
  enum Id : uint8_t { level, warm, color, tilt, temp, low, high, mode, scene } id;
  Icon icon;
  const char* label;
};
struct Controls {
  Control list[3];
  int count = 0;
  const Control* begin() const { return list; }
  const Control* end() const { return list + count; }
};
Controls controlsOf(const Device&);
// The buttons at the bottom of a speaker or the timer. The knob presses the main one.
struct Key { enum Id : uint8_t { main, next, previous, cancel } id; Icon icon; };
struct Keys { Key list[3]; int count = 0; };
Keys keysOf(const Device&);
inline float iconX(int i, int count) { return 120 + 36 * (i - (count - 1) / 2.f); }  // where their icons are, at the bottom

struct Row { std::string title, under; Icon icon = Icon::none; Tone tone = Tone::prim; };

struct View {
  enum Kind : uint8_t { device, idle, wait, list, pick, link, alarm } kind = device;
  Look look = Look::ring;
  Theme theme = kStandard;
  const Device* dev = nullptr;
  int control = 0;
  float at = 0;            // the value on its way to its target
  float value = 0;         // the target itself
  float pos = 0;           // a shade's real position, smoothed
  float turn = 0, open = 1;
  float flow = 0;          // how long the logo's colors have moved
  Weather weather;         // on the clock
  uint32_t ms = 0, shown = 0;  // for what never stops moving, and how long the weather has been there
  std::string title;       // list heading, wait message or the clock
  std::string count;       // the time left on the timer, also on the clock
  float skip = 0;          // which way it just skipped, fading out
  float progress = -1;     // while waiting: how far along, in percent
  const std::vector<Row>* rows = nullptr;  // a list, or the choices of a picker
  int pages = 0, page = 0;
  bool confirm = false, started = false, failed = false;
};

void draw(Canvas&, const View&);
// The five built-in lights: what is on screen, dark when it is off or idle.
struct Glow { Rgb color; float strength; float lit = 5; };  // how many are on, the last one partly
Glow glowOf(const Device&, const Theme& = kStandard);
Rgb lightOf(const Glow&, int light);  // the color of one of them. With the logo's colors, each has that of the ring beside it
bool heating(const Device&);
bool cooling(const Device&);
std::string degrees(const Device&, float);
Row rowOf(const Device&, int scenes = 0);
// The icon a scene has in Home Assistant, such as "mdi:movie-open", if the dial has one like it. Otherwise one that fits its name.
Icon sceneIcon(const std::string& icon, const std::string& name);

}  // namespace dial
