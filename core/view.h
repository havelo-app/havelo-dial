// One drawn screen. View holds everything the drawing needs, and draw() has no memory of its own.
#pragma once
#include "canvas.h"
#include "model.h"

namespace dial {

enum class Look : uint8_t { ring, fill, shape };
enum class Tone : uint8_t { off, amber, blue, heat, cool, prim };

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

struct Row { std::string title, under; Icon icon = Icon::none; Tone tone = Tone::prim; };

struct View {
  enum Kind : uint8_t { device, idle, wait, list, pick, link } kind = device;
  Look look = Look::ring;
  const Device* dev = nullptr;
  int control = 0;
  float at = 0;            // the value on its way to its target
  float value = 0;         // the target itself
  float pos = 0;           // a shade's real position, smoothed
  float turn = 0, open = 1;
  Weather weather;         // on the clock
  uint32_t ms = 0, shown = 0;  // for what never stops moving, and how long the weather has been there
  std::string title;       // list heading, wait message or the clock
  float progress = -1;     // while waiting: how far along, in percent
  const std::vector<Row>* rows = nullptr;  // a list, or the choices of a picker
  int pages = 0, page = 0;
  bool confirm = false, started = false, failed = false;
};

void draw(Canvas&, const View&);
// The five built-in lights: what is on screen, dark when it is off or idle.
struct Glow { Rgb color; float strength; };
Glow glowOf(const Device&);
bool heating(const Device&);
bool cooling(const Device&);
std::string degrees(const Device&, float);
Row rowOf(const Device&, int scenes = 0);

}  // namespace dial
