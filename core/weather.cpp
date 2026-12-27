#include "weather.h"
#include <cmath>

namespace dial {
namespace {

constexpr Rgb kSun = 0xffd54f, kGlow = 0xffb74d, kMoon = 0xffe082, kCloud = 0xc2e7ff, kFar = 0x6f8ba3, kStorm = 0x9db4cc, kRain = 0x7cacf8, kSnow = 0xffffff, kLeaf = 0x81c995,
              kAlert = 0xffb4ab, kInk = 0xe3e3e3;
constexpr float kMid = 120, kTop = 127.5f;  // the middle, and where the tops of the digits are
constexpr float kTimeSize = 54;

const struct { const char* word; Sky sky; } kWords[] = {
  {"sunny", Sky::sunny}, {"clear-night", Sky::night}, {"partlycloudy", Sky::partly}, {"cloudy", Sky::cloudy}, {"rainy", Sky::rainy}, {"pouring", Sky::pouring},
  {"snowy", Sky::snowy}, {"snowy-rainy", Sky::sleet}, {"hail", Sky::hail}, {"lightning", Sky::lightning}, {"lightning-rainy", Sky::storm}, {"fog", Sky::fog},
  {"windy", Sky::windy}, {"windy-variant", Sky::gusts}, {"exceptional", Sky::alert}};

float ease(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }
float spring(float s) { return s <= 0 ? 0 : 1 - std::exp(-6.5f * s) * (std::cos(13 * s) + .5f * std::sin(13 * s)); }  // goes a bit too far, then settles at 1
float kick(float s) { return s <= 0 ? 0 : std::exp(-5 * s) * std::sin(11 * s) * 1.9f; }                               // out, back and still
// A number from 0 to 1 that looks random, but is always the same for the same thing and round.
float luck(uint32_t a, uint32_t b) {
  uint32_t h = a * 374761393u + b * 668265263u;
  h = (h ^ h >> 13) * 1274126177u;
  return ((h ^ h >> 16) & 0xffff) / 65536.f;
}

struct Scene {
  Canvas& c;
  uint32_t ms;
  float grow;      // the scene pops up when it comes
  V2 spots[8];     // the letters of the clock
  int letters;
  float lit = 0;   // how much lightning lights up the clock

  struct Round { uint32_t n; float t; };  // which time around, and how far, from 0 to 1
  Round round(uint32_t period, float from = 0) const { const uint32_t at = ms + (uint32_t)(from * period); return {at / period, at % period / (float)period}; }
  float sway(uint32_t period, float from = 0) const { return std::sin(round(period, from).t * 2 * kPi); }

  V2 at(float x, float y) const { return {kMid + (x - kMid) * grow, 74 + (y - 74) * grow}; }
  // Things that cross the screen fade before they reach the arc around it.
  static float inside(float x, float y, float r = 0) { return clampf((104 - r - std::hypot(x - kMid, y - 120)) / 18, 0, 1); }

  void dot(float x, float y, float r, Rgb color, float alpha = 1) { if (alpha > .02f && r > .1f) { const V2 p = at(x, y); c.dot(p.x, p.y, r * grow, color, alpha); } }
  void stroke(V2* p, float* w, int n, Rgb color, float alpha = 1) {
    if (alpha <= .02f) return;
    for (int i = 0; i < n; i++) { p[i] = at(p[i].x, p[i].y); w[i] *= grow; }
    c.stroke(p, w, n, color, alpha);
  }
  void streak(V2 tail, V2 head, float thin, float thick, Rgb color, float alpha = 1) { V2 p[2] = {tail, head}; float w[2] = {thin, thick}; stroke(p, w, 2, color, alpha); }
  void icon(Icon i, float x, float y, float size, Rgb color, float alpha = 1, float turn = 0) { const V2 p = at(x, y); c.icon(i, p.x, p.y, size * grow, color, alpha, turn); }
  void cookie(float x, float y, float r, int lobes, float depth, float turn, Rgb color, float alpha = 1) { const V2 p = at(x, y); c.cookie(p.x, p.y, r * grow, lobes, depth, turn, color, alpha); }

