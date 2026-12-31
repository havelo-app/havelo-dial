#include "view.h"
#include "weather.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace dial {
namespace {

// Havelo's dark colors. The last two are the dial's theme, see draw().
Pal kPal[] = {
    {0x9aa0a6, 0x131314, 0x37393b, 0x37393b, 0x282a2c},  // off
    {0xffe082, 0x2b2100, 0x5c4d21, 0x706036, 0x3a3219},  // amber
    {0xffb59b, 0x3a1b0d, 0x5d4035, 0x7d5647, 0x282a2c},  // heat
    {0x9ccaff, 0x13245e, 0x424f63, 0x5c6d82, 0x282a2c},  // cool
    kStandard.blue, kStandard.prim,
};
const Pal& pal(Tone t) { return kPal[(int)t]; }
constexpr Rgb kInk = 0xe3e3e3, kMute = 0x9aa0a6, kError = 0xf2b8b5, kWhite = 0xffffff, kDark = 0x131314, kSurface = 0x1e1f20, kTrack = 0x37393b;
constexpr float A0 = -138, A1 = 138;

V2 onRing(float r, float a) { a = (a - 90) * kRad; return {120 + r * std::cos(a), 120 + r * std::sin(a)}; }
float wide(const std::string& s, float z) { return Canvas::width(s, z, 600); }
std::string whole(float v) { return std::to_string((int)std::lround(v)); }
int letters(const std::string& s) { int n = 0; for (uint8_t c : s) n += (c & 0xC0) != 0x80; return n; }

float sizeFor(const std::string& s, float room, std::initializer_list<float> sizes) {
  for (float z : sizes) if (wide(s, z) <= room) return z;
  return *(sizes.end() - 1);
}
// A long name on two lines, broken between words, at the largest size that fits both.
struct Two { std::string a, b; float size; };
Two twoLines(const std::string& s, float roomA, float roomB, std::initializer_list<float> sizes) {
  Two out;
  for (float z : sizes) {
    size_t cut = s.find(' ');
    while (cut != std::string::npos) {
      size_t next = s.find(' ', cut + 1);
      if (wide(s.substr(0, next), z) > roomA || next == std::string::npos) break;
      cut = next;
    }
    std::string a = s.substr(0, cut), b = cut == std::string::npos ? "" : s.substr(cut + 1);
    out = {Canvas::fit(a, roomA, z), Canvas::fit(b, roomB, z), z};
    if (wide(a, z) <= roomA && wide(b, z) <= roomB) break;
  }
  return out;
}

Tone toneOf(const Device& d, Control::Id c) {
  switch (d.type) {
    case Type::setting: case Type::scenes: return Tone::prim;
    case Type::timer: return d.playing || d.idle ? Tone::prim : Tone::off;
    case Type::speaker: return d.playing && d.on ? Tone::prim : Tone::off;
    case Type::fan: return d.on ? Tone::blue : Tone::off;
    case Type::light: return d.on ? Tone::amber : Tone::off;
    case Type::shade: return Tone::blue;
    case Type::climate: break;
  }
  if (!d.on || d.mode == Mode::off) return Tone::off;
  return d.mode == Mode::cool || c == Control::high ? Tone::cool : Tone::heat;
}
Icon iconOf(Type t) {
  switch (t) {
    case Type::light: return Icon::bulb;
    case Type::shade: return Icon::shade;
    case Type::climate: return Icon::thermo;
    case Type::fan: return Icon::fan;
    case Type::speaker: return Icon::speaker;
    case Type::timer: return Icon::timer;
    default: return Icon::cog;
  }
}

class Painter {
 public:
  Painter(Canvas& canvas, const View& view) : c(canvas), s(view) {}
  void paint() {
    const bool turning = s.kind == View::wait && s.progress < 0, page = s.kind == View::device;
    c.field = {s.kind == View::idle || (s.kind == View::wait && !turning) || (page && s.look == Look::ring && s.dev->type != Type::scenes), s.flow};
    if (page && s.look == Look::shape) { c.field.y = 110; c.field.size = 1.75f; }
    if (turning) c.field.size = 1.05f;
    switch (s.kind) {
      case View::wait:
        if (s.progress >= 0) {
          const float done = clampf(s.progress, 0, 100), to = A0 + (A1 - A0) * done / 100;
          const float end = std::max(to, A0 + 10.5f), rest = end + 13;  // a gap between what is done and what isn't
          c.ring(A0, done < 100 ? end : A1, 100, 118, 9, 9, pal(Tone::prim).hi);
          if (rest < A1 - 10.5f) { c.ring(rest, A1, 100, 118, 9, 9, kTrack); const float a = (A1 - 5) * kRad; c.dot(120 + 109 * std::sin(a), 120 - 109 * std::cos(a), 2.5f, pal(Tone::prim).hi); }
          c.text(s.title, 120, 84, 17, kInk, 650);
          c.big(std::to_string((int)done), "%", 120, 146, 64, kInk, 700, 100);
          return;
        }
        if (const size_t cut = s.title.find('\n'); cut != std::string::npos) {  // something to do, on two lines
          c.blob(30, 7, .14f, s.turn, 88, pal(Tone::prim).hi);
          c.text(s.title.substr(0, cut), 120, 158, 20, kInk, 650);
          c.text(s.title.substr(cut + 1), 120, 184, 15, kMute, 500);
          return;
        }
        if (pal(Tone::prim).hi >> 24) c.loader(120, 112, 42, s.flow, pal(Tone::prim).hi);
        else c.blob(34, 7, .14f, s.turn, 120, pal(Tone::prim).hi);
        c.text(s.title, 120, 182, 17, kInk, 500);
        return;
      case View::idle: idle(); return;
      case View::list: list(); return;
      case View::pick: picker(false); okPill(); return;
      case View::alarm: alarm(); return;
      case View::link:
        account(Icon::wifi, "Wi-Fi", 60);
        account(Icon::ha, "Home Assistant", 116);
        okPill();
        return;
      case View::device: break;
    }
    device();
  }

