#include "house.h"
#include <algorithm>
#include <cmath>
#ifndef __wasm__
#include <fstream>
#include <sstream>
#endif
#include "json.h"
using namespace dial;

#ifndef __wasm__
HomeFile loadHome(const std::string& path) {
  std::ifstream in(path);
  if (!in) throw std::runtime_error("Can't open " + path);
  std::stringstream all;
  all << in.rdbuf();
  return readHome(all.str());
}
#endif

HomeFile readHome(const std::string& text) {
  const Json j = Json::parse(text);
  HomeFile f;
  std::map<std::string, int> device, room, scene;
  for (auto& e : j.find("devs")->list) {
    Device d;
    d.id = e.get("id", ""); d.room = e.get("room", ""); d.name = e.get("name", "");
    const std::string t = e.get("type", "");
    d.type = t == "light" ? Type::light : t == "shade" ? Type::shade : t == "climate" ? Type::climate : t == "fan" ? Type::fan : Type::speaker;
    d.on = e.get("on", 1); d.offline = e.get("dead", 0);
    d.level = e.get("level", 100); d.levels = !e.get("simple", 0);
    d.hasWarm = e.has("warm"); d.hasColor = e.has("color");
    d.warm = e.get("warm", 2700); d.color = e.get("color", 30); d.rich = e.get("rich", 100); d.colored = e.get("cm", "") == "color";
    d.pos = e.get("pos", d.level); d.hasTilt = e.has("tilt"); d.tilt = e.get("tilt", 0);
    d.playing = e.get("playing", 0); d.idle = e.get("idle", 0); d.tv = e.get("tv", 0); d.title = e.get("title", "");
    d.next = d.previous = d.type == Type::speaker && e.get("skips", 1);
    if (d.type == Type::climate) {
      const std::string m = e.get("mode", "heat");
      d.mode = m == "cool" ? Mode::cool : m == "auto" || m == "heat_cool" ? Mode::both : Mode::heat;
      d.temp = e.get("temp", 70); d.now = e.get("now", d.temp); d.low = e.get("low", d.temp - 2); d.high = e.get("high", d.temp + 4);
      d.min = e.get("min", 50); d.max = e.get("max", 90);
      d.modes = e.get("modes", kAllModes);
    }
    d.step = e.get("step", d.type == Type::fan ? 100 / 3. : 1);
    device[d.id] = f.home.devices.size();
    f.home.devices.push_back(d);
  }
  const Json* rooms = j.find("rooms");
  for (size_t i = 0; i < rooms->list.size(); i++) room[rooms->list[i].get("name", "")] = i;
  if (auto* s = j.find("scenes")) for (auto& [id, e] : s->items) {
    scene[id] = f.home.scenes.size();
    f.home.scenes.push_back({id, e.get("name", id), sceneIcon(e.get("ic", ""), e.get("name", id))});
    f.scenes.emplace_back();
    if (auto* set = e.find("set")) for (auto& [dev, o] : set->items) {
      if (!device.count(dev)) continue;
      SceneChange c{device[dev], {}, o.has("on"), o.has("level"), o.has("warm")};
      c.to.on = o.get("on", 1); c.to.level = o.get("level", 0); c.to.warm = o.get("warm", 0);
      f.scenes.back().push_back(c);
    }
  }
  for (auto& e : rooms->list) {
    Room r;
    r.name = e.get("name", ""); r.favorites = e.get("fav", 0);
    for (auto& i : e.find("ids")->list) {
      const size_t at = i.str.find(':');
      const std::string kind = i.str.substr(0, at);
      if (at != std::string::npos && (kind == "lights" || kind == "shades") && room.count(i.str.substr(at + 1))) r.pages.push_back({kind == "lights" ? Page::lights : Page::shades, room[i.str.substr(at + 1)]});
      else if (device.count(i.str)) r.pages.push_back({Page::device, device[i.str]});
    }
    if (auto* s = e.find("scenes")) for (auto& i : s->list) if (scene.count(i.str)) r.scenes.push_back(scene[i.str]);
    if (!r.scenes.empty()) r.pages.push_back({Page::scenes, (int)f.home.rooms.size()});
    f.home.rooms.push_back(r);
  }
  f.home.start = j.get("start", 0);
  return f;
}