  // ---- the sky

  // Every beat the sun takes an eighth of a turn, its rays shoot out one after the other, and a wave of light leaves it.
  void sun(float x, float y, float k) {
    const Round b = round(2600);
    const float s = b.t * 2.6f, turn = (b.n % 8 + spring(s)) * 45, slow = round(40000).t * 360;
    const float wave = clampf(s / 1.9f, 0, 1);
    if (wave < 1) {  // a thin line, so the middle is painted black again
      const float r = 34 + 19 * (1 - (1 - wave) * (1 - wave));
      cookie(x, y, r * k, 8, .06f, turn + slow, mix(0, kGlow, .75f * (1 - wave)));
      cookie(x, y, (r - 4.5f * (1 - .6f * wave)) * k, 8, .06f, turn + slow, 0);
    }
    for (int i = 0; i < 8; i++) {
      const float a = (i * 45 + 22.5f + turn + slow) * kRad, out = kick(s - .08f - i * .035f), r0 = (34 + 3 * out) * k, r1 = (39.5f + 8 * out) * k;
      streak({x + r0 * std::sin(a), y - r0 * std::cos(a)}, {x + r1 * std::sin(a), y - r1 * std::cos(a)}, 8 * k, 6.5f * k, kSun);
    }
    cookie(x, y, (27.5f + 2.5f * kick(s)) * k, 8, .07f + .06f * kick(s), turn + slow, kSun);
  }
  void moon(float x, float y, float size) {
    icon(Icon::crescent, x + 1.5f * sway(9000, .2f), y + 3.5f * sway(5200), size, kMoon, 1, 9 * sway(6400));
  }
  void stars(int n) {
    static const float where[][3] = {{66, 60, 18}, {168, 46, 22}, {184, 88, 16}, {90, 32, 13}, {54, 98, 13}, {140, 26, 12}, {196, 64, 11}};
    for (int i = 0; i < n; i++) {
      const Round r = round(2500 + i * 430, i * .381966f);
      const float up = r.t < .55f ? std::sin(r.t / .55f * kPi) : 0;
      icon(Icon::twinkle, where[i][0], where[i][1], where[i][2] * (.5f + .75f * up), kMoon, .3f + .7f * up, 90 * ease(r.t / .55f));
    }
  }
  void shooting() {
    const Round r = round(4600, .55f);
    const float t = r.t * 4.6f / .9f;
    if (t >= 1) return;
    const float x0 = 44 + 60 * luck(1, r.n), y0 = 34 + 30 * luck(2, r.n), go = 118, head = ease(t), tail = ease(t - .28f);
    const V2 a{x0 + go * tail, y0 + go * .42f * tail}, b{x0 + go * head, y0 + go * .42f * head};
    streak(a, b, .6f, 3.6f, 0xfff3c4, std::min(1.f, (1 - t) * 3) * inside(b.x, b.y));
  }

  // Puffs that swell one after the other. Dim ones are mixed with black, so nothing shows through.
  void cloud(float x, float y, float w, Rgb color, float from = 0, float show = 1, float edge = 3.5f) {
    if (show <= .02f) return;
    static const float puffs[][3] = {{-.26f, .06f, .175f}, {.27f, .045f, .195f}, {.0f, -.09f, .25f}};
    for (int pass = 0; pass < 2; pass++) {
      const float e = pass ? 0 : edge;
      const Rgb ink = pass ? mix(0, color, show) : 0;
      const V2 p = at(x - w / 2 - e, y - e);
      c.box(p.x, p.y, (w + 2 * e) * grow, (w * .26f + 2 * e) * grow, 99, ink);
      for (int i = 0; i < 3; i++) dot(x + puffs[i][0] * w, y + puffs[i][1] * w + w * .018f * sway(2900, from + i * .37f), puffs[i][2] * w * (1 + .07f * sway(3700, from + i * .29f)) + e, ink);
    }
  }
  // One that crosses the sky, and comes back from the other side.
  void passing(float y, float w, uint32_t period, Rgb color, float from) {
    const Round r = round(period, from);
    const float x = -10 + 260 * r.t;
    cloud(x, y + 2 * sway(4100, from), w, color, from, inside(x, y, w * .5f));
  }

