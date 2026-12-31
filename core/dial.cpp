#include "dial.h"
#include "weather.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace dial {
namespace {
constexpr uint32_t kAnswer = 4000;     // how long the home has to confirm a change
constexpr uint32_t kSettle = 2000;     // how long reports may still be about an earlier change
constexpr uint32_t kStart = 30000;     // how long a shade that accepted a move may take to report it
constexpr uint32_t kThermostat = 15000; // and a thermostat that accepted a change, often through the cloud
constexpr uint32_t kTravel = 120000;   // the longest a shade may take
constexpr uint32_t kFailed = 3000;     // how long "No response" stays
constexpr uint32_t kLeft = 60000;      // when a dial that never rests counts as left alone
constexpr uint32_t kHold = 500, kModes = 5000, kStarted = 1600, kArrived = 800, kSameTurn = 250;
constexpr uint32_t kDrift = 33;         // between two pictures of the weather
constexpr uint32_t kSamePush = 180;    // a press and a touch this close together are one push

const char* const kLooks[] = {"Ring", "Fill", "Shape"};
const char* const kGlows[] = {"Off", "Soft", "Bright"};
const float kGlowLevel[] = {0, .55f, 1};
const char* const kRests[] = {"15 seconds", "30 seconds", "1 minute", "5 minutes", "Never"};
const uint32_t kRestTime[] = {15000, 30000, 60000, 300000, 0};
const char* const kWakes[] = {"Last used", "Favorites", "This room"};
const char* const kNights[] = {"Dim", "Off", "Same as day"};  // the clock after sunset
const char* const kClocks[] = {"12-hour", "24-hour"};
const Dial::Screen kSettings[] = {Dial::Screen::look, Dial::Screen::color, Dial::Screen::bright, Dial::Screen::glow, Dial::Screen::rest, Dial::Screen::wake, Dial::Screen::clock, Dial::Screen::night, Dial::Screen::link};
constexpr uint32_t kMinute = 60000, kRing = 120000, kGrace = 600;  // how long the timer rings, and how long what you were doing doesn't stop it
constexpr int kLongest = 84;           // steps of the timer: minutes up to an hour, then five at a time up to three

int timerStep(int minutes) { return minutes <= 60 ? minutes : 60 + (minutes - 60) / 5; }
int timerMinutes(int step) { return step <= 60 ? step : 60 + (step - 60) * 5; }

int sign(float v) { return v > .5f ? 1 : v < -.5f ? -1 : 0; }
int settingRow(Dial::Screen s, bool lights) { return (int)s - (int)Dial::Screen::look - (!lights && s > Dial::Screen::glow); }
// Fans have a number of speeds, but the home counts in whole percent. Most round down, some to the nearest.
float percent(int speed, float step, bool nearest) { return std::floor(speed * step + (nearest ? .51f : .01f)); }

// How many steps one click is worth. A full turn is 24 clicks.
int quick(float ms) { return ms >= 140 ? 1 : std::clamp((int)std::lround(std::pow(140 / std::max(ms, 8.f), 1.3f)), 1, 6); }
Row plain(const char* title) { return {title, "", Icon::none, Tone::prim}; }

Row roomRow(const Room& r, const std::vector<Device>& all) {
  if (r.favorites) return {r.name, "", Icon::star, Tone::prim};
  int lights = 0, on = 0, n[7] = {};
  const Device* heat = nullptr;
  for (auto& p : r.pages) {
    if (p.kind != Page::device) continue;
    const Device& d = all[p.index];
    n[(int)d.type]++;
    if (d.type == Type::light) { lights++; on += d.on && !d.offline; }
    if (d.type == Type::climate && !heat) heat = &d;
  }
  auto some = [](int k, const char* one) { return std::to_string(k) + " " + one + (k == 1 ? "" : "s"); };
  if (lights) return {r.name, on ? some(on, "light") + " on" : "Lights off", Icon::bulb, on ? Tone::amber : Tone::off};
  if (heat) return {r.name, degrees(*heat, heat->now) + "° now", Icon::thermo, !heat->on ? Tone::off : heat->mode == Mode::cool ? Tone::cool : Tone::heat};
  if (n[(int)Type::shade]) return {r.name, some(n[(int)Type::shade], "shade"), Icon::shade, Tone::blue};
  if (n[(int)Type::speaker]) return {r.name, some(n[(int)Type::speaker], "speaker"), Icon::speaker, Tone::prim};
  if (n[(int)Type::fan]) return {r.name, some(n[(int)Type::fan], "fan"), Icon::fan, Tone::blue};
  return {r.name, r.scenes.empty() ? "" : some(r.scenes.size(), "scene"), Icon::color, Tone::prim};
}
}  // namespace

bool Spring::step(float dt, float close) {
  for (int i = 0; i < 4; i++) {
    float h = dt / 4;
    v += (-stiffness * (x - to) - 2 * damping * std::sqrt(stiffness) * v) * h;
    x += v * h;
  }
  if (std::fabs(x - to) < close && std::fabs(v) < close * 20) { x = to; v = 0; return false; }
  return true;
}

// ---- reading

std::vector<int> Dial::members(const Page& p) const {
  if (p.kind == Page::device) return {p.index};
  std::vector<int> out;
  if (p.kind == Page::scenes) return out;
  const Type t = p.kind == Page::lights ? Type::light : Type::shade;
  for (auto& q : home_.rooms[p.index].pages)
    if (q.kind == Page::device && home_.devices[q.index].type == t && !home_.devices[q.index].offline) out.push_back(q.index);
  return out;
}
std::vector<int> Dial::members() const { return pages() ? members(here()->pages[page_]) : std::vector<int>(); }

Device Dial::resolve(const Page& p) const {
  if (p.kind == Page::device) return home_.devices[p.index];
  const Room& r = home_.rooms[p.index];
  Device g;
  g.room = r.name; g.group = true;
  if (p.kind == Page::scenes) { g.name = "Scenes"; g.type = Type::scenes; g.group = false; return g; }
  const auto all = members(p);
  g.name = p.kind == Page::lights ? "All lights" : "All shades";
  g.type = p.kind == Page::lights ? Type::light : Type::shade;
  g.count = all.size(); g.level = 0; g.levels = false;
  if (all.empty()) { g.offline = true; return g; }
  if (g.type == Type::shade) {
    for (int i : all) { const Device& d = home_.devices[i]; g.level += d.level; g.pos += d.pos; g.levels |= d.levels; if (!g.moving) g.moving = d.moving; }
    g.level /= all.size(); g.pos /= all.size();
    return g;
  }
  // The lights that are on decide. With all of them off, every light counts.
  for (int i : all) g.active += home_.devices[i].on;
  g.on = g.active > 0; g.colored = true;
  int n = 0;
  for (int i : all) {
    const Device& d = home_.devices[i];
    if (g.on && !d.on) continue;
    if (!n++) { g.color = d.color; g.rich = d.rich; }
    g.level += d.level; g.levels |= d.levels; g.colored &= d.colored;
    if (d.hasWarm && !g.hasWarm) { g.hasWarm = true; g.warm = d.warm; g.warmMin = d.warmMin; g.warmMax = d.warmMax; }
  }
  g.level /= n;
  return g;
}

const Device& Dial::current() { refresh(); return cur_; }

