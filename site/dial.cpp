// The dial for the web page: the same code as on the real one, in a pretend home.
// Build it with site/build.sh.
#include "../sim/house.h"
#include "../sim/screen.h"
#define WEB(name) extern "C" __attribute__((export_name(#name)))

struct Web {
  House house;
  dial::Dial dial{house};
  Screen screen;
  explicit Web(HomeFile f) : house(f) { house.connect(dial); dial.setHome(f.home); }
};
static std::string home;
static Web* web;
static uint8_t picture[dial::kWide * dial::kWide * 4];

// The home file is written to the memory this returns, before start().
WEB(room) char* room(int size) { home.resize(size); return home.data(); }
WEB(start) void start() { delete web; web = new Web(readHome(home)); web->dial.choose(dial::Dial::Screen::rest, 4); }  // it never rests here

// True when there is a new picture.
WEB(frame) bool frame(uint32_t now, int hour, int minute) {
  web->dial.setClock(hour, minute);
  web->house.tick(now);
  if (!web->dial.tick(now)) return false;
  web->screen.draw(web->dial);
  for (int i = 0; i < dial::kWide * dial::kWide; i++) { std::memcpy(picture + i * 4, &web->screen.color[i * 3], 3); picture[i * 4 + 3] = 255; }
  return true;
}
WEB(pixels) uint8_t* pixels() { return picture; }
WEB(glowColor) uint32_t glowColor(int light) { return dial::lightOf(web->dial.glow(), light); }
WEB(glowStrength) float glowStrength() { return web->dial.glow().strength; }
WEB(glowLit) float glowLit() { return web->dial.glow().lit; }
WEB(knob) float knob() { return web->dial.knobAngle(); }

WEB(turn) void turn(int clicks) { web->dial.turn(clicks); }
// How far the ring is filled, from 0 to 1, or -1 where the knob goes through a list instead.
WEB(ring) float ring() {
  using dial::Control, dial::Type;
  using Screen = dial::Dial::Screen;
  auto& d = web->dial;
  const auto& now = d.current();  // first, since this is what brings the value up to date
  const float v = d.value();
  if (d.screen() == Screen::timer || d.screen() == Screen::bright) return v / 100;
  if (d.screen() != Screen::device) return -1;
  switch (d.control()) {
    case Control::mode: case Control::scene: return -1;
    case Control::warm: return (v - now.warmMin) / (now.warmMax - now.warmMin);
    case Control::color: return v / 360;
    case Control::temp: case Control::low: case Control::high: return (v - now.min) / (now.max - now.min);
    default: return !now.on && (now.type == Type::light || now.type == Type::fan) ? 0 : v / 100;
  }
}
// Turns the knob until the ring is there, click by click, since a click is a different step on every device.
WEB(turnTo) void turnTo(float to) {
  for (int i = 0; i < 120; i++) {
    const float at = ring(), left = to - at;
    if (at < 0 || !left) return;
    web->dial.turn(left > 0 ? 1 : -1, true);
    const float now = ring();
    if (now == at) return;
    if (std::fabs(to - now) >= std::fabs(left)) { web->dial.turn(left > 0 ? -1 : 1, true); return; }  // it was closer before
  }
}
WEB(knobDown) void knobDown() { web->dial.knobDown(); }
WEB(knobUp) void knobUp() { web->dial.knobUp(); }
WEB(touchDown) void touchDown(float x, float y) { web->dial.touchDown(x, y); }
WEB(touchMove) void touchMove(float x, float y) { web->dial.touchMove(x, y); }
WEB(touchUp) void touchUp() { web->dial.touchUp(); }

// Opens a page of a room, such as one light.
WEB(open) void open(int room, int page) {
  auto& d = web->dial;
  if (d.screen() != dial::Dial::Screen::rooms) d.hold();
  while (d.row() != room) d.turn(d.row() < room ? 1 : -1, true);
  d.press();
  for (int i = 0; i < page; i++) d.swipe(1);
}
WEB(lights) void lights(bool has) { web->dial.setLights(has); }  // the larger dial has none
WEB(look) void look(int n) { web->dial.choose(dial::Dial::Screen::look, n); }

// What the dial shows while it is being set up. room() first, for the words.
WEB(message) void message() { web->dial.connected(false, home); }
WEB(progress) void progress(float percent) { web->dial.progress(home, percent); }
WEB(connected) void connected() { web->dial.connected(true); }