 private:
  Canvas& c;
  const View& s;

  void okPill(Icon i = Icon::check, float r = 21, bool dark = false) {
    c.box(86, 178, 68, 42, r, dark ? kDark : pal(Tone::prim).hi);
    c.icon(i, 120, 199, 24, dark ? pal(Tone::prim).hi : pal(Tone::prim).on);
  }
  void account(Icon i, const char* name, float y) {
    c.box(24, y, 192, 52, 26, kSurface);
    c.icon(i, 50, y + 26, 24, pal(Tone::prim).hi);
    c.text(name, 74, y + 23, 16, kInk, 600, Align::left);
    c.text("Connected", 74, y + 41, 15, pal(Tone::prim).text(), 450, Align::left);
  }
  void pager() {
    const int n = s.pages, m = std::min(n, 7), a = std::clamp(s.page - 3, 0, n - m);
    if (n < 2) return;
    const float gap = 9;
    float x = 120 - ((m - 1) * gap + 12) / 2;
    for (int i = a; i < a + m; i++) {
      bool on = i == s.page, more = (i == a && a > 0) || (i == a + m - 1 && a + m < n);
      if (on) c.box(x, 226.5f, 12, 5, 2.5f, kInk);
      else c.dot(x + 2.5f, 229, more ? 1.5f : 2.5f, 0x5f6368);
      x += on ? gap + 7 : gap;
    }
  }
  void scrollMark(int n, float at) {
    float span = std::min(60, n * 12), a0 = 90 - span / 2, a = a0 + span * clampf(at, 0, n - 1) / n;
    c.ring(a0, a0 + span, 113, 117, 2, 2, kTrack);
    c.ring(a, a + span / n, 113, 117, 2, 2, kInk);
  }

  // The timer is done. It rings without a sound: the shape beats and the clock in it shakes, until it calms down.
  void alarm() {
    const float t = s.shown / 1000.f, calm = clampf(120 - t, 0, 1), beat = std::pow(std::fabs(std::sin(t * 3.6f)), 3.f) * calm;
    c.blob(63 + 7 * beat, 8, .1f, t * 24 * (calm > 0 ? 1 : 0), 98, pal(Tone::prim).hi);
    c.icon(Icon::timer, 120, 83, 50, pal(Tone::prim).on, 1, std::sin(t * 42) * 13 * clampf(std::sin(t * 3.6f), 0, 1) * calm);
    c.text("Done", 120, 131, 22, pal(Tone::prim).on, 650);
    okPill();
  }

  // With a timer on, the resting dial shows what is left of it. The time of day is below.
  void countdown() {
    const Pal& p = pal(s.dev->playing ? Tone::prim : Tone::off);
    const float to = along(s.at / 100);
    c.ring(A0, A1, 108, 115, 3.5f, 3.5f, kTrack);
    c.ring(A0, std::max(to, A0 + 4), 108, 115, 3.5f, 3.5f, p.hi);
    c.icon(s.dev->playing ? Icon::timer : Icon::pause, 120, 66, 26, p.hi);
    c.big(s.count, "", 120, 144, s.count.size() > 5 ? 46 : 64, s.dev->playing ? kInk : p.hi, 300, 100);
    c.text(s.title, 120, 184, 22, kMute, 500);
  }

  void idle() {
    if (!s.count.empty()) { countdown(); return; }
    const Device& d = *s.dev;
    float level = !d.on || d.type == Type::climate || d.type == Type::scenes || (d.type == Type::speaker && !d.playing) ? 0 : d.level;
    if (level > 2) c.ring(A0, A0 + (A1 - A0) * level / 100, 110, 115, 2.5f, 2.5f, pal(toneOf(d, Control::level)).mid);
    drawClock(c, s.title, s.weather, s.ms, s.shown);
  }