Control::Id Dial::control() {
  if (cur_.type == Type::scenes) return Control::scene;
  Controls c = controlsOf(cur_);
  if (!cur_.offline && control_ < c.count) return c.list[control_].id;
  return cur_.type == Type::climate ? Control::temp : Control::level;
}
int Dial::choice(Screen s) const {
  switch (s) {
    case Screen::look: return set_.look;
    case Screen::color: return set_.color;
    case Screen::glow: return set_.glow;
    case Screen::rest: return set_.rest;
    case Screen::wake: return set_.wake;
    case Screen::clock: return set_.clock;
    case Screen::night: return set_.night;
    case Screen::bright: return set_.bright;
    default: return -1;
  }
}
int Dial::choices(Screen s) const {
  switch (s) {
    case Screen::look: case Screen::glow: case Screen::wake: case Screen::night: return 3;
    case Screen::rest: return 5;
    case Screen::color: return kColorCount - !offersHavelo();
    default: return 2;
  }
}
int Dial::modeRow() const {
  Mode m = cur_.on ? cur_.mode : Mode::off;
  auto it = std::find(modes_.begin(), modes_.end(), m);
  return it == modes_.end() ? (int)modes_.size() - 1 : it - modes_.begin();
}
float Dial::value() {
  if (isList()) return row_;
  if (screen_ == Screen::look) return 70;
  if (screen_ == Screen::bright) return set_.bright;
  if (isPicker()) return pick_;
  if (screen_ == Screen::timer || (screen_ == Screen::idle && counting())) return timerValue();
  switch (control()) {
    case Control::scene: return std::max(pick_, 0);
    case Control::mode: return pick_ >= 0 ? pick_ : modeRow();
    case Control::warm: return cur_.warm;
    case Control::color: return cur_.color;
    case Control::tilt: return cur_.tilt;
    case Control::temp: return cur_.temp;
    case Control::low: return cur_.low;
    case Control::high: return cur_.high;
    case Control::level: break;
  }
  return cur_.level;
}
bool Dial::failed() {
  auto all = members();
  return !all.empty() && std::all_of(all.begin(), all.end(), [&](int i) { return held_[i].failed; });
}

void Dial::refresh() {
  if (!dirty_) return;
  dirty_ = false; redraw_ = true;
  if (pages()) cur_ = resolve(here()->pages[page_]);
  else { cur_ = Device(); cur_.type = Type::setting; }
  int n = controlsOf(cur_).count;
  if (control_ >= std::max(n, 1)) { control_ = 0; pick_ = -1; }
  if (cur_.type == Type::climate) {
    modes_.clear();
    for (Mode m : {Mode::heat, Mode::cool, Mode::both, Mode::off}) if (cur_.modes >> (int)m & 1) modes_.push_back(m);
    if (modes_.empty()) modes_.push_back(Mode::off);
  }
  buildRows();
}
void Dial::buildRows() {
  rows_.clear();
  auto choicesOf = [&](const char* const* names, int n) { for (int i = 0; i < n; i++) rows_.push_back(plain(names[i])); };
  switch (screen_) {
    case Screen::rooms:
      for (int i = 0; i < home_.shown(); i++) rows_.push_back(roomRow(home_.rooms[i], home_.devices));
      rows_.push_back({"Timer", ringing() ? "Done" : counting() ? timeLeft() : "", Icon::timer, Tone::prim});
      rows_.push_back({"Settings", "", Icon::cog, Tone::prim});
      return;
    case Screen::here:
      if (here()) for (auto& p : here()->pages) rows_.push_back(rowOf(resolve(p), here()->scenes.size()));
      return;
    case Screen::settings:
      rows_ = {{"Look", kLooks[set_.look], Icon::shape}, {"Color", kColors[set_.color], Icon::color}, {"Brightness", std::to_string(set_.bright) + "%", Icon::bright}, {"Glow", kGlows[set_.glow], Icon::glow},
               {"Rest after", kRests[set_.rest], Icon::timer}, {"Wake to", kWakes[set_.wake], Icon::wake}, {"Clock", kClocks[set_.clock], Icon::clock},
               {"Night clock", kNights[set_.night], Icon::crescent},
               {"Connection", "Connected", Icon::wifi}, {"Restart", "", Icon::restart}};
      if (!lights_) rows_.erase(rows_.begin() + settingRow(Screen::glow, true));
      return;
    case Screen::color: for (int i = 0; i < choices(Screen::color); i++) rows_.push_back(plain(kColors[colorAt(i)])); return;
    case Screen::glow: choicesOf(kGlows, 3); return;
    case Screen::rest: choicesOf(kRests, 5); return;
    case Screen::wake: choicesOf(kWakes, 3); return;
    case Screen::night: choicesOf(kNights, 3); return;
    case Screen::clock: choicesOf(kClocks, 2); return;
    case Screen::device: break;
    default: return;
  }
  if (cur_.type == Type::scenes)
    for (int i : here()->scenes) rows_.push_back({Canvas::fit(home_.scenes[i].name, 124, 18), "", home_.scenes[i].icon, Tone::prim});
  else if (control() == Control::mode)
    for (Mode m : modes_)
      rows_.push_back(m == Mode::heat ? Row{"Heat", "", Icon::fire, Tone::heat} : m == Mode::cool ? Row{"Cool", "", Icon::snow, Tone::cool}
                    : m == Mode::both ? Row{"Heat and cool", "", Icon::automatic, Tone::heat} : Row{"Off", "", Icon::power, Tone::off});
}

// ---- from the home

