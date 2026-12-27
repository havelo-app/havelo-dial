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
WEB(glowColor) uint32_t glowColor() { return web->dial.glow().color; }
WEB(glowStrength) float glowStrength() { return web->dial.glow().strength; }
WEB(glowLit) float glowLit() { return web->dial.glow().lit; }
WEB(knob) float knob() { return web->dial.knobAngle(); }

WEB(turn) void turn(int clicks) { web->dial.turn(clicks); }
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
WEB(look) void look(int n) { web->dial.choose(dial::Dial::Screen::look, n); }

// What the dial shows while it is being set up. room() first, for the words.
WEB(message) void message() { web->dial.connected(false, home); }
WEB(progress) void progress(float percent) { web->dial.progress(home, percent); }
WEB(connected) void connected() { web->dial.connected(true); }