  // The middle row is large. Rows ease between sizes as the list moves.
  void list() {
    static const float K[7][3] = {{-44, 40, 120}, {6, 40, 120}, {56, 44, 166}, {120, 68, 212}, {184, 44, 166}, {234, 40, 120}, {284, 40, 120}};
    const float open = s.open, fan = clampf(open, 0, 1.2f), at = s.at;
    const auto& rows = *s.rows;
    const int n = rows.size();
    if (!s.title.empty() && at < 1.5f)
      c.text(Canvas::fit(s.title, 150, 17), 120, 120 + (62 - at * 66 - 120) * (.6f + .4f * fan), 17, kInk, 600, Align::center,
             clampf(open * 1.5f - .4f, 0, 1) * clampf(1 - at * .9f, 0, 1));
    for (int j = std::max(0, (int)at - 3); j < std::min(n, (int)at + 5); j++) {
      const float k = j - at;
      if (std::fabs(k) >= 2.9f) continue;
      const Row& e = rows[j];
      const int m = (int)std::floor(k) + 3;
      const float u = k - std::floor(k);
      auto L = [&](int q) { return K[m][q] + (K[std::min(m + 1, 6)][q] - K[m][q]) * u; };
      const float h = L(1), w = L(2), near = clampf(1 - std::fabs(k), 0, 1), ease = near * near * (3 - 2 * near);
      const Pal& q = pal(e.tone);
      const Rgb hi = e.tone == Tone::off ? 0xc4c7c5 : q.hi;
      const float y = 120 + (L(0) - 120) * (.6f + .4f * fan), al = clampf(open * 1.5f - std::fabs(k) * .25f * (1 - clampf(open, 0, 1)), 0, 1);
      c.box(120 - w / 2, y - h / 2, w, h, h / 2 - 8 * near, mix(kSurface, q.box, ease), al);
      c.icon(e.icon, 120 - w / 2 + 27 + 3 * near, y, 20 + 6 * near, mix(kMute, hi, ease), al);
      const float x = 120 - w / 2 + 46 + 8 * near;
      if (near > .6f && wide(e.title, 16) > 150) {
        Two t = twoLines(e.title, 146, 146, {15, 14});
        float o = al * clampf((near - .6f) * 4, 0, 1);
        c.text(t.a, x, y - 4, t.size, kWhite, 600, Align::left, o);
        c.text(t.b, x, y + 14, t.size, kWhite, 600, Align::left, o);
        continue;
      }
      const float sub = e.under.empty() ? 0 : clampf((near - .5f) * 2, 0, 1), zs = sizeFor(e.title, w - 62, {18, 17, 16}), z = 15 + (zs - 15) * near;
      c.text(Canvas::fit(e.title, w - (std::fabs(k) < .5f ? 62 : 58), z), x, y + 5 - 8 * sub, z, mix(kInk, kWhite, ease), 500 + 100 * near, Align::left, al);
      if (sub > .02f) c.text(Canvas::fit(e.under, 150, 14), x, y + 17, 15, e.tone == Tone::off ? hi : q.text(), 450, Align::left, sub * al);
    }
    scrollMark(n, at);
  }

  void picker(bool heading) {
    static const float Y[7] = {18, 38, 65, 113, 163, 186, 200};
    const auto& rows = *s.rows;
    const float open = s.open, at = s.at;
    const int last = rows.size() - 1;
    auto size1 = [](const Row& e) { int n = letters(e.title); return n > 11 ? 18.f : n > 6 ? 22.f : 26.f; };
    auto width1 = [&](const Row& e) { return std::max(148.f, wide(e.title, size1(e)) + (e.icon != Icon::none ? 36 : 0) + 44); };
    auto ink = [](const Row& e) { return e.tone == Tone::off ? kInk : pal(e.tone).text(); };
    auto back = [](const Row& e) { return e.tone == Tone::off ? pal(Tone::off).box : pal(e.tone).box; };
    const float c0 = clampf(at, 0, last), u = c0 - std::floor(c0);
    const Row &lo = rows[(int)c0], &hi = rows[std::min((int)c0 + 1, last)];
    const float w = std::min(224.f, width1(lo) + (width1(hi) - width1(lo)) * u) * (.7f + .3f * clampf(open, 0, 1.1f));
    c.box(120 - w / 2, 82, w, 62, 31, mix(back(lo), back(hi), u), clampf(open * 2, 0, 1));
    for (int j = 0; j <= last; j++) {
      const float k = j - at;
      if (std::fabs(k) >= 2.9f) continue;
      const Row& e = rows[j];
      const int m = (int)std::floor(k) + 3;
      const float f = k - std::floor(k), y0 = Y[m] + (Y[std::min(m + 1, 6)] - Y[m]) * f, near = clampf(1 - std::fabs(k), 0, 1);
      const float z = (k < -1 ? 17 + 3 * (k + 1) : 17) + (size1(e) - 17) * near;
      float al = clampf((k > 1 ? 1 - (k - 1) * 2.5f : k < -2 ? 3 + k : 1) * clampf(open * 1.6f - .3f * std::fabs(k), 0, 1), 0, 1);
      if (heading && k < 0) al *= clampf(1 + k * 2.5f, 0, 1);
      if (al < .03f) continue;
      const float y = 113 + (y0 - 113) * (.6f + .4f * clampf(open, 0, 1.2f)), shift = e.icon != Icon::none ? 36 * near : 0;
      if (shift > 0 && near > .65f) c.icon(e.icon, 120 - (wide(e.title, z) + shift) / 2 + 14, y, 28 * near, ink(e), clampf((near - .65f) * 3.5f, 0, 1) * al);
      c.text(e.title, 120 + shift / 2, y + z * .35f, z, mix(kMute, ink(e), near), 500 + 100 * near, Align::center, al);
    }
  }

  // ---- a device

  Controls ctls;
  Control::Id ct = Control::level;
  bool off = false, moving = false, play = false, low = false;
  Pal q{};
  float f = 0, real = 0, size = 0, weight = 640, wideness = 104;
  std::string big, unit, note;