void Dial::setHome(Home home) {
  // The same thing stays on, also when it moved to another place in the room.
  const auto what = [this](const Page& p) { return std::to_string(p.kind) + (p.kind == Page::device ? home_.devices[p.index].id : home_.rooms[p.index].name); };
  std::string room = here() ? here()->name : "", was = page_ < pages() ? what(here()->pages[page_]) : "";
  int page = page_;
  const bool inFavorites = here() && here()->favorites;
  home_ = std::move(home);
  const bool favorites = !home_.rooms.empty() && home_.rooms[0].favorites;
  if (inFavorites && !favorites) left_ = was;
  if (favorites && !left_.empty()) { room = home_.rooms[0].name; page = 0; was = std::move(left_); left_.clear(); }  // they are back, and so is the dial
  real_ = told_ = home_.devices;
  kept_.assign(real_.size(), 0);
  nearest_.assign(real_.size(), 0);
  held_.assign(real_.size(), {});
  out_.clear();
  room_ = home_.start; page_ = 0;
  for (int i = 0; i < home_.shown() && i < (int)home_.rooms.size(); i++) if (home_.rooms[i].name == room) { room_ = i; page_ = page; }
  if (here() && here()->name == room) for (int i = 0; i < pages(); i++) if (what(here()->pages[i]) == was) page_ = i;
  if (room_ >= (int)home_.rooms.size()) room_ = 0;
  if (page_ >= pages()) page_ = 0;
  control_ = 0; pick_ = -1; dirty_ = true;
  if (screen_ != Screen::wait && screen_ != Screen::idle && screen_ != Screen::timer) screen_ = Screen::device;  // the clock and the timer stay
  settleValue();
}
void Dial::showFavorite(int page) {
  if (screen_ != Screen::device || ringing() || touch_.down || push_.down || home_.rooms.empty() || !home_.rooms[0].favorites || page < 0 || page >= (int)home_.rooms[0].pages.size()) return;
  if (room_ == 0 && page_ == page) return;
  flush();
  const int direction = room_ == 0 && page < page_ ? -1 : 1;
  room_ = 0;
  arrive(page, direction);
}
void Dial::progress(const std::string& title, float percent) {
  if (screen_ != Screen::wait || message_ != title) connected(false, title);
  if (screen_ != Screen::wait) show(Screen::wait);  // an update also hides the timer
  progress_ = percent;
  redraw_ = true;
}
std::vector<std::string> Dial::options(Screen s) {
  switch (s) {
    case Screen::look: return {std::begin(kLooks), std::end(kLooks)};
    case Screen::color: return {std::begin(kColors), std::end(kColors)};
    case Screen::glow: return {std::begin(kGlows), std::end(kGlows)};
    case Screen::rest: return {std::begin(kRests), std::end(kRests)};
    case Screen::wake: return {std::begin(kWakes), std::end(kWakes)};
    case Screen::clock: return {std::begin(kClocks), std::end(kClocks)};
    case Screen::night: return {std::begin(kNights), std::end(kNights)};
    default: return {};
  }
}
void Dial::choose(Screen s, int option) {
  if (s == Screen::bright) set_.bright = std::clamp(option, 10, 100);
  else if (option < 0 || option >= (int)options(s).size()) return;
  if (s == Screen::look) set_.look = option;
  if (s == Screen::color) set_.color = option;
  if (s == Screen::glow) set_.glow = option;
  if (s == Screen::rest) set_.rest = option;
  if (s == Screen::wake) set_.wake = option;
  if (s == Screen::night) set_.night = option;
  if (s == Screen::clock) { set_.clock = option; setClock(hour_, minute_); }
  if (s == screen_) pick_ = rowOfChoice(s);  // the same setting is open on the dial
  dirty_ = redraw_ = true;
  backend_.save(set_);
}
Theme Dial::theme(int option) const {
  if (option == kHavelo) return hasColors_ ? themeOf(colors_) : kStandard;
  if (option == kMulticolor) return kLogoTheme;
  return option ? themeOf(kPresets[option - 2]) : kStandard;
}
void Dial::setColors(const Colors& c) {
  const bool offered = offersHavelo();
  colors_ = c; hasColors_ = true;
  if (!offered && screen_ == Screen::color && pick_ >= kHavelo) pick_++;  // the list just got longer
  dirty_ = redraw_ = true;
}
// The list on the dial has no "Havelo" until the app has sent its colors.
int Dial::colorAt(int row) const { return kColorList[row + (row >= kHavelo && !offersHavelo())]; }
int Dial::rowOfChoice(Screen s) const {
  if (s != Screen::color) return choice(s);
  const int row = std::find(std::begin(kColorList), std::end(kColorList), set_.color) - std::begin(kColorList);
  return row - (row > kHavelo && !offersHavelo());
}
void Dial::connected(bool yes, const std::string& message) {
  progress_ = -1;
  if (!yes) {
    out_.clear();
    for (size_t i = 0; i < held_.size(); i++) {
      held_[i] = {};
      if (kept_[i]) { kept_[i] = 0; real_[i].warm = told_[i].warm; real_[i].color = told_[i].color; real_[i].rich = told_[i].rich; real_[i].colored = told_[i].colored; }
      merge(i);
    }
    message_ = message;
    lost_ = true;
    const bool timing = ringing() || (counting() && (screen_ == Screen::timer || screen_ == Screen::idle));
    if (screen_ != Screen::wait && !timing) { control_ = 0; show(Screen::wait); }
    dirty_ = true;
    return;
  }
  lost_ = false;
  if (screen_ == Screen::wait) {
    turn_.jump(knob_ * 15);
    control_ = 0;
    show(Screen::device);
    lastInput_ = now_;  // nobody touched it, but it starts counting down to rest
  }
}
void Dial::setClock(int hour, int minute) {
  hour_ = hour; minute_ = minute;
  char s[8];
  if (set_.clock == 1) std::snprintf(s, sizeof s, "%02d:%02d", hour, minute);
  else std::snprintf(s, sizeof s, "%d:%02d", (hour + 11) % 12 + 1, minute);
  if (time_ != s) { time_ = s; if (screen_ == Screen::idle) redraw_ = true; }
}

void Dial::setWeather(const Weather& w) {
  if (w == weather_) return;
  if (w.sky != weather_.sky || w.dark != weather_.dark) skyAt_ = now_;
  weather_ = w;
  if (screen_ == Screen::idle) redraw_ = true;
}

void Dial::update(int i, const Device& d) {
  Device& r = real_[i];
  Held& h = held_[i];
  // Any news about the color ends a kept one.
  if (kept_[i]) {
    const Device& before = told_[i];
    if (before.on != d.on || before.warm != d.warm || before.color != d.color || before.rich != d.rich || before.colored != d.colored) kept_[i] = 0;
  }
  const Device t = told_[i];
  uint16_t changed = (t.on != d.on ? fOn : 0) | (t.level != d.level || t.pos != d.pos || t.moving != d.moving ? fLevel | fStop : 0) | (t.warm != d.warm ? fWarm : 0) |
                     (t.color != d.color || t.rich != d.rich ? fColor : 0) | (t.tilt != d.tilt ? fTilt : 0) | (t.mode != d.mode || t.on != d.on ? fMode : 0) | (t.temp != d.temp ? fTarget : 0) |
                     (t.low != d.low || t.high != d.high ? fRange : 0) | (t.playing != d.playing ? fPlay : 0);
  told_[i] = d;
  if (d.type == Type::fan && d.step > 1 && d.level > 0) {
    const int k = std::lround(d.level / d.step);
    const float down = percent(k, d.step, false), near = percent(k, d.step, true);
    if (near != down && (d.level == near || d.level == down)) nearest_[i] = d.level == near;
  }
  if (t.title != d.title || t.playing != d.playing) h.fields &= ~fSkip;
  if (h.sent && (h.fields & changed)) h.heard = true;
  // Home Assistant forgets the brightness of a light that is off. Remember it.
  float level = r.level;
  const Device was = r;
  r = d;
  if (kept_[i]) { r.warm = was.warm; r.color = was.color; r.rich = was.rich; r.colored = was.colored; }
  if (!d.on && d.level <= 0 && (d.type == Type::light || d.type == Type::fan)) r.level = level;
  merge(i);
}