void House::send(const std::vector<Command>& together) {
  log.insert(log.end(), together.begin(), together.end());
  if (online_) later_.push_back({now_ + delay, together});
}
void House::travel(int i, float to) {
  std::erase_if(travels_, [&](const Travel& t) { return t.device == i; });
  Device& d = devices[i];
  if (std::fabs(d.pos - to) < .5f) {
    if (d.moving) { d.moving = 0; d.level = d.pos; tell(i); }
    return;
  }
  d.moving = to > d.pos ? 1 : -1;
  travels_.push_back({i, to, now_});
  tell(i);
}
void House::apply(const Command& c) {
  if (c.kind == Command::scene) {
    for (auto& s : scenes_[c.index]) {
      Device& d = devices[s.device];
      if (d.offline || silent.count(s.device)) continue;
      if (d.type == Type::shade) { if (s.level) travel(s.device, s.to.level); continue; }
      if (s.power) d.on = s.to.on;
      if (s.level) d.level = s.to.level;
      if (s.warm) { d.warm = s.to.warm; d.colored = false; }
      tell(s.device);
    }
    return;
  }
  Device& d = devices[c.index];
  if (d.offline || silent.count(c.index)) return;
  switch (c.kind) {
    case Command::power: d.on = c.on; if (d.type == Type::speaker) { d.playing = false; d.idle = c.on; } break;
    case Command::level:
      if (d.type == Type::shade) { travel(c.index, c.value); return; }
      if (d.type != Type::speaker) d.on = true;
      d.level = d.type == Type::light ? std::round(c.value * 2.55f) / 2.55f : std::round(c.value);  // Home Assistant keeps brightness in 255 steps
      if (d.type == Type::fan && d.step > 1) {  // a fan takes the next speed up from what it's asked for, and rounds what it says
        const int speeds = std::lround(100 / d.step), speed = std::clamp((int)std::ceil(d.level * speeds / 100 - .001f), 1, speeds);
        d.level = nearest ? std::round(100.f * speed / speeds) : std::floor(100.f * speed / speeds + .001f);
      }
      break;
    case Command::stop: std::erase_if(travels_, [&](const Travel& t) { return t.device == c.index; }); d.moving = 0; d.pos = d.level = std::round(d.pos); break;
    case Command::tilt: d.tilt = c.value; break;
    case Command::warm: d.warm = c.value; d.colored = false; break;
    case Command::color: d.color = c.value; d.rich = 100; d.colored = true; break;
    case Command::target: d.temp = c.value; break;
    case Command::range: d.low = c.value; d.high = c.value2; break;
    case Command::mode: d.on = c.on; if (c.on) d.mode = c.to; break;
    case Command::play: d.playing = c.on; d.idle = false; break;
    case Command::skip: {
      static const char* const songs[] = {"Evening jazz", "Harvest moon", "Blue in green", "River man"};
      int at = 0;
      while (at < 3 && d.title != songs[at]) at++;
      d.title = songs[(at + (c.value > 0 ? 1 : 3)) % 4]; d.playing = true;
      break;
    }
    case Command::scene: break;
  }
  tell(c.index);
  if (echo) echoes_.push_back({now_ + echo, c.index, d});
}
void House::change(int i, const std::function<void(Device&)>& by) { by(devices[i]); tell(i); }
void House::lose() { online_ = false; later_.clear(); echoes_.clear(); if (dial_) dial_->connected(false, "Reconnecting"); }
void House::find() { online_ = true; for (size_t i = 0; i < devices.size(); i++) tell(i); if (dial_) dial_->connected(true); }

void House::tick(uint32_t now) {
  const float dt = last_ ? (now - last_) / 1000.f : 0;
  now_ = last_ = now;
  if (restartAt_ && (int32_t)(now - restartAt_) >= 0) {
    if (restartStep_ == 0) { online_ = false; later_.clear(); restartStep_ = 1; restartAt_ = now + 1200; }
    else if (restartStep_ == 1) { if (dial_) dial_->connected(false, "Reconnecting"); restartStep_ = 2; restartAt_ = now + 1600; }
    else { restartStep_ = 0; restartAt_ = 0; find(); }
  }
  for (size_t i = 0; i < later_.size();) {
    if ((int32_t)(later_[i].at - now) > 0) { i++; continue; }
    auto what = std::move(later_[i].what);
    later_.erase(later_.begin() + i);
    for (auto& c : what) apply(c);
  }
  while (!echoes_.empty() && (int32_t)(echoes_[0].at - now) <= 0) {
    const Echo e = echoes_[0];
    echoes_.erase(echoes_.begin());
    if (dial_ && online_) dial_->update(e.device, e.was);
  }
  for (size_t i = 0; i < travels_.size();) {
    Travel& t = travels_[i];
    Device& d = devices[t.device];
    const float step = 14 * dt, left = t.to - d.pos;
    const bool done = std::fabs(left) <= step;
    d.pos = done ? t.to : d.pos + (left > 0 ? step : -step);
    if (done) {
      const int device = t.device;
      d.moving = 0; d.level = d.pos;
      travels_.erase(travels_.begin() + i);
      tell(device);
      continue;
    }
    if (livePosition && now - t.reported >= 300) { t.reported = now; tell(t.device); }
    i++;
  }
}