  void bottom(Rgb ink, Rgb back, Rgb sel) {
    const Device& d = *s.dev;
    if (s.confirm) { okPill(Icon::check, 21, s.look == Look::fill); return; }
    if (moving) { c.box(86, 178, 68, 42, 15, kInk); c.icon(Icon::stop, 120, 199, 24, kDark); return; }
    if (play) {
      bool dark = s.look == Look::fill;
      const Keys keys = keysOf(d);
      if (keys.count > 1) {
        const float w = keys.count * 36 + 6;
        c.box(120 - w / 2, 178, w, 42, 21, back);
        for (int i = 0; i < keys.count; i++) {
          const Key& k = keys.list[i];
          const float x = iconX(i, keys.count), way = k.id == Key::next ? s.skip : k.id == Key::previous ? -s.skip : 0;
          if (k.id == Key::main) c.box(x - 18, 181, 36, 36, d.playing ? 12 : 18, pal(Tone::prim).hi);
          else if (way > 0) c.box(x - 18, 181, 36, 36, 18, pal(Tone::prim).box, clampf(way * 1.6f, 0, 1));
          c.icon(k.icon, x + 5 * std::max(way, 0.f) * (k.id == Key::next ? 1 : -1), 199, k.id == Key::main ? 22 : 24, k.id == Key::main ? pal(Tone::prim).on : way > 0 ? mix(ink, pal(Tone::prim).hi, clampf(way * 1.6f, 0, 1)) : ink);
        }
        return;
      }
      c.box(86, 178, 68, 42, d.playing ? 15 : 21, dark ? kDark : pal(Tone::prim).hi);
      c.icon(d.playing ? Icon::pause : Icon::play, 120, 199, 24, dark ? pal(Tone::prim).hi : pal(Tone::prim).on);
      return;
    }
    if (ctls.count < 2 || d.offline) return;
    const float w = ctls.count * 36 + 6;
    c.box(120 - w / 2, 178, w, 42, 21, back);
    for (int i = 0; i < ctls.count; i++) {
      const float x = iconX(i, ctls.count);
      if (i == s.control) c.box(x - 18, 181, 36, 36, 18, sel);
      c.icon(ctls.list[i].icon, x, 199, 20, i == s.control ? q.hi : ink);
    }
  }

  void device() {
    const Device& d = *s.dev;
    ctls = controlsOf(d);
    ct = !d.offline && s.control < ctls.count ? ctls.list[s.control].id : d.type == Type::climate ? Control::temp : d.type == Type::scenes ? Control::scene : Control::level;
    if (ct == Control::mode) { picker(false); okPill(); return; }
    if (d.type == Type::scenes) { scenes(d); return; }

    off = d.offline || !d.on;
    q = d.offline ? pal(Tone::off) : pal(toneOf(d, ct));
    moving = d.moving && ct == Control::level && !d.offline;
    const bool lamp = d.type == Type::light || d.type == Type::fan || d.type == Type::speaker;
    const float v = s.at, nv = s.value;
    if (ct == Control::warm) { f = (v - d.warmMin) / (d.warmMax - d.warmMin); big = whole(std::lround(nv / 50) * 50); unit = "K"; }
    else if (ct == Control::color) f = v / 360;
    else if (d.type == Type::timer) { f = v / 100; big = s.count; }
    else if (d.type == Type::climate) { f = (v - d.min) / (d.max - d.min); big = degrees(d, nv); unit = "°"; wideness = 112; }
    else {
      f = v / 100; big = whole(nv); unit = "%";
      if (lamp) { weight = 380 + 420 * clampf(f, 0, 1); wideness = 82 + 44 * clampf(f, 0, 1); }
      if (!d.levels && d.type != Type::shade) { big = "On"; unit = ""; }
    }
    f = clampf(f, 0, 1);
    if (off) { big = d.offline ? "" : "Off"; unit = ""; weight = 500; wideness = 100; }
    if (d.type == Type::shade && ct == Control::level && !d.moving && !d.offline) {
      if (nv <= .5f) { big = "Closed"; unit = ""; }
      if (nv >= 99.5f) { big = "Open"; unit = ""; }
    }
    real = moving ? clampf(s.pos / 100, 0, 1) : f;
    if (s.failed) note = "No response";
    else if (d.offline) note = "Unavailable";
    else if (moving) note = d.moving > 0 ? "Opening" : "Closing";
    else if (d.type == Type::climate) note = degrees(d, d.now) + "° now";
    else if (off) note = "";
    else if (d.type == Type::timer) note = d.idle ? (big.find(':') == std::string::npos ? "Minutes" : "Hours") : d.playing ? "" : "Paused";
    else if (d.type == Type::shade) note = ct == Control::tilt ? "Tilt" : nv > .5f && nv < 99.5f ? "Open" : "";
    else if (d.type == Type::speaker) note = s.look == Look::shape ? "" : d.playing ? Canvas::fit(d.title, s.look == Look::fill ? 180 : 150, 15) : d.idle ? "Idle" : "Paused";
    else if (d.group && ct == Control::level) note = d.active < d.count ? std::to_string(d.active) + " of " + std::to_string(d.count) + " on" : std::to_string(d.count) + " lights on";
    else if (ctls.count > 1) note = ctls.list[s.control].label;

    const int L = big.size();
    const bool isOff = big == "Off";
    size = L > 5 ? (s.look == Look::shape ? 34 : 40) : L > 3 ? (s.look == Look::shape ? 42 : s.look == Look::ring ? 48 : 52)
         : L > 2 && !isOff ? (s.look == Look::fill ? 70 : 56) : s.look == Look::fill ? 84 : s.look == Look::shape ? 60 : 70;
    if (L == 3 && !isOff) wideness = std::min(wideness, 108.f);
    if (d.type == Type::timer && L > 3) size = s.look == Look::shape ? (L > 5 ? 34 : 44) : L > 5 ? 44 : 60;
    play = (d.type == Type::speaker || d.type == Type::timer) && !off;
    low = (ctls.count > 1 || moving || s.confirm || play) && !d.offline;
    if (s.look == Look::ring) ring(d);
    else if (s.look == Look::fill) fill(d);
    else shape(d, lamp);
    pager();
  }