// Shows what the home reports, except for values that were just changed here and not yet confirmed.
void Dial::merge(int i) {
  Device& s = home_.devices[i];
  const Device was = s, &r = real_[i];
  Held& h = held_[i];
  s = r;
  dirty_ = true;
  // The home rounds. Don't let that flicker the number on screen.
  auto calm = [](float& shown, float before) { if (std::fabs(shown - before) < .5f) shown = before; };
  if (r.type != Type::shade) calm(s.level, was.level);
  if (r.offline) { h = {}; if (r.type == Type::shade) s.level = r.pos; return; }
  // Homes round, so "the same" is anything closer than half a step of the knob. The value next to it may be an old one.
  auto keep = [&](uint16_t field, bool same, auto restore) {
    if (!(h.fields & field)) return;
    if (same && h.sent) h.met |= field;
    if (h.settled && (h.met & field)) h.fields &= ~field;
    else restore();
  };
  keep(fOn, r.on == was.on, [&] { s.on = was.on; if (s.type == Type::speaker && !r.on) s.idle = was.idle; });
  if (r.type == Type::shade) {
    if (h.fields & fLevel) {
      if (h.sent && (r.moving || h.heard)) h.moved = h.moved || r.moving || std::fabs(r.pos - was.pos) > .5f;
      const float off = std::fabs(r.pos - was.level);
      const bool there = off <= .5f || (h.moved && off <= 2), stopped = h.moved && now_ - h.at > 1500;
      if (h.sent && !r.moving && (there || stopped)) h.fields &= ~fLevel;
      else { s.level = was.level; s.moving = sign(was.level - r.pos); }
    } else if (h.fields & fStop) {
      if (r.moving) s.moving = 0; else h.fields &= ~fStop;
    }
    if (!(h.fields & fLevel)) s.level = r.pos;
    if (was.moving && !s.moving && !(h.fields & fStop)) { arrived_ = true; arrivedAt_ = now_; arrivedShade_ = i; }
  } else {
    const float near = r.type == Type::fan ? std::max(.5f, r.step * .4f) : .5f;
    keep(fLevel, r.on && std::fabs(r.level - was.level) < near, [&] { s.level = was.level; });
  }
  keep(fTilt, std::fabs(r.tilt - was.tilt) < .5f, [&] { s.tilt = was.tilt; });
  keep(fWarm, !r.colored && std::fabs(r.warm - was.warm) < 25, [&] { s.warm = was.warm; s.colored = false; });
  float turnBy = std::fabs(r.color - was.color);
  keep(fColor, r.colored && std::min(turnBy, 360 - turnBy) < 2 && std::fabs(r.rich - was.rich) <= 15, [&] { s.color = was.color; s.rich = was.rich; s.colored = true; });
  keep(fMode, r.on == was.on && (!r.on || r.mode == was.mode), [&] { s.on = was.on; s.mode = was.mode; });
  keep(fTarget, std::fabs(r.temp - was.temp) < r.step / 2, [&] { s.temp = was.temp; });
  keep(fRange, std::fabs(r.low - was.low) < r.step / 2 && std::fabs(r.high - was.high) < r.step / 2, [&] { s.low = was.low; s.high = was.high; });
  keep(fPlay, r.playing == was.playing, [&] { s.playing = was.playing; s.idle = false; });
}

void Dial::accepted(int i) {
  Held& h = held_[i];
  if (h.sent) h.fields &= ~fSkip;  // another song needs no other proof
  if (h.fields && h.sent) h.accepted = true;
}
void Dial::refused(int i) {
  Held& h = held_[i];
  if (!h.fields || !h.sent) return;
  h = {};
  h.failed = true; h.at = now_;
  merge(i);
}

void Dial::expire() {
  for (size_t i = 0; i < held_.size(); i++) {
    Held& h = held_[i];
    if (h.failed && !h.fields && now_ - h.at > kFailed) { h.failed = false; redraw_ = true; }
    if (!h.fields || !h.sent) continue;
    if (!h.settled && now_ - h.at >= kSettle) { h.settled = true; merge(i); if (!h.fields) continue; }
    const bool shade = real_[i].type == Type::shade && (h.fields & fLevel);
    if (now_ - h.at <= (h.moved && shade && real_[i].moving ? kTravel : h.accepted && shade && !h.moved ? kStart : h.accepted && real_[i].type == Type::climate ? kThermostat : kAnswer)) continue;
    // a shade that can't make a tiny move is not a failure
    const bool close = shade && std::fabs(real_[i].pos - home_.devices[i].level) <= 2;
    // Some lights take a color without the home ever reporting it. Keep the color then.
    if (h.accepted && !h.heard && (h.fields & (fWarm | fColor))) {
      const Device& s = home_.devices[i];
      Device& r = real_[i];
      r.warm = s.warm; r.color = s.color; r.rich = s.rich; r.colored = s.colored;
      kept_[i] = 1;
      h.fields &= ~(fWarm | fColor);
    }
    const bool silent = h.fields && !h.heard && !h.moved && !close;
    h = {};
    h.failed = silent; h.at = now_;
    merge(i);
  }
}

// ---- changing things

void Dial::hold(int i, uint16_t fields) {
  Held& h = held_[i];
  if (fields & (fStop | fLevel)) h.fields &= ~(fStop | fLevel);
  h.fields |= fields;
  h.sent = h.heard = h.moved = h.failed = h.accepted = h.settled = false; h.met = 0;
  dirty_ = true;
}
void Dial::change(const std::vector<Command>& list, uint32_t settle) {
  for (auto& c : list) {
    auto same = std::find_if(out_.begin(), out_.end(), [&](const Command& o) { return o.kind == c.kind && o.index == c.index; });
    if (same == out_.end()) out_.push_back(c); else *same = c;
  }
  if (settle) { due_ = now_ + settle; return; }
  uint32_t gap = std::min<uint32_t>(600, 120 + 30 * out_.size());
  due_ = now_ - sentAt_ < gap ? sentAt_ + gap : now_;
  if (due_ == now_) flush();
}
void Dial::flush() {
  if (out_.empty()) return;
  std::vector<Command> go;
  go.swap(out_);
  // a shade that was turned away and back again has nothing to do
  std::erase_if(go, [&](const Command& c) {
    if (c.kind != Command::level || real_[c.index].type != Type::shade || real_[c.index].moving || std::fabs(real_[c.index].pos - c.value) > .5f) return false;
    held_[c.index].fields &= ~fLevel;
    merge(c.index);
    return true;
  });
  sendNow(std::move(go));
}
void Dial::sendNow(std::vector<Command> list) {
  if (list.empty()) return;
  for (auto& c : list) if (c.kind != Command::scene) { Held& h = held_[c.index]; h.sent = true; h.at = now_; h.heard = h.moved = h.failed = h.accepted = h.settled = false; h.met = 0; }
  sentAt_ = now_;
  backend_.send(list);
}

// ---- moving around

void Dial::show(Screen to, int row, int pick) {
  flush();
  slide_.x = 0;
  screen_ = to; row_ = row; pick_ = pick; started_ = false; dirty_ = true;
  refresh();
  if (rolls()) { open_.x = 0; open_.v = 0; } else pop_.x = .92f;
  settleValue();
}
void Dial::openPage(int page) {
  page_ = page;
  if (room_ < (int)home_.rooms.size()) home_.rooms[room_].last = page;
}
void Dial::sleep() {
  control_ = 0;
  onTimer_ = screen_ == Screen::timer;
  if (set_.wake == 1 && !home_.rooms.empty() && home_.rooms[0].favorites) { room_ = 0; page_ = 0; }
  if (set_.wake == 2 && home_.near >= 0 && home_.near < home_.shown()) { room_ = home_.near; page_ = 0; left_.clear(); }
  skyAt_ = now_;
  show(Screen::idle);
}
// The clock doesn't show a device, so whatever dismisses it only wakes the dial.
// The same goes for a ringing timer: that touch stops it.
void Dial::wakeUp() {
  if (ringing()) {
    if (now_ - doneAt_ < kGrace) return;
    timer_.state = timer_.off;
  }
  stir();
  screen_ = counting() && (onTimer_ || lost_) ? Screen::timer : lost_ ? Screen::wait : Screen::device;
  dirty_ = true;
  settleValue();
}