  // ---- what falls. It lands on the clock.

  float top(float x) const { for (int i = 0; i < letters; i++) if (spots[i].y > kTimeSize * .35f && std::fabs(x - spots[i].x) < spots[i].y * .44f) return kTop; return 0; }

  void rain(int n, uint32_t period, float wide, float slant, float size, int first = 0) {
    for (int i = first; i < first + n; i++) {
      const Round r = round(period + i % 4 * period / 11, i * .618034f);
      const float land = kMid + (luck(i, r.n) * 2 - 1) * wide, ground = top(land), y1 = ground ? ground : 176, fall = ground ? .62f : .9f;
      const float near = .75f + .25f * luck(i + 50, r.n);
      if (r.t < fall) {
        const float p = r.t / fall, y = 52 + (y1 - 52) * p * (.45f + .55f * p), x = land - slant * (y1 - y), tail = 17 * size * near;
        streak({x - slant * tail, y - tail}, {x, y - 1}, 1.2f, 5 * size * near, mix(0x3f6fc4, kRain, near * 3 - 2), (ground ? 1 : std::min(1.f, (1 - p) * 3)) * clampf((y - 60) / 16, 0, 1) * std::min(inside(x, y, 2), inside(x - slant * tail, y - tail, 2)));
      } else if (ground) splash(land, ground, (r.t - fall) / (1 - fall), size * near);
    }
  }
  void splash(float x, float y, float t, float size) {
    for (int i = -1; i < 2; i++) dot(x + i * 12 * size * t + 2 * t, y - (i ? 40 : 62) * size * t * (1 - t) - 1, 2.4f * size * (1 - .5f * t), kRain, 1 - t * t);
  }
  void flake(float x, float y, float r, float turn, float alpha) {
    if (r < 4) { dot(x, y, r * .7f, kSnow, alpha); return; }
    for (int i = 0; i < 3; i++) { const float a = turn + i * kPi / 3, u = std::cos(a) * r, v = std::sin(a) * r; streak({x - u, y - v}, {x + u, y + v}, 2, 2, kSnow, alpha); }
  }
  // Flakes swing down, stay on the clock for a moment, and melt.
  void snow(int n, uint32_t period, float wide, int first = 0) {
    for (int i = first; i < first + n; i++) {
      const Round r = round(period + i % 5 * period / 13, i * .618034f);
      const float land = kMid + (luck(i, r.n) * 2 - 1) * wide, r0 = 3 + 4.5f * luck(i + 50, r.n), ground = top(land), y1 = ground ? ground - r0 * .7f : 190, fall = ground ? .68f : 1;
      const float p = std::min(1.f, r.t / fall), y = 50 + (y1 - 50) * p, swing = 1 - ease((p - .7f) / .3f) * (ground ? 1 : 0);
      const float x = land + 8 * swing * std::sin(p * 9 + i * 2), melt = ground ? 1 - ease((r.t - .88f) / .12f) : std::min(1.f, (1 - p) * 4);
      flake(x, y, r0 * (.55f + .45f * melt), p * (i & 1 ? 4.5f : -4.5f) + i, melt * clampf((y - 54) / 18, 0, 1) * inside(x, y));
    }
  }
  // Drops hard, bounces twice, and rolls off.
  void hail(int n, uint32_t period) {
    for (int i = 0; i < n; i++) {
      const Round r = round(period + i % 3 * 170, i * .618034f);
      const float land = kMid + (luck(i, r.n) * 2 - 1) * 46, size = 3.4f + 1.8f * luck(i + 50, r.n), ground = kTop - size, s = r.t * 1.6f, side = (luck(i + 90, r.n) < .5f ? -1 : 1) * (22 + 16 * luck(i + 70, r.n));
      auto hop = [](float t) { return 4 * t * (1 - t); };
      float x = land, y = 0, alpha = 1;
      if (s < .34f) y = 52 + (ground - 52) * (s / .34f) * (s / .34f);
      else {
        x += side * (s - .34f);
        if (s < .84f) y = ground - 30 * hop((s - .34f) / .5f);
        else if (s < 1.16f) y = ground - 9 * hop((s - .84f) / .32f);
        else { y = ground; alpha = 1 - (s - 1.16f) / .24f; }
      }
      dot(x, y, size, kSnow, alpha * inside(x, y));
    }
  }