  void scenes(const Device& d) {
    if (s.look == Look::shape) c.curved(Canvas::fit(d.room, 140, 15), "Scenes", kMute, kInk);
    else {
      float z = sizeFor(d.room, 100, {14, 13, 12});
      c.text(Canvas::fit(d.room, 100, z), 120, 53, z, kMute, 500);
      c.text("Scenes", 120, 73, 16, kInk, 600);
    }
    picker(true);
    okPill(s.started ? Icon::check : Icon::play, s.started ? 15 : 21);
    if (s.rows->size() > 1) scrollMark(s.rows->size(), s.at);
    pager();
  }

  static float along(float a) { return A0 + (A1 - A0) * clampf(a, 0, 1); }
  void mark(float a, Rgb color) { c.ring(a - 1.45f, a + 1.45f, 88, 118, 2.5f, 2.5f, color); }
  void spot(float a, float r, Rgb color) { V2 p = onRing(105, a); c.dot(p.x, p.y, r, color); }

  void ring(const Device& d) {
    const float ri = 95, ro = 115, g = 4.8f, a = along(f);
    auto arc = [&](float from, float to, float c0, float c1, Rgb color, float alpha = 1) { c.ring(from, to, ri, ro, c0, c1, color, alpha); };
    if (ct == Control::warm || ct == Control::color) {
      const int n = 132;
      auto cut = [&](int i) { return i == 0 ? A0 : i == n ? A1 : A0 + 7 + (A1 - A0 - 14) * (i - 1) / (n - 2); };
      for (int i = 0; i < n; i++) {
        const float x0 = cut(i), x1 = cut(i + 1), m = ((x0 + x1) / 2 - A0) / (A1 - A0), c0 = i ? 0 : 10, c1 = i == n - 1 ? 10 : 0, e = i == n - 1 ? 0 : .5f;
        const Rgb color = ct == Control::warm ? kelvin(d.warmMin + (d.warmMax - d.warmMin) * m) : hue(360 * m);
        if (x1 <= a - g || x0 >= a + g) arc(x0, x1 + (x1 + e > a - g && x0 < a ? 0 : e), c0, c1, color);
        else { if (x0 < a - g) arc(x0, a - g, c0, 0, color); if (x1 > a + g) arc(a + g, x1 + e, 0, c1, color); }
      }
      mark(a, kWhite);
      if (ct == Control::color) c.blob(s.failed ? 31 : 38, 9, .07f, f * 360, s.failed ? 115 : 124, hue(s.at, d.rich));
    } else if (d.type == Type::climate) {
      auto T = [&](float t) { return (t - d.min) / (d.max - d.min); };
      const float here = along(T(d.now));
      if (ct == Control::low || ct == Control::high) {
        const bool isLow = ct == Control::low;
        const float la = along(isLow ? f : T(d.low)), ha = along(isLow ? T(d.high) : f);
        const Rgb hot = pal(Tone::heat).hi, cold = pal(Tone::cool).hi;
        arc(A0, la - g, 10, 3, hot, isLow ? 1 : .55f);
        arc(la + g, ha - g, 3, 3, pal(Tone::off).rail);
        arc(ha + g, A1, 3, 10, cold, isLow ? .55f : 1);
        mark(la, isLow ? kWhite : hot);
        mark(ha, isLow ? cold : kWhite);
        spot(here, 4.5f, kInk);
      } else if (off) {
        arc(A0, A1, 10, 10, q.rail);
        if (!d.offline) spot(here, 4.5f, kMute);
      } else {
        const float lo = std::min(a, here), hi = std::max(a, here);
        if ((d.mode == Mode::heat ? a > here : a < here) && hi - lo > g) {
          const bool up = a > here;
          arc(A0, up ? lo - 2 : lo - g, 10, 3, q.rail);
          arc(up ? lo + 2 : lo + g, up ? hi - g : hi - 2, 3, 3, q.hi);
          arc(up ? hi + g : hi + 2, A1, 3, 10, q.rail);
        } else {
          arc(A0, a - g, 10, 3, q.rail);
          arc(a + g, A1, 3, 10, q.rail);
          if (std::fabs(a - here) > g + 3) spot(here, 4.5f, kMute);
        }
        mark(a, kWhite);
      }
    } else if (off) {
      arc(A0, A1, 10, 10, q.rail);
      if (!d.offline && f > 0 && d.levels) spot(a, 3.5f, kMute);
    } else {
      if (moving) {
        const float r = along(real), lo = std::min(a, r), hi = std::max(a, r);
        const bool up = a > r;
        arc(A0, up ? lo - 1 : lo - g, 10, 3, q.hi);
        arc(up ? lo + 2 : lo + g, up ? hi - g : hi - 1, 3, 3, up ? q.mid : q.hi, up ? 1 : .45f);
        arc(up ? hi + g : hi + 2, A1, 3, 10, q.rail);
      } else {
        arc(A0, a - g, 10, 3, q.hi);
        arc(a + g, A1, 3, 10, q.rail);
        if (d.type == Type::fan && d.step >= 5)  // more speeds than that would be a row of dots
          for (float p = d.step; p < 99; p += d.step) { float x = along(p / 100); if (std::fabs(x - a) > g + 3) spot(x, 2.5f, x < a ? q.on : q.hi); }
        if (a < A1 - 13) spot(A1 - 5.4f, 2.5f, q.hi);
      }
      mark(a, kWhite);
    }

    // The widths are what fits inside the ring at each height.
    const float nz = sizeFor(d.name, 138, {16, 15, 14});
    const bool two = wide(d.name, nz) > 138;
    if (two) {
      Two t = twoLines(d.name, 113, 143, {15, 14, 13});
      c.text(t.a, 120, 60, t.size, kInk, 600);
      c.text(t.b, 120, 63 + t.size, t.size, kInk, 600);
    } else {
      if (!d.room.empty()) { float z = sizeFor(d.room, 100, {14, 13, 12}); c.text(Canvas::fit(d.room, 100, z), 120, 53, z, kMute, 500); }
      else c.icon(iconOf(d.type), 120, 45, 20, off ? kMute : q.hi);
      c.text(d.name, 120, 73, nz, kInk, 600);
    }
    const bool up = low || d.offline;
    const float z = up && two ? std::min(size, 58.f) : size;  // a two-line name needs the room
    if (!big.empty()) c.big(big, unit, 120, (up ? 138 + (z < size ? 2 : 0) : 148) - (70 - z) * .3f, z, off ? kMute : kInk, weight, wideness);
    if (d.offline) c.icon(Icon::nowifi, 120, 118, 40, kMute);
    if (!note.empty() && (ct != Control::color || s.failed)) c.text(note, 120, up ? 163 : 172, 15, s.failed ? kError : kMute, s.failed ? 600 : 500);
    bottom(kMute, kSurface, q.box);
  }