int Dial::speed(int n, bool single) {
  const float ms = (now_ - lastClick_) / (float)std::abs(n);
  const int dir = n > 0 ? 1 : -1;
  pace_ = single || !clicked_ || ms > 300 || dir != direction_ ? 300 : (pace_ + ms) / 2;
  lastClick_ = now_; clicked_ = true; direction_ = dir;
  return quick(pace_);
}

void Dial::turn(int n, bool single) {
  if (!n) return;
  if (push_.down) return;  // pressing the knob can move it a little
  refresh();
  const bool sameTurn = clicked_ && now_ - lastClick_ < kSameTurn;
  const int fast = speed(n, single);
  stir();
  if (screen_ == Screen::wait) return;
  knob_ += n; turn_.to = knob_ * 15; redraw_ = true;
  if (ringing() && sameTurn) return;  // it went off in the middle of a turn
  if (touch_.down && !touch_.dragging) {  // a finger on the glass while turning isn't a tap
    touch_.used = true;
    if (touch_.woke) { touch_.woke = false; onlyWoke_ = true; return; }
  }
  if (resting()) { wakeUp(); onlyWoke_ = true; return; }
  if (onlyWoke_ && sameTurn && !single) return;  // the rest of the spin that woke it
  onlyWoke_ = false;
  auto step = [&](int cur, int last) { int x = std::clamp(cur + n, 0, last); if (x == cur) nudge(n); dirty_ = true; return x; };
  if (isList()) { row_ = step(row_, (int)rows_.size() - 1); return; }
  if (screen_ == Screen::look || isPicker()) { pick_ = step(pick_, choices(screen_) - 1); return; }
  if (screen_ == Screen::link) { nudge(n); return; }
  if (screen_ == Screen::timer) { turnTimer(n, fast); return; }
  if (screen_ == Screen::bright) {
    int b = std::clamp(set_.bright + 5 * n, 10, 100);
    if (b == set_.bright) nudge(n);
    set_.bright = b; dirty_ = true;
    return;
  }
  if (!pages() || cur_.offline) { nudge(n); return; }
  switch (control()) {
    case Control::mode: pick_ = step(pick_ >= 0 ? pick_ : modeRow(), (int)modes_.size() - 1); armedAt_ = now_; return;
    case Control::scene: pick_ = step(std::max(pick_, 0), (int)rows_.size() - 1); started_ = false; return;
    default: turnDevice(n, fast);
  }
}

void Dial::turnDevice(int n, int fast) {
  const Control::Id id = control();
  const auto all = members();
  auto& D = home_.devices;
  const float cur = cur_.type == Type::climate ? value() : std::round(value());
  float next = cur;
  std::vector<Command> out;
  auto each = [&](Command::Kind kind, uint16_t fields, auto apply) {
    for (int i : all) if (apply(D[i])) { hold(i, fields); out.push_back({kind, i, next}); }
  };
  switch (cur_.type) {
    case Type::light:
      if (!cur_.levels) {  // only on and off
        if ((n > 0) == cur_.on) break;
        next = n > 0;
        each(Command::power, fOn, [&](Device& d) { d.on = n > 0; return true; });
        for (auto& c : out) c.on = n > 0;
        sendNow(out);
        value_.x = 0;
        return;
      }
      if (!cur_.on) {
        if (n < 0) break;
        next = 5; value_.x = 0; control_ = 0;
        each(Command::level, fOn | fLevel, [&](Device& d) { d.on = true; if (d.levels) d.level = 5; return true; });
        change(out, 0);
        break;
      }
      if (id == Control::level) {
        next = clampf(cur + fast * n, 1, 100);
        if (next == cur) break;
        // A whole room keeps its balance, and every light still reaches 100%.
        const float c = cur_.level;
        for (int i : all) {
          Device& d = D[i];
          if (!d.on || !d.levels) continue;
          d.level = !cur_.group ? next : clampf(next > c ? d.level + (100 - d.level) * (next - c) / (100 - c) : d.level * next / c, 1, 100);
          hold(i, fLevel);
          out.push_back({Command::level, i, d.level});
        }
      } else if (id == Control::warm) {
        next = clampf(cur + 50 * fast * n, cur_.warmMin, cur_.warmMax);
        if (next != cur) each(Command::warm, fWarm, [&](Device& d) { if (!d.on || !d.hasWarm) return false; d.warm = clampf(next, d.warmMin, d.warmMax); d.colored = false; return true; });
      } else {
        next = clampf(cur + 4 * fast * n, 0, 350);
        if (next != cur) each(Command::color, fColor, [&](Device& d) { d.color = next; d.rich = 100; d.colored = true; return true; });
      }
      if (!out.empty()) change(out, 0);
      break;
    case Type::fan: {
      // Fans take the next speed up from what they're asked for. So always ask rounded down: 17% of 12 speeds would be the third.
      const float st = std::max(1.f, cur_.step);
      const int last = std::max(1, (int)std::lround(100 / st));
      int k = std::clamp((int)std::lround(cur / st) + n, 1, last);
      if (!cur_.on && n < 0) break;
      if (!cur_.on) { k = 1; value_.x = 0; }
      else if (last == 1 && n < 0) { each(Command::power, fOn, [&](Device& d) { d.on = false; return true; }); sendNow(out); return; }
      next = percent(k, st, !all.empty() && nearest_[all[0]]);  // shown the way this fan says it
      if (next == cur && cur_.on) break;
      each(Command::level, fOn | fLevel, [&](Device& d) { d.on = true; d.level = next; return true; });
      for (auto& c : out) c.value = percent(k, st, false);
      change(out, 300);
      break;
    }
    case Type::speaker:
      if (!cur_.on) break;
      next = clampf(cur + (n > 0 ? std::min(fast, 2) : fast) * n, 0, 100);
      if (next != cur) { each(Command::level, fLevel, [&](Device& d) { d.level = next; return true; }); change(out, 0); }
      break;
    case Type::shade:
      if (id == Control::tilt) {
        next = clampf(cur + fast * n, 0, 100);
        if (next != cur) { each(Command::tilt, fTilt, [&](Device& d) { d.tilt = next; return true; }); change(out, 450); }
        break;
      }
      next = cur_.levels ? clampf(cur + fast * n, 0, 100) : n > 0 ? 100 : 0;
      if (next != cur) { each(Command::level, fLevel, [&](Device& d) { d.level = d.levels ? next : next >= 50 ? 100 : 0; d.moving = sign(d.level - d.pos); return true; }); for (auto& c : out) c.value = D[c.index].level; change(out, 450); }
      break;
    case Type::climate: {
      if (!cur_.on) break;
      const float st = cur_.step, gap = st < 1 ? 1 : 2, lo = id == Control::high ? cur_.low + gap : cur_.min, hi = id == Control::low ? cur_.high - gap : cur_.max;
      next = clampf(std::round((cur + n * st) / st) * st, lo, std::max(lo, hi));
      if (next == cur) break;
      Device& d = D[all[0]];
      if (id == Control::temp) { d.temp = next; hold(all[0], fTarget); out.push_back({Command::target, all[0], next}); }
      else { (id == Control::low ? d.low : d.high) = next; hold(all[0], fRange); out.push_back({Command::range, all[0], d.low, d.high}); }
      change(out, 700);
      break;
    }
    default: break;
  }
  if (next == cur) nudge(n);
}

// ---- the timer

