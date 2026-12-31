// Describes the dial in one line, and does written steps such as "turn 3". For tests.
#pragma once
#include <cmath>
#include <sstream>
#include <string>
#include "dial.h"

namespace dial {

inline const char* const kScreens[] = {"device", "idle", "wait", "rooms", "here", "settings", "timer", "look", "color", "bright", "glow", "rest", "wake", "clock", "night", "link"};
inline const char* const kControls[] = {"level", "warm", "color", "tilt", "temp", "low", "high", "mode", "scene"};

inline std::string state(Dial& d) {
  const Device& c = d.current();
  const Room* r = d.home().rooms.empty() ? nullptr : &d.home().rooms[d.room()];
  std::ostringstream o;
  o << kScreens[(int)d.screen()] << (d.screen() == Dial::Screen::idle ? " " + d.time() : "") << " | " << (r ? r->name : "") << " | " << c.name;
  if (d.screen() == Dial::Screen::wait) return "wait | " + d.message().substr(0, d.message().find('\n'));
  if (d.screen() == Dial::Screen::timer) return std::string("timer | ") + d.timer() + " " + d.timeLeft() + " | " + std::to_string(std::lround(d.value()));
  if (d.screen() == Dial::Screen::device) {
    o << " | " << kControls[(int)d.control()] << " " << std::lround(d.value() * 10) / 10.;
    if (c.type != Type::scenes && c.type != Type::shade) o << (c.on ? " on" : " off");
    if (c.type == Type::climate) o << " " << (int)c.mode;
    if (c.type == Type::speaker) o << (c.playing ? " playing" : "");
    if (c.type == Type::shade) o << " " << std::lround(c.pos);
    if (c.offline) o << " offline";
  } else if (d.screen() != Dial::Screen::idle) o << " | " << d.value();
  else o << " | light " << d.backlight();
  if (const Weather& w = d.weather(); d.screen() == Dial::Screen::idle && (w.known || w.sky != Sky::none)) o << " | weather " << (int)w.sky << " " << w.temp << (w.dark ? " dark" : "");
  return o.str();
}
// Does one step, such as "turn 3". Returns what "state" says, or the step itself if it is something else.
inline std::string step(const std::string& line, Dial& d) {
  std::istringstream w(line);
  std::string what;
  int n = 1;
  w >> what >> n;
  if (what == "turn") d.turn(n);
  else if (what == "press") d.press();
  else if (what == "hold") d.hold();
  else if (what == "swipe") d.swipe(n);
  else if (what == "top") d.tapTop();
  else if (what == "low") d.tapLow(w ? n : -1);  // "low 84" is the icon near x = 84
  else if (what == "sleep") d.sleep();
  else if (what == "state") return state(d) + (d.failed() ? " | no response" : "");
  else return line;
  return "";
}

}  // namespace dial