  void fill(const Device& d) {
    const float y = 240 - 240 * f, yr = 240 - 240 * real;
    Rgb base = q.rail, lit = q.hi, litInk = q.on, baseInk = q.text();
    float clip = -1;
    if (off) { base = kSurface; lit = 0x282a2c; litInk = baseInk = kInk; }
    const bool swatch = ct == Control::warm || ct == Control::color;
    if (swatch) { base = ct == Control::warm ? kelvin(s.at) : hue(s.at, d.rich); baseInk = kDark; }
    if (d.type == Type::shade) base = off ? lit : q.hi;
    c.dot(120, 120, 120, base);
    if (swatch) {
    } else if (d.type == Type::climate && !off) {
      const float yc = 240 - 240 * clampf((d.now - d.min) / (d.max - d.min), 0, 1);
      c.below(std::min(y, yc), 240, q.box);
      clip = d.mode == Mode::cool ? yc : std::max(y, yc);
      c.below(clip, 240, q.hi);
      c.below(y - 2, y + 2, kWhite);
    } else if (d.type == Type::shade) {  // the fabric hangs from the top, like the real thing
      const float h = 240 * (1 - real);
      c.below(0, h, off ? kSurface : q.box);
      if (h > 5) c.below(h - 5, h, q.mid);
      clip = h;
      if (moving) { float to = 240 * (1 - f); c.below(to - 1.5f, to + 1.5f, kWhite); }
    } else {
      clip = yr;
      c.below(yr, 240, lit);
    }
    float ny = low ? 165 : 176;
    auto avoid = [&](float e) { if (off || e <= ny - 13 || e >= ny + 5) return false; ny = e >= ny - 5 ? e - (d.type == Type::shade ? 10 : 5) : e + 15; return true; };
    if (!(clip >= 0 && avoid(clip)) && d.type == Type::climate) avoid(y);
    // The name steps clear of the edge too, so it never cuts through small letters.
    float ya = 40, yb = 62;
    const float gap = d.type == Type::shade ? 11 : 6;
    auto clear = [&](float e) {
      if (off || e < 0) return false;
      if (e > yb - 14 && e < yb + gap) {
        if (e > yb - 6) { float m = yb - (e - gap); yb -= m; ya -= m; } else yb = e + 15;
        return true;
      }
      if (e > ya - 13 && e < ya + gap - 1) { ya = e > ya - 6 ? e - gap + 1 : e + 13; if (ya > yb - 19) yb = ya + 19; return true; }
      return false;
    };
    if (!clear(clip) && d.type == Type::climate) clear(y);
    auto put = [&](Rgb ink) {
      const float nz = sizeFor(d.name, 176, {17, 16, 15});
      if (wide(d.name, nz) > 176) {
        Two t = twoLines(d.name, 138, 176, {16, 15, 14});
        c.text(t.a, 120, ya + 2, t.size, ink, 650);
        c.text(t.b, 120, yb, t.size, ink, 650);
      } else {
        if (!d.room.empty()) c.text(Canvas::fit(d.room, 138, 14), 120, ya, 14, ink, 500);
        else c.icon(iconOf(d.type), 120, ya - 6, 20, ink);
        c.text(d.name, 120, yb, nz, ink, 650);
      }
      if (!big.empty()) c.big(big, unit, 120, low ? 140 : 148, size, ink, weight, wideness);
      if (!note.empty() && (ct != Control::color || s.failed)) c.text(note, 120, ny, 15, ink, s.failed ? 650 : 600);
    };
    put(baseInk);
    if (clip >= 0 && clip < 240) { c.clipFrom(clip); put(litInk); c.noClip(); }
    if (d.offline) c.icon(Icon::nowifi, 120, 118, 40, kMute);
    bottom(0xc4c7c5, kDark, off ? kTrack : q.box);
    if (s.pages > 1) { float w = (std::min(s.pages, 7) - 1) * 9 + 20; c.box(120 - w / 2, 222, w, 14, 7, kDark); }
  }