  // The cloud trembles, a bolt strikes, and everything glows for a moment. A strike is one flash, never a flicker.
  struct Strike { float shake, pull, hit, flash, after; };
  Strike strike() const {
    const float s = round(3800, .2f).t * 3.8f, t = s - .55f;
    Strike k{0, 0, 0, 0, 1};
    if (t < 0) { k.shake = ease(s / .45f) * std::sin(s * 70) * 1.6f; k.pull = ease(s / .5f); return k; }
    k.pull = clampf(1 - t / .06f, 0, 1);
    k.hit = t < .3f ? clampf(t / .07f, 0, 1) : 1 - spring((t - .3f) * 1.1f);
    k.flash = std::min(clampf(t / .07f, 0, 1), clampf(1 - (t - .12f) / .75f, 0, 1));
    k.after = t < .07f ? 1 : clampf((t - .07f) / .5f, 0, 1);
    return k;
  }
  // It comes out from behind the cloud, with its tip at x, y + tall. lean: -1 for its mirror image.
  void bolt(float x, float y, float wide, float tall, Rgb color, float lean = 1) {
    static const float line[][2] = {{.34f, 0}, {.92f, 0}, {.64f, .4f}, {1, .4f}, {.1f, 1}, {.38f, .57f}, {0, .57f}};
    V2 p[7];
    for (int i = 0; i < 7; i++) p[i] = at(x + (line[i][0] - .1f) * wide * lean, y + line[i][1] * tall);
    c.shape(p, 7, 2.2f * grow, color);
  }
  // Two hang below the cloud. They take turns: one pulls back, shoots down and hits the clock, and sparks fly.
  void bolts(const Strike& k, float x, float y) {
    const uint32_t n = round(3800, .2f).n;
    for (int i = 0; i < 2; i++) {
      const bool mine = (n & 1) == (uint32_t)i;
      const float hit = mine ? k.hit : 0, pull = mine ? k.pull : 0, tip = i ? 105 : 117;
      const float down = tip - 15 * pull + (kTop - 1 - tip) * hit;
      const float bx = x + (i ? 19 : -13);
      bolt(bx, y, (i ? 17 : 24) * (1 + .2f * hit), down - y, mix(i ? 0xffc107 : kSun, 0xfffdf0, hit * .85f));
      if (mine && k.after < 1) for (int j = 0; j < 5; j++) {
        const float a = (-90 + (j - 2) * 34 + 10 * (luck(j, n) - .5f)) * kRad, d = 6 + 24 * (1 - (1 - k.after) * (1 - k.after)) * (.7f + .5f * luck(j + 9, n)), l = 7 * (1 - k.after);
        const float sx = bx + d * std::cos(a), sy = kTop - 2 + d * std::sin(a) * .8f;
        streak({sx, sy}, {sx + l * std::cos(a), sy + l * std::sin(a) * .8f}, 2.6f, 1.6f, 0xfff3c4, 1 - k.after * k.after);
      }
    }
  }