const char* Dial::timer() const { return ringing() ? "Done" : timer_.state == timer_.running ? "Running" : timer_.state == timer_.paused ? "Paused" : "Off"; }
std::string Dial::timeLeft() const {
  const int s = (timer_.left + 999) / 1000;
  char text[16];
  if (s >= 3600) std::snprintf(text, sizeof text, "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
  else std::snprintf(text, sizeof text, "%d:%02d", s / 60, s % 60);
  return text;
}
// How full the ring is, in percent
float Dial::timerValue() const { return counting() ? 100.f * timer_.left / timer_.total : 100.f * timerStep(timer_.minutes) / kLongest; }
Device Dial::timerFace() const {
  Device d;
  d.type = Type::timer; d.name = "Timer";
  d.playing = timer_.state == timer_.running; d.idle = !counting();
  return d;
}
void Dial::turnTimer(int n, int fast) {
  if (!counting()) {
    const int step = std::clamp(timerStep(timer_.minutes) + n * fast, 1, kLongest);
    if (step == timerStep(timer_.minutes)) nudge(n);
    timer_.minutes = timerMinutes(step);
  } else {  // whole minutes more or less, but turning never ends it
    const int room = n > 0 ? (timerMinutes(kLongest) * kMinute - timer_.left) / kMinute : (std::max<uint32_t>(timer_.left, 1000) - 1000) / kMinute;
    const int by = std::min(std::abs(n) * fast, room);
    if (!by) { nudge(n); return; }
    timer_.left += (n > 0 ? 1 : -1) * by * (int)kMinute;
    timer_.total = std::max(timer_.total, timer_.left);
  }
  dirty_ = true;
}
void Dial::runTimer(uint32_t ms) {
  if (timer_.state == timer_.running) {
    timer_.left -= std::min(timer_.left, ms - timer_.at);
    if (!timer_.left && progress_ < 0) {  // an update finishes first
      if (screen_ == Screen::bright) backend_.save(set_);
      push_.used = touch_.used = true;  // a finger that is already there doesn't stop it
      show(Screen::timer);
      timer_.state = timer_.done;
      doneAt_ = ms;
      dirty_ = true;
    }
  }
  timer_.at = ms;
  if (!counting()) { leftSeen_.clear(); return; }
  const std::string now = timeLeft();
  const float at = timerValue();
  if (screen_ == Screen::rooms && now != leftSeen_) dirty_ = true;
  if ((screen_ == Screen::timer || screen_ == Screen::idle) && (now != leftSeen_ || std::fabs(at - leftDrawn_) > .12f)) { redraw_ = true; leftDrawn_ = at; }
  leftSeen_ = now;
}

// Another song
void Dial::skip(int direction) {
  flush();
  std::vector<Command> out;
  for (int i : members()) { hold(i, fSkip); out.push_back({Command::skip, i, (float)direction}); }
  skip_.jump(0); skip_.x = direction; redraw_ = true;
  sendNow(out);
}

// Thermostat modes: highlight one, then confirm. Without a confirm it closes unchanged.
void Dial::openModes() {
  control_ = controlsOf(cur_).count - 1; pick_ = modeRow(); armedAt_ = now_;
  open_.x = 0; open_.v = 0; dirty_ = true;
  settleValue();
}

void Dial::press() {
  refresh();
  stir();
  if (screen_ == Screen::wait) return;
  if (resting()) { wakeUp(); return; }
  pop_.x = .93f; redraw_ = true;
  switch (screen_) {
    case Screen::rooms:
      if (row_ == home_.shown()) { if (!counting()) onTimer_ = false; show(Screen::timer); return; }
      if (row_ > home_.shown()) { show(Screen::settings); return; }
      flush();
      room_ = row_; page_ = std::min(home_.rooms[row_].last, std::max(0, pages() - 1)); control_ = 0;
      show(Screen::device);
      return;
    case Screen::here: openPage(row_); control_ = 0; show(Screen::device); return;
    case Screen::timer:
      if (!counting()) timer_.total = timer_.left = timer_.minutes * kMinute;
      timer_.state = timer_.state == timer_.running ? timer_.paused : timer_.running;
      timer_.at = now_; dirty_ = true;
      return;
    case Screen::settings: {
      if (row_ + 1 >= (int)rows_.size()) { message_ = "Restarting"; show(Screen::wait); backend_.restart(); return; }
      const Screen to = kSettings[row_ + (!lights_ && row_ >= settingRow(Screen::glow, true))];
      show(to, 0, rowOfChoice(to));
      return;
    }
    case Screen::device: break;
    default: {
      const Screen from = screen_;
      if (from == Screen::bright) backend_.save(set_);
      else choose(from, from == Screen::color ? colorAt(pick_) : pick_);
      show(Screen::settings, settingRow(from, lights_));
      return;
    }
  }
  if (!pages() || cur_.offline) { nudge(1); return; }
  const auto all = members();
  auto& D = home_.devices;
  std::vector<Command> out;
  switch (cur_.type) {
    case Type::climate: {
      if (control() != Control::mode) { openModes(); return; }
      flush();
      const Mode m = modes_[std::clamp(pick_, 0, (int)modes_.size() - 1)];
      const bool same = m == Mode::off ? !cur_.on : cur_.on && cur_.mode == m;
      Device& d = D[all[0]];
      if (!same) { d.on = m != Mode::off; if (d.on) d.mode = m; hold(all[0], fMode); sendNow({{Command::mode, all[0], 0, 0, d.on, m}}); }
      control_ = 0; pick_ = -1; dirty_ = true;
      settleValue();
      return;
    }
    case Type::shade:
      out_.clear();
      if (cur_.moving) {
        for (int i : all) { Device& d = D[i]; if (!d.moving) continue; d.moving = 0; d.level = std::round(d.pos); hold(i, fStop); out.push_back({Command::stop, i}); }
      } else {
        if (arrived_ && now_ - arrivedAt_ < kArrived && std::find(all.begin(), all.end(), arrivedShade_) != all.end()) return;
        const float to = cur_.level > .5f ? 0 : 100;
        for (int i : all) { Device& d = D[i]; d.level = to; d.moving = sign(to - d.pos); if (!d.moving) continue; hold(i, fLevel); out.push_back({Command::level, i, to}); }
        control_ = 0;
      }
      dirty_ = true;
      sendNow(out);
      return;
    case Type::scenes:
      if (!here()->scenes.empty()) sendNow({{Command::scene, here()->scenes[std::clamp(pick_, 0, (int)here()->scenes.size() - 1)]}});
      started_ = true; startedAt_ = now_;
      return;
    case Type::speaker:
      flush();
      if (!cur_.on) { for (int i : all) { D[i].on = true; D[i].idle = true; hold(i, fOn); out.push_back({Command::power, i, 0, 0, true}); } }
      else for (int i : all) { D[i].playing = !cur_.playing; D[i].idle = false; hold(i, fPlay); out.push_back({Command::play, i, 0, 0, D[i].playing}); }
      sendNow(out);
      return;
    case Type::light: case Type::fan: {
      flush();
      const bool on = !cur_.on;
      for (int i : all) { D[i].on = on; hold(i, fOn); out.push_back({Command::power, i, 0, 0, on}); }
      sendNow(out);
      refresh();
      if (on) { value_.x = 0; value_.v = 0; } else settleValue();
      return;
    }
    default: return;
  }
}

// Tap the top: everything in this room. Hold: all rooms. In settings both go one step back.
void Dial::tapTop() {
  if (resting()) { wakeUp(); return; }
  if (isList()) { turn(-1, true); return; }
  if (screen_ != Screen::device) { hold(); return; }
  stir();
  control_ = 0;
  if (pages()) show(Screen::here, page_);
}
void Dial::hold() {
  stir();
  if (screen_ == Screen::wait) return;
  if (resting()) { wakeUp(); return; }
  if (isSetting()) { if (screen_ == Screen::bright) backend_.save(set_); show(Screen::settings, settingRow(screen_, lights_)); }
  else if (screen_ == Screen::settings) show(Screen::rooms, home_.shown() + 1);
  else if (screen_ == Screen::timer) { if (lost_) show(Screen::wait); else show(Screen::rooms, home_.shown()); }
  else if (screen_ == Screen::rooms) show(Screen::device);
  else { control_ = 0; show(Screen::rooms, room_); }
}
void Dial::swipe(int n) {
  refresh();
  stir();
  if (resting()) { wakeUp(); return; }
  if (screen_ != Screen::device || pages() < 2) { nudge(-n); return; }
  flush();
  int i = page_;
  do i = (i + n + pages()) % pages(); while (i != page_ && resolve(here()->pages[i]).offline);
  if (i == page_) { nudge(-n); return; }
  arrive(i, n);
}
void Dial::arrive(int page, int direction) {
  openPage(page);
  control_ = 0; pick_ = -1; started_ = false; dirty_ = true;
  settleValue();
  if (cur_.type == Type::scenes) { open_.x = 0; open_.v = 0; }
  slide_.x = direction * 110; slide_.v = 0;
}
// Whether the bottom shows icons to pick from, such as brightness, warmth and color, or several buttons.
bool Dial::iconRow() {
  refresh();
  if (screen_ == Screen::timer) return keysOf(timerFace()).count > 1;
  if (screen_ == Screen::device && pages() && cur_.type == Type::speaker) return cur_.on && keysOf(cur_).count > 1;
  const Control::Id id = control();
  return screen_ == Screen::device && pages() && !cur_.offline && controlsOf(cur_).count > 1 && id != Control::mode && !(cur_.moving && id == Control::level);
}
void Dial::tapLow(float x) {
  refresh();
  if (resting()) { wakeUp(); return; }
  if (isList()) { turn(1, true); return; }
  if (x >= 0 && iconRow() && (screen_ == Screen::timer || cur_.type == Type::speaker)) {
    const Keys keys = keysOf(screen_ == Screen::timer ? timerFace() : cur_);
    int near = 0;
    for (int i = 1; i < keys.count; i++) if (std::fabs(x - iconX(i, keys.count)) < std::fabs(x - iconX(near, keys.count))) near = i;
    const Key::Id key = keys.list[near].id;
    if (key != Key::main) stir();
    if (key == Key::cancel) { timer_.state = timer_.off; pop_.x = .93f; dirty_ = true; return; }
    if (key != Key::main) { skip(key == Key::next ? 1 : -1); return; }
  }
  if (screen_ != Screen::device) { press(); return; }
  stir();
  if (cur_.offline || !pages()) return;
  const Control::Id id = control();
  if ((cur_.moving && id == Control::level) || id == Control::mode || id == Control::scene || (cur_.type == Type::speaker && cur_.on)) { press(); return; }
  const Controls c = controlsOf(cur_);
  if (c.count < 2) return;
  int j = (control_ + 1) % c.count;
  if (x >= 0) {
    // The icons are small, so each one gets all the glass around it, out to the edge. The one in use needs no taps and gives some of its own away.
    float best = 9999;
    for (int i = 0; i < c.count; i++) { const float far = std::fabs(x - iconX(i, c.count)) + (i == control_ ? 12 : 0); if (far < best) { best = far; j = i; } }
  }
  if (j == control_) { pop_.x = .97f; redraw_ = true; return; }
  flush();
  if (c.list[j].id == Control::mode) { openModes(); return; }
  control_ = j; pick_ = -1; pop_.x = .95f; dirty_ = true;
  settleValue();
}

// ---- knob and touch

// Pushing the knob pushes on the glass too. One push is one press, so the touch that comes with it doesn't count.
void Dial::knobDown() {
  push_ = {true, touch_.down && touch_.woke, tapped_ && now_ - tappedAt_ < kSamePush, now_};
  touch_.used = true; touch_.dragging = false;
  if (resting()) { wakeUp(); push_.used = true; }
}
void Dial::knobUp() {
  if (!push_.down) return;
  push_.down = false;
  pushed_ = true; pushedAt_ = now_;
  if (!push_.used && !push_.tapped) press();
}
void Dial::touchDown(float x, float y) {
  touch_ = {true, push_.down || (pushed_ && now_ - pushedAt_ < kSamePush), false, false, now_, x, y, x, y, 0};
  if (resting()) { wakeUp(); touch_.used = touch_.woke = true; }
}
void Dial::touchMove(float x, float y) {
  if (!touch_.down || touch_.used) return;
  touch_.x = x; touch_.y = y;
  const float dx = x - touch_.x0, dy = y - touch_.y0;
  if (!touch_.dragging && std::hypot(dx, dy) > 8) touch_.dragging = true;
  if (!touch_.dragging) return;
  stir();
  if (isList()) {
    int n = (int)(-dy / 34) - touch_.rows;
    if (n) { touch_.rows += n; turn(n, true); }
  } else { slide_.x = dx * .73f; slide_.v = 0; redraw_ = true; }
}
void Dial::touchUp() {
  if (!touch_.down) return;
  touch_.down = false;
  if (touch_.woke) { tapped_ = true; tappedAt_ = now_; }
  if (touch_.used) return;
  const float dx = touch_.x - touch_.x0;
  if (touch_.dragging) { if (!isList() && std::fabs(dx) > 24) swipe(dx < 0 ? 1 : -1); return; }
  if (touch_.y0 < 80) tapTop();
  else if (touch_.y0 < (iconRow() ? 162 : 174)) { press(); tapped_ = true; tappedAt_ = now_; }
  else tapLow(touch_.x0);
}

// ---- every frame

bool Dial::tick(uint32_t ms) {
  const float dt = ticked_ ? std::min<uint32_t>(ms - lastTick_, 32) / 1000.f : .016f;
  now_ = lastTick_ = ms;
  if (!ticked_) { ticked_ = true; lastInput_ = ms; sentAt_ = ms - 10000; }

  for (auto* p : {&push_.down, &touch_.down}) {
    bool knob = p == &push_.down;
    if (!*p || (knob ? push_.used : touch_.used || touch_.dragging) || ms - (knob ? push_.at : touch_.at) < kHold) continue;
    (knob ? push_.used : touch_.used) = true;
    hold();
  }
  if (!out_.empty() && (int32_t)(ms - due_) >= 0) flush();
  runTimer(ms);
  expire();
  refresh();
  if (screen_ == Screen::device && control() == Control::mode && ms - armedAt_ > kModes) { pop_.x = .96f; control_ = 0; pick_ = -1; dirty_ = true; settleValue(); }
  if (started_ && ms - startedAt_ > kStarted) { started_ = false; pop_.x = .97f; redraw_ = true; }
  if (cur_.moving || push_.down || touch_.down) lastInput_ = ms;
  const uint32_t rest = kRestTime[set_.rest];
  if (ms - lastInput_ > (rest ? rest : kLeft)) used_ = false;
  const bool waits = screen_ == Screen::wait && (!counting() || progress_ >= 0);
  if (!resting() && !waits && rest && ms - lastInput_ > rest) sleep();
  refresh();

  // The colors already change while turning through the list, before one is chosen.
  const Theme to = theme(screen_ == Screen::color ? colorAt(std::max(0, pick_)) : set_.color);
  if (to != to_) { from_ = shown_; to_ = to; recolored_ = 0; }
  if (recolored_ < 1) { recolored_ = std::min(1.f, recolored_ + dt / .22f); shown_ = recolored_ < 1 ? blend(from_, to_, recolored_) : to_; redraw_ = true; }

  // The logo's colors move while someone uses the dial, and slow down to a stop after that. They get fewer pictures, like the weather.
  const bool moving = shown_.prim.hi >> 24 && (screen_ == Screen::wait || ringing() || ms - lastInput_ < 1500);
  flowing_ += ((moving ? 1.f : 0.f) - flowing_) * std::min(1.f, dt / (moving ? .2f : .7f));
  const int flowed = (int)(flow_ * 30);
  if (shown_.prim.hi >> 24 && flowing_ > .02f) flow_ = std::fmod(flow_ + dt * flowing_, 3600.f);
  const bool flows = (int)(flow_ * 30) != flowed;

  const bool roll = rolls();
  value_.damping = roll ? .8f : .6f; value_.stiffness = roll ? 380 : 800;
  value_.to = value();
  bool busy = false;
  if (screen_ == Screen::wait && progress_ < 0) { busy = true; turn_.x += 120 * dt; turn_.to = turn_.x; }
  if (cur_.moving) { pos_.to = cur_.pos; busy |= pos_.step(dt, .05f); } else pos_.jump(cur_.pos);
  busy |= value_.step(dt, roll || value_.to < 6 ? .002f : .05f);
  busy |= turn_.step(dt, .05f);
  if (!touch_.dragging || !touch_.down) busy |= slide_.step(dt, .05f);
  busy |= pop_.step(dt, .002f);
  busy |= open_.step(dt, .002f);
  busy |= skip_.step(dt, .01f);
  // At night the resting screen dims slowly, and is bright again at the first touch. A dial that waits for the home rests too.
  const bool night = dark_ && set_.night < 2 && (ringing() ? ms - doneAt_ > kRing : screen_ == Screen::idle || (screen_ == Screen::wait && ms - lastInput_ > 60000));
  const bool timed = counting() || ringing();  // a timer stays readable
  const float light = !night ? set_.bright : set_.night == 1 && !timed ? 0 : std::max(5.f, set_.bright * .18f);
  light_ = light_ < 0 || std::fabs(light - light_) < .4f ? light : light_ + (light - light_) * std::min(1.f, dt / (light < light_ && night ? .5f : .05f));
  // The weather may move for hours, so it gets fewer pictures.
  const bool drift = (ringing() ? ms - doneAt_ < kRing + 100 : screen_ == Screen::idle && !counting() && light_ > 0 && moves(weather_)) && ms - movedAt_ >= kDrift;
  if (drift) movedAt_ = ms;
  const bool out = busy || redraw_ || drift || flows;
  redraw_ = busy;  // one more frame after everything has settled
  return out;
}

void Dial::draw(Canvas& c) {
  refresh();
  View v;
  v.look = (Look)(screen_ == Screen::look ? pick_ : set_.look);
  v.theme = shown_; v.flow = screen_ == Screen::wait ? flow_ : (int)(flow_ * 30) / 30.f;
  v.dev = &cur_; v.control = control_;
  v.at = value_.x; v.value = value(); v.pos = pos_.x; v.turn = turn_.x; v.open = open_.x;
  v.rows = &rows_; v.failed = failed(); v.started = started_;
  v.pages = pages(); v.page = page_; v.skip = skip_.x;
  Device sample;
  switch (screen_) {
    case Screen::device: if (!pages()) { v.kind = View::wait; v.title = "No devices yet"; v.turn = 0; } break;
    case Screen::timer:
      sample = timerFace();
      v.dev = &sample; v.control = 0; v.pages = 0; v.failed = false;
      if (ringing()) { v.kind = View::alarm; v.shown = now_ - doneAt_; break; }
      if (counting()) v.count = timeLeft();
      else if (timer_.minutes < 60) v.count = std::to_string(timer_.minutes);
      else { char s[8]; std::snprintf(s, sizeof s, "%d:%02d", timer_.minutes / 60, timer_.minutes % 60); v.count = s; }
      break;
    case Screen::idle:
      if (counting()) { sample = timerFace(); v.dev = &sample; v.count = timeLeft(); }
      v.kind = View::idle; v.title = time_; v.weather = weather_; v.ms = now_; v.shown = now_ - skyAt_; break;
    case Screen::wait: v.kind = View::wait; v.title = message_; v.progress = progress_; break;
    case Screen::rooms: v.kind = View::list; v.title = "Rooms"; break;
    case Screen::settings: v.kind = View::list; v.title = "Settings"; break;
    case Screen::here: v.kind = View::list; v.title = here() ? here()->name : ""; break;
    case Screen::link: v.kind = View::link; break;
    case Screen::look: case Screen::bright:
      sample.room = screen_ == Screen::look ? "Look" : "Settings";
      sample.name = screen_ == Screen::look ? kLooks[pick_] : "Brightness";
      sample.type = screen_ == Screen::look ? Type::fan : Type::setting;  // a light would keep its own color
      sample.level = value();
      v.dev = &sample; v.control = 0; v.confirm = true; v.failed = false;
      v.pages = screen_ == Screen::look ? 3 : 0; v.page = std::max(0, pick_);
      break;
    default: v.kind = View::pick; break;
  }
  c.begin();
  c.slide = slide_.x; c.zoom = pop_.x; c.fade = clampf(1 - std::fabs(slide_.x) / 130, 0, 1);
  dial::draw(c, v);
}

// How bright the timer's flash is right now, from 0 to 1.
float Dial::flash() const {
  const float t = (now_ - doneAt_) / 1000.f;
  return t * 1000 > kRing ? 0 : std::pow(std::fabs(std::sin(t * 3.6f)), 2.f);
}
int Dial::backlight() const {
  const float dim = !lights_ && ringing() && now_ - doneAt_ <= kRing ? .15f + .85f * flash() : 1;
  return (int)(light_ * dim + .5f);
}
Glow Dial::glow() const {
  if (!lights_) return {0, 0};
  const Rgb own = to_ == kStandard ? 0xa8c7fa : shown_.glow;
  if (screen_ == Screen::glow) return {own, kGlowLevel[std::max(0, pick_)]};
  if (screen_ == Screen::color) return {own, kGlowLevel[set_.glow]};
  if (ringing()) return {own, flash() * kGlowLevel[set_.glow]};
  if (screen_ == Screen::timer || (screen_ == Screen::idle && counting())) {
    const bool night = dark_ && set_.night < 2 && screen_ == Screen::idle;
    return {own, (timer_.state == timer_.paused ? .3f : .8f) * (night ? .3f : 1) * kGlowLevel[set_.glow], value_.x / 20};
  }
  Glow g = glowOf(cur_, shown_);
  g.strength = screen_ == Screen::idle || screen_ == Screen::wait || !pages() || cur_.offline ? 0 : g.strength * kGlowLevel[set_.glow];
  return g;
}

}  // namespace dial