  void shape(const Device& d, bool lamp) {
    const float cy = low ? 102 : 122, g = s.failed ? std::max(f, .9f) : f;
    Rgb ink = q.on;
    float clip = -1;
    if (ct == Control::warm || ct == Control::color) { c.blob(72, 12, .05f, s.turn, cy, ct == Control::warm ? kelvin(s.at) : hue(s.at, d.rich)); ink = kDark; }
    else if (off) {
      if (d.type == Type::climate) c.blob(d.offline ? 58 : 68, 8, .09f, s.turn, cy, 0x282a2c);
      else c.blob(52, 12, .06f, s.turn, cy, 0x282a2c);
      ink = kInk;
    } else if (d.type == Type::timer) c.blob(62 + 10 * g, 10, .06f, s.turn, cy, q.hi);
    else if (d.type == Type::light || d.type == Type::setting) c.blob(44 + 28 * g, 12, .06f, s.turn, cy, q.hi);
    else if (d.type == Type::climate) c.blob(72, 8, .09f, s.turn, cy, q.hi);
    else if (d.type == Type::fan) c.blob(56 + 16 * g, 5, s.failed ? .04f : .1f, s.turn, cy, q.hi);
    else if (d.type == Type::speaker) c.blob(50 + 22 * g, 6, s.failed ? .04f : .07f, s.turn, cy, q.hi);
    else {
      const float r = low ? 66 : 76;
      clip = cy - r + 2 * r * (1 - real);
      c.squircle(r, cy, q.hi);
      if (clip > cy - r + .2f) c.squircle(r, cy, q.box, clip);
    }
    const bool noted = !note.empty() && ((!lamp && d.type != Type::setting) || ct == Control::warm || s.failed);
    const float base = cy + (noted ? 14 : 20) - (60 - size) * .3f;
    auto put = [&](Rgb color) {
      if (!big.empty()) c.big(big, unit, 120, base, lamp && ct == Control::level && !off ? (big.size() == 3 ? 50 : 40 + 22 * f) : big == "Off" ? 38 : size, color, weight, wideness);
      if (noted && (!lamp || ct == Control::warm || s.failed)) c.text(note, 120, cy + 38, 15, color, s.failed ? 650 : 600);
    };
    if (clip >= 0) { put(q.text()); c.clipFrom(clip); put(q.on); c.noClip(); }
    else if (d.offline) { c.icon(Icon::nowifi, 120, cy, 36, kMute); c.text("Unavailable", 120, 200, 15, kMute, 500); }
    else put(ink);
    const std::string room = !d.room.empty() && wide(d.room + "  " + d.name, 15) <= 262 ? d.room : "";
    c.curved(room, Canvas::fit(d.name, 262 - wide(room, 15), 15), kMute, kInk);
    if (low) {
      const float w = (moving || s.confirm || (play && keysOf(d).count < 2) ? 68 : (play ? keysOf(d).count : ctls.count) * 36 + 6) + 10;
      c.box(120 - w / 2, 173, w, 52, (moving || (play && d.playing && keysOf(d).count < 2)) && !s.confirm ? 20 : 26, 0);
    }
    bottom(kMute, kSurface, q.box);
  }
};

}  // namespace

Controls controlsOf(const Device& d) {
  Controls c;
  auto add = [&](Control::Id id, Icon icon, const char* label) { c.list[c.count++] = {id, icon, label}; };
  if (d.type == Type::light && d.on) {
    add(Control::level, Icon::bright, "Brightness");
    if (d.hasWarm) add(Control::warm, Icon::warm, "Warmth");
    if (d.hasColor) add(Control::color, Icon::color, "Color");
  }
  if (d.type == Type::shade && d.hasTilt) { add(Control::level, Icon::updown, "Position"); add(Control::tilt, Icon::tilt, "Tilt"); }
  if (d.type == Type::climate) {
    if (d.on && d.mode == Mode::both && !d.single) { add(Control::low, Icon::fire, "Heat to"); add(Control::high, Icon::snow, "Cool to"); add(Control::mode, Icon::automatic, "Mode"); }
    else { add(Control::temp, Icon::thermo, "Target"); add(Control::mode, !d.on ? Icon::power : d.mode == Mode::both ? Icon::automatic : d.mode == Mode::cool ? Icon::snow : Icon::fire, "Mode"); }
  }
  return c;
}

Keys keysOf(const Device& d) {
  Keys k;
  auto add = [&](Key::Id id, Icon icon) { k.list[k.count++] = {id, icon}; };
  const bool songs = d.type == Type::speaker && d.on && !d.idle && !d.offline;
  if (songs && d.previous) add(Key::previous, Icon::previous);
  if (d.type == Type::timer && !d.playing && !d.idle) add(Key::cancel, Icon::close);
  add(Key::main, d.playing ? Icon::pause : Icon::play);
  if (songs && d.next) add(Key::next, Icon::next);
  return k;
}