  // A line that draws itself along its path and curls up at the end.
  void gust(float x0, float x1, float y, float r, float way, uint32_t period, float from) {
    const float straight = x1 - x0, all = straight + r * 4.4f;
    auto path = [&](float d) {
      if (d < straight) return V2{x0 + d, y + 1.6f * std::sin(d * .07f)};
      const float a = (d - straight) / r, bend = y + 1.6f * std::sin(straight * .07f);
      return V2{x1 + r * std::sin(a), bend - way * r * (1 - std::cos(a))};
    };
    auto part = [&](float a, float b, float thin, float thick, Rgb color) {
      V2 p[44]; float w[44];
      a = clampf(a, 0, 1); b = clampf(b, 0, 1);
      if (b - a < .02f) return;
      for (int i = 0; i < 44; i++) { const float t = i / 43.f; p[i] = path((a + (b - a) * t) * all); w[i] = thin + (thick - thin) * std::sqrt(t); }
      stroke(p, w, 44, color);
    };
    part(0, 1, 5, 5, 0x2c3b47);
    const float t = round(period, from).t * 1.5f;
    part(ease((t - .4f) / 1.05f), ease(t / .95f), 1.5f, 6.5f, kCloud);
  }
  void leaf(uint32_t period, float from, float high, float size) {
    const Round r = round(period, from);
    const float t = r.t, x = 14 + 212 * t, loop = clampf((t - .35f) / .3f, 0, 1) * 2 * kPi, turn = t * 11 + from * 6;
    const float px = x + 13 * std::sin(loop), py = high + 14 * std::sin(t * 7 + r.n) - 13 * (1 - std::cos(loop)) * .8f, u = std::cos(turn), v = std::sin(turn);
    V2 p[5]; float w[5] = {.8f, size * .5f, size * .62f, size * .42f, .8f};
    for (int i = 0; i < 5; i++) { const float d = (i - 2) * size * .42f, side = (i - 2) * (i - 2) * size * .05f; p[i] = {px + u * d - v * side, py + v * d + u * side}; }
    stroke(p, w, 5, kLeaf, inside(px, py, size * .9f));
  }
  // Waves that flow through each other.
  void wave(float x, float y, float half, float way, uint32_t period, Rgb color) {
    V2 p[26]; float w[26];
    const float flow = round(period).t * 2 * kPi * way;
    for (int pass = 0; pass < 2; pass++) {
      for (int i = 0; i < 26; i++) { const float d = (i / 12.5f - 1) * half; p[i] = {x + d, y + 3.4f * std::sin(d * .17f - flow)}; w[i] = (6.5f + (pass ? 0 : 6)) * std::sqrt(std::min(1.f, (1.04f - std::fabs(d / half)) * 4)); }
      stroke(p, w, 26, pass ? color : 0);
    }
  }
  void warn(float x, float y) {
    const Round b = round(2200);
    const float s = b.t * 2.2f, turn = (b.n % 8 + spring(s)) * 45, out = clampf(s / 1.6f, 0, 1), nod = 11 * kick(s - .15f);
    cookie(x, y, 38 + 20 * ease(out), 8, .1f, turn, kAlert, .3f * (1 - out));
    cookie(x, y, 37 + 3 * kick(s), 8, .1f, turn, kAlert);
    const float u = std::sin(nod * kRad), v = std::cos(nod * kRad);
    streak({x + u * 17, y - v * 17}, {x - u * 3, y + v * 3}, 7, 6, 0x410002);
    dot(x - u * 14, y + v * 14, 3.8f, 0x410002);
  }

