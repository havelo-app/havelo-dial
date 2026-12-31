// havelo-dial simulator.
//   havelo-dial [--home file.json]                  opens a window (your own home if my-home/home.json exists)
//   havelo-dial --picture window.png                saves a picture of the window and closes it
//   havelo-dial --home file.json --script steps.txt [--out folder]   runs steps without a window
#include <cmath>
#include <ctime>
#include <fstream>
#include <iostream>
#include <sstream>
#include "runner.h"
#include "steps.h"
#include "weather.h"
#include "window.h"
using namespace dial;

// ---- scripts

static void savePicture(Runner& r, const std::string& path) {
  r.screen.canvas.redrawAll();
  r.screen.draw(r.dial);
  std::vector<uint8_t> rgb = r.screen.color;
  if (kSharp == 1) for (int i = 0; i < kSize * kSize; i++) {  // the colors of the real screen, in a circle
    const uint16_t p = r.screen.pixels[i];
    const float x = i % kSize - 119.5f, y = i / kSize - 119.5f;
    const bool in = x * x + y * y < 120.f * 120;
    rgb[i * 3] = in ? (p >> 11) * 255 / 31 : 0x13; rgb[i * 3 + 1] = in ? (p >> 5 & 63) * 255 / 63 : 0x13; rgb[i * 3 + 2] = in ? (p & 31) * 255 / 31 : 0x14;
  }
  if (!savePng(path, kWide, kWide, rgb)) throw std::runtime_error("Can't save " + path);
}
static int runScript(const std::string& home, const std::string& script, const std::string& out) {
  Runner r(loadHome(home));
  std::ifstream file;
  if (script != "-") { file.open(script); if (!file) throw std::runtime_error("Can't open " + script); }
  std::istream& in = script == "-" ? std::cin : file;
  for (std::string line; std::getline(in, line);) {
    std::istringstream w(line);
    std::string what;
    int n = 1, ms = 0;
    w >> what;
    if (what.empty() || what[0] == '#') continue;
    if (what == "turn") { w >> n; for (int i = 0; i < std::abs(n); i++) { r.dial.turn(n > 0 ? 1 : -1); r.wait(400); } }
    else if (what == "spin") { w >> n >> ms; for (int i = 0; i < std::abs(n); i++) { r.dial.turn(n > 0 ? 1 : -1); r.wait(ms); } }
    else if (what == "press") r.dial.press();
    else if (what == "hold") r.dial.hold();
    else if (what == "top") r.dial.tapTop();
    else if (what == "low") { float x; r.dial.tapLow(w >> x ? x : -1); }
    else if (what == "swipe") { w >> n; r.dial.swipe(n); }
    else if (what == "sleep") r.dial.sleep();
    else if (what == "wait") { w >> ms; r.wait(ms); }
    else if (what == "lose") r.house.lose();
    else if (what == "find") r.house.find();
    else if (what == "silent") { w >> n; r.house.silent.insert(n); }
    else if (what == "look") { w >> n; Settings s = r.dial.settings(); s.look = n; r.dial.setSettings(s); }
    else if (what == "color") { w >> n; Settings s = r.dial.settings(); s.color = n; r.dial.setSettings(s); }
    else if (what == "rest") { w >> n; Settings s = r.dial.settings(); s.rest = n; r.dial.setSettings(s); }
    else if (what == "lights") { w >> n; r.dial.setLights(n); }  // "lights 0" is the 2.1" dial
    else if (what == "weather") { std::string sky, light; float temp = 0; w >> sky >> temp >> light; r.dial.setWeather({skyOf(sky), light == "dark", sky != "none", temp}); }
    else if (what == "state") std::cout << state(r.dial) << "\n";
    else if (what == "shot") { std::string name; w >> name; savePicture(r, out + "/" + name + ".png"); }
    else if (what == "glow") { const Glow g = r.dial.glow(); std::cout << "glow " << g.color << " " << g.strength << " " << g.lit << " " << r.dial.knobAngle() << "\n"; }
    else { std::cerr << "Unknown step: " << line << "\n"; return 1; }
  }
  return 0;
}

// ---- the window

#ifndef HAVELO_PICTURE_AT
#define HAVELO_PICTURE_AT 2500
#endif

static int runWindow(const std::string& home, const std::string& picture) {
  window::Window win;
  if (std::string error = win.open(); !error.empty()) throw std::runtime_error(error);
  Runner run(loadHome(home));
  run.dial.setWeather({Sky::partly, false, true, 64});
  const uint32_t start = SDL_GetTicks();
  for (bool first = true; win.input(run.dial); first = false) {
    run.now = 1000 + SDL_GetTicks() - start;
    const std::time_t t = std::time(nullptr);
    const std::tm* local = std::localtime(&t);
    run.dial.setClock(local->tm_hour, local->tm_min);
    run.house.tick(run.now);
    const bool changed = run.dial.tick(run.now) || first;
    if (changed) run.screen.draw(run.dial);
    win.show(run.dial, changed ? &run.screen : nullptr);
    if (!picture.empty() && run.now > HAVELO_PICTURE_AT) {
      if (!win.save(picture)) throw std::runtime_error("Can't save " + picture);
      break;
    }
    win.present();
  }
  SDL_Quit();
  return 0;
}

int main(int argc, char** argv) {
  std::string home, script, picture, out = ".";
  for (int i = 1; i < argc; i++) {
    const std::string a = argv[i];
    std::string* to = a == "--home" ? &home : a == "--script" ? &script : a == "--out" ? &out : a == "--picture" ? &picture : nullptr;
    if (!to || i + 1 >= argc) { std::cerr << "Usage: havelo-dial [--home file.json] [--script steps.txt [--out folder]] [--picture window.png]\n"; return 1; }
    *to = argv[++i];
  }
  if (home.empty()) { home = HAVELO_FOLDER "/my-home/home.json"; if (!std::ifstream(home)) home = HAVELO_FOLDER "/design/homes/demo.json"; }
  try { return script.empty() ? runWindow(home, picture) : runScript(home, script, out); }
  catch (const std::exception& e) { std::cerr << e.what() << "\n"; return 1; }
}