std::string degrees(const Device& d, float v) {
  if (d.step >= 1) return whole(v);
  char s[16];
  std::snprintf(s, sizeof s, "%.1f", std::round(v / d.step) * d.step);
  return s;
}
bool heating(const Device& d) { return d.on && (d.mode == Mode::heat ? d.temp > d.now : d.mode == Mode::both && (d.single ? d.temp : d.low) > d.now); }
bool cooling(const Device& d) { return d.on && (d.mode == Mode::cool ? d.temp < d.now : d.mode == Mode::both && (d.single ? d.temp : d.high) < d.now); }

Glow glowOf(const Device& d, const Theme& theme) {
  const float L = d.level / 100;
  switch (d.type) {
    case Type::light: return {d.colored ? hue(d.color, d.rich) : d.hasWarm ? kelvin(d.warm) : 0xffd27a, d.on ? .3f + .7f * L : 0};
    case Type::climate: return {cooling(d) ? 0x5aa9ffu : 0xff8a50u, heating(d) || cooling(d) ? .85f : 0};
    case Type::shade: return {theme.glowBlue, d.moving ? .6f : 0};
    case Type::fan: return {theme.glowBlue, d.on ? .25f + .6f * L : 0};
    case Type::speaker: return {theme.glow, d.playing ? .25f + .7f * L : 0};
    default: return {0xa8c7fa, 0};
  }
}

Rgb lightOf(const Glow& g, int light) {
  if (!(g.color >> 24)) return g.color;
  static const float along[] = {3.15f, 4.45f, 5.5f, .55f, 1.85f};  // clockwise from the top. The third is below, between the ring's ends
  return mix(g.color & 0xffffff, vivid(logoColor(along[light])), (g.color >> 24) / 255.f);
}

Row rowOf(const Device& d, int scenes) {
  const bool off = d.offline || !d.on;
  if (d.type == Type::scenes) return {"Scenes", std::to_string(scenes) + (scenes > 1 ? " scenes" : " scene"), Icon::color, Tone::prim};
  Row r{d.name, "", d.group && d.type == Type::light ? Icon::bulbs : d.tv ? Icon::tv : iconOf(d.type), d.offline ? Tone::off : toneOf(d, Control::level)};
  if (d.offline) r.under = "Unavailable";
  else if (d.type == Type::climate) r.under = degrees(d, d.now) + "° now";
  else if (d.type == Type::shade) r.under = d.level <= .5f ? "Closed" : d.level >= 99.5f ? "Open" : whole(d.level) + "% open";
  else if (off) r.under = "Off";
  else if (d.type == Type::speaker) r.under = d.playing ? "Playing" : d.idle ? "Idle" : "Paused";
  else if (d.group && d.active < d.count) r.under = std::to_string(d.active) + " of " + std::to_string(d.count) + " on";
  else r.under = d.levels ? whole(d.level) + "%" : "On";
  return r;
}

Icon sceneIcon(const std::string& icon, const std::string& name) {
  // The first line with a matching word wins, so "Movie night" is about the movie.
  static const struct { Icon icon; const char* words; } kKnown[] = {
    {Icon::movie, " movie movies film filmstrip cinema theater theatre popcorn projector tv television "},
    {Icon::party, " party disco celebration balloon firework "},
    {Icon::tree, " christmas xmas holiday holidays pine tree "},
    {Icon::dinner, " dinner supper lunch brunch dining meal eat eating food silverware "},
    {Icon::pot, " cook cooking chef pot stove bake baking "},
    {Icon::coffee, " coffee tea breakfast "},
    {Icon::book, " read reading book study homework "},
    {Icon::game, " game games gaming gamepad controller "},
    {Icon::music, " music song playlist dance "},
    {Icon::work, " work working focus meeting briefcase desk laptop "},
    {Icon::sport, " workout gym exercise training yoga dumbbell weight "},
    {Icon::bath, " bath bathtub shower spa tub "},
    {Icon::broom, " clean cleaning broom vacuum "},
    {Icon::heart, " romantic romance date love heart "},
    {Icon::candle, " candle candles candlelight cozy cosy "},
    {Icon::fire, " fire fireplace campfire "},
    {Icon::sofa, " relax relaxing chill sofa couch lounge calm "},
    {Icon::leave, " away leave leaving goodbye exit "},
    {Icon::moon, " night goodnight moon bed bedtime sleep sleeping nap dim dark evening "},
    {Icon::sun, " bright brighten day daytime daylight morning wake sun sunny sunrise sunset "},
    {Icon::power, " off power "},
    {Icon::home, " home house arrive arrival welcome "},
    {Icon::bulb, " light lights lamp lightbulb "},
  };
  auto match = [](const std::string& text) {
    std::vector<std::string> words(1);
    for (char ch : text) {
      if (ch >= 'A' && ch <= 'Z') ch += 32;
      if ((ch >= 'a' && ch <= 'z') || (ch & 0x80)) words.back() += ch;
      else if (!words.back().empty()) words.emplace_back();
    }
    for (auto& known : kKnown) for (auto& word : words) if (!word.empty() && std::strstr(known.words, (" " + word + " ").c_str())) return known.icon;
    return Icon::none;
  };
  const Icon given = match(icon.substr(icon.find(':') + 1));
  if (given != Icon::none) return given;
  const Icon fits = match(name);
  return fits == Icon::none ? Icon::color : fits;
}

void draw(Canvas& c, const View& v) {
  kPal[(int)Tone::blue] = v.theme.blue;
  kPal[(int)Tone::prim] = v.theme.prim;
  Painter(c, v).paint();
}

}  // namespace dial