  void draw(Sky sky, bool dark) {
    const float bob = 2.4f * sway(4300), push = 5 * sway(7900, .3f);
    switch (sky) {
      case Sky::sunny: if (!dark) { sun(120, 72, 1); break; } [[fallthrough]];
      case Sky::night: stars(7); shooting(); moon(118, 74, 74); break;
      case Sky::partly:
        if (dark) { stars(4); moon(143, 58, 54); } else sun(144, 60, .76f);
        cloud(104 + push * 1.5f, 88 + bob, 86, kCloud);
        passing(108, 34, 15000, 0xe4f3ff, .1f);
        break;
      case Sky::cloudy:
        passing(52, 58, 19000, 0x4c6274, .45f); passing(74, 46, 14000, kFar, 0);
        cloud(118 + push, 82 + bob, 92, kCloud);
        passing(106, 38, 11000, 0xe4f3ff, .6f);
        break;
      case Sky::rainy: rain(14, 1150, 43, .1f, 1); behind(kFar); cloud(120 + push * .5f, 55 + bob, 92, kCloud); break;
      case Sky::pouring: rain(26, 760, 78, .3f, 1.12f); behind(0x54697c); cloud(118 + push + .8f * sway(310), 55 + bob, 98, kStorm); break;
      case Sky::snowy: snow(18, 5200, 86); behind(kFar); cloud(120 + push * .5f, 55 + bob, 92, kCloud); break;
      case Sky::sleet: rain(8, 1200, 43, .1f, 1); snow(9, 4300, 76, 30); behind(kFar); cloud(120 + push * .5f, 55 + bob, 92, kCloud); break;
      case Sky::hail: hail(9, 1450); behind(0x54697c); cloud(120 + push * .5f, 55 + bob, 92, kStorm); break;
      case Sky::lightning: case Sky::storm: {
        const Strike k = strike();
        lit = k.flash;
        if (sky == Sky::storm) rain(15, 850, 62, .22f, 1);
        behind(mix(0x54697c, 0xfff3c4, k.flash * .5f), k.shake);
        bolts(k, 119 + push * .5f, 75 + bob);
        cloud(119 + push * .5f + k.shake, 55 + bob, 96, mix(kStorm, 0xfffbe6, k.flash));
        break;
      }
      case Sky::fog:
        cloud(120 + push, 52 + bob, 88, kCloud);
        wave(112 + 9 * sway(8200), 77, 58, 1, 2300, 0x8fa3b3); wave(128 + 10 * sway(9700, .4f), 92, 64, -1, 2900, 0xb6c6d2); wave(116 + 9 * sway(7100, .7f), 107, 50, 1, 2000, 0x708391);
        break;
      case Sky::windy: gust(44, 140, 62, 13, 1, 2300, 0); gust(34, 172, 82, 15, 1, 2700, .4f); gust(56, 132, 101, 9.5f, -1, 2100, .7f); leaf(3100, 0, 62, 15); leaf(4300, .5f, 92, 12); break;
      case Sky::gusts:
        passing(46, 50, 6100, kFar, .5f);
        leaf(3500, .3f, 92, 13);
        cloud(112 + push * 1.6f, 56 + bob, 78, kCloud);
        gust(40, 160, 95, 13, 1, 2300, 0); gust(62, 122, 114, 7.5f, 1, 1900, .5f);
        break;
      case Sky::alert: warn(120, 72); break;
      case Sky::none: break;
    }
  }
  void behind(Rgb color, float shake = 0) { cloud(144 - 4 * sway(6700) + shake, 45 + 2 * sway(5100, .5f), 56, color, .5f); }
};

}  // namespace

Sky skyOf(const std::string& condition) {
  for (auto& w : kWords) if (condition == w.word) return w.sky;
  return Sky::none;
}
bool moves(const Weather& w) { return w.sky != Sky::none; }

void drawClock(Canvas& c, const std::string& time, const Weather& w, uint32_t ms, uint32_t shown) {
  const long t = std::lround(w.temp);
  const std::string temp = w.known ? (t < 0 ? "\u2212" : "") + std::to_string(std::labs(t)) + "\u00B0" : "";
  if (w.sky == Sky::none) {
    c.big(time, "", kMid, w.known ? 128 : 138, 62, kInk, 300, 100);
    c.text(temp, kMid, 172, 30, kInk, 550);
    return;
  }
  Scene s{c, ms, .6f + .4f * spring(shown / 1000.f), {}, 0};
  s.letters = Canvas::bigSpots(time, kMid, kTimeSize, 300, 100, s.spots, 8);
  s.draw(w.sky, w.dark);
  const Rgb ink = mix(kInk, 0xffe9a8, s.lit);
  c.big(time, "", kMid, 166, kTimeSize, ink, 300, 100);
  c.text(temp, kMid, 202, 27, ink, 550);
}

}  // namespace dial
