#include "weather.h"
#include <cmath>

namespace dial {
namespace {

constexpr Rgb kSun = 0xffe082, kCloud = 0xc2e7ff, kRain = 0x7cacf8, kSnow = 0xffffff, kInk = 0xe3e3e3, kMute = 0x9aa0a6;

const struct { const char* word; Sky sky; } kWords[] = {
  {"sunny", Sky::sunny}, {"clear-night", Sky::night}, {"partlycloudy", Sky::partly}, {"cloudy", Sky::cloudy}, {"rainy", Sky::rainy}, {"pouring", Sky::pouring},
  {"snowy", Sky::snowy}, {"snowy-rainy", Sky::sleet}, {"hail", Sky::hail}, {"lightning", Sky::lightning}, {"lightning-rainy", Sky::storm}, {"fog", Sky::fog},
  {"windy", Sky::windy}, {"windy-variant", Sky::gusts}, {"exceptional", Sky::alert}};

// The icon on a 24 unit grid, made of parts that move by themselves.
struct Scene {
  Canvas& c;
  float x, y, k;   // its top left corner, and pixels per unit
  uint32_t ms;

  float turn(uint32_t period, float from = 0) const { const float t = (ms % period) / (float)period + from; return t - std::floor(t); }
  float sway(uint32_t period, float from = 0) const { return std::sin(turn(period, from) * 2 * kPi); }

  void icon(Icon i, float cx, float cy, float size, Rgb color, float alpha = 1) { c.icon(i, x + cx * k, y + cy * k, size * k, color, alpha); }
  void line(float x0, float y0, float x1, float y1, float w, Rgb color, float alpha = 1) { c.line(x + x0 * k, y + y0 * k, x + x1 * k, y + y1 * k, w * k, color, alpha); }
  void dot(float cx, float cy, float r, Rgb color, float alpha = 1) { c.dot(x + cx * k, y + cy * k, r * k, color, alpha); }

  void sun(float cx, float cy, float r) {
    dot(cx, cy, r * .52f, kSun);
    for (int i = 0; i < 8; i++) {
      const float a = (i / 8.f + turn(32000)) * 2 * kPi, s = std::sin(a), t = std::cos(a), far = r * (.95f + .06f * sway(4000, i * .5f));
      line(cx + r * .76f * s, cy - r * .76f * t, cx + far * s, cy - far * t, r * .17f, kSun);
    }
  }
  void moon(float cx, float cy, float size) { icon(Icon::crescent, cx, cy, size, kSun); }
  void star(float cx, float cy, float size, float from) { const float t = .5f + .5f * sway(3600, from); icon(Icon::twinkle, cx, cy, size * (.6f + .4f * t), kSun, .35f + .65f * t); }
  // A black edge keeps it apart from what is behind it.
  void cloud(float cx, float cy, float size, Rgb color = kCloud) { icon(Icon::cloud, cx, cy, size * 1.18f, 0); icon(Icon::cloud, cx, cy, size, color); }

  // Things that fall out of the cloud, one after the other. how: 0 rain, 1 snow, 2 hail
  void fall(int n, uint32_t period, int how, float from = 0, int each = 1) {
    for (int i = 0; i < n; i += each) {
      const float t = turn(period, from + i * .381966f + (i & 1) * .11f), alpha = clampf((1 - t) * 4, 0, 1);
      const float px = 12 + (i - (n - 1) / 2.f) * (15.f / n), py = 12.5f + t * 10;
      if (how == 0) line(px + 1.3f - t * 1.6f, py - 1.8f, px + .3f - t * 1.6f, py + 1.4f, 1.9f, kRain, alpha);
      else dot(px + (how == 1 ? std::sin(t * 6 + i * 2) * .9f : 0), py, how == 1 ? 1.45f : 1.6f, kSnow, alpha);
    }
  }
  void bolt(float cy) {  // two quick flashes, then a pause
    const float t = turn(3600);
    const bool dark = (t > .02f && t < .045f) || (t > .07f && t < .095f);
    icon(Icon::bolt, 12.5f, cy, 13.5f, 0); icon(Icon::bolt, 12.5f, cy, 11, kSun, dark ? .25f : 1);
  }
  void bars(float cy, uint32_t period, float far) {
    line(4 + far * sway(period), cy, 16 + far * sway(period), cy, 1.9f, kMute);
    line(8.5f + far * sway(period, .45f), cy + 3.9f, 20 + far * sway(period, .45f), cy + 3.9f, 1.9f, kMute);
  }
};

}  // namespace

Sky skyOf(const std::string& condition) {
  for (auto& w : kWords) if (condition == w.word) return w.sky;
  return Sky::none;
}
bool moves(const Weather& w) { return w.sky != Sky::none && w.sky != Sky::alert; }

void drawWeather(Canvas& c, const Weather& w, float x, float y, uint32_t ms) {
  const float box = 48, size = 31, gap = 8;
  const std::string text = w.known ? (std::lround(w.temp) < 0 ? "\u2212" : "") + std::to_string(std::labs(std::lround(w.temp))) + "\u00B0" : "";
  const bool icon = w.sky != Sky::none;
  const float wide = Canvas::width(text, size, 550), all = (icon ? box : 0) + (icon && w.known ? gap : 0) + wide;
  const float left = x - all / 2;
  if (w.known) c.text(text, left + all - wide, y + size * .355f, size, kInk, 550, Align::left);
  if (!icon) return;
  Scene s{c, left, y - box / 2, box / 24, ms};
  const float drift = .7f * s.sway(7000);
  switch (w.sky) {
    case Sky::sunny: if (!w.dark) { s.sun(12, 12, 11); break; } [[fallthrough]];
    case Sky::night: s.moon(12.5f, 12.5f, 19); s.star(17.5f, 7, 7.5f, 0); s.star(20.5f, 14, 5, .45f); break;
    case Sky::partly:
      if (w.dark) s.moon(17.5f, 7.5f, 12); else s.sun(16, 8, 8);
      s.cloud(10.5f + drift, 14.5f, 18);
      break;
    case Sky::cloudy: s.icon(Icon::cloud, 15.5f - drift, 8.5f, 14, kMute); s.cloud(10.5f + drift, 13.5f, 19); break;
    case Sky::rainy: s.fall(3, 1100, 0); s.cloud(12, 8, 20); break;
    case Sky::pouring: s.fall(5, 700, 0); s.cloud(12, 8, 20); break;
    case Sky::snowy: s.fall(4, 3200, 1); s.cloud(12, 8, 20); break;
    case Sky::sleet: s.fall(4, 1500, 0, 0, 2); s.fall(3, 2600, 1, .3f, 2); s.cloud(12, 8, 20); break;
    case Sky::hail: s.fall(4, 800, 2); s.cloud(12, 8, 20); break;
    case Sky::lightning: s.cloud(12, 8, 20); s.bolt(17); break;
    case Sky::storm: s.fall(4, 900, 0); s.cloud(12, 8, 20); s.bolt(17); break;
    case Sky::fog: s.cloud(12, 7.5f, 19); s.bars(17, 6000, 1.6f); break;
    case Sky::windy: s.icon(Icon::wind, 12 + 1.3f * s.sway(2600), 12, 22, kCloud); break;
    case Sky::gusts: s.icon(Icon::wind, 13 + 1.3f * s.sway(2600), 16, 16, kMute); s.cloud(11 + drift, 7.5f, 15); break;
    case Sky::alert: s.icon(Icon::alert, 12, 12, 20, kMute); break;
    case Sky::none: break;
  }
}

}  // namespace dial
