#include "canvas.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <bit>
#include "shapes.gen.h"

namespace dial {

// Thin light strokes on black look thinner than they are. This was measured against the design in a browser.
static constexpr float kBold = .9f;

Rgb mix(Rgb a, Rgb b, float t) {
  t = clampf(t, 0, 1);
  if ((a | b) >> 24) {
    const float sa = (a >> 24) / 255.f, sb = (b >> 24) / 255.f, share = sa + (sb - sa) * t, wa = (1 - sa) * (1 - t), wb = (1 - sb) * t, all = std::max(wa + wb, 1e-6f);
    auto c = [&](int s) { return (Rgb)std::lround((((a >> s) & 255) * wa + ((b >> s) & 255) * wb) / all) << s; };
    return multi(std::lround(share * 255), c(16) | c(8) | c(0));
  }
  auto c = [&](int s) { float x = (a >> s) & 255, y = (b >> s) & 255; return (Rgb)std::lround(x + (y - x) * t) << s; };
  return c(16) | c(8) | c(0);
}
Rgb logoColor(float step) {
  static const Rgb colors[] = {0x43c5b2, 0x54a1d7, 0xb286e7, 0xf7b4d7, 0xf3a088, 0xffe0a0, 0xb7edb9};
  constexpr int n = std::size(colors);
  step = std::fmod(step, (float)n);
  if (step < 0) step += n;
  const int i = (int)step % n;
  return mix(colors[i], colors[(i + 1) % n], step - (int)step);
}
Rgb hue(float h, float rich) {  // one saturation and lightness, so every color feels equally bright
  const float s = .85f, l = .66f, a = s * std::min(l, 1 - l);
  auto f = [&](float n) { float k = std::fmod(n + h / 30, 12.f); const float full = l - a * std::max(-1.f, std::min({k - 3, 9 - k, 1.f})), r = clampf(rich / 100, 0, 1); return (Rgb)std::lround(255 * (1 - r + full * r)); };
  return f(0) << 16 | f(8) << 8 | f(4);
}
Rgb kelvin(float k) {
  static const float s[][4] = {{1500, 255, 137, 4}, {2700, 255, 184, 106}, {4000, 255, 237, 212}, {5000, 255, 255, 255}, {6500, 203, 227, 255}, {9000, 142, 197, 255}};
  int i = 0;
  while (i < 4 && k > s[i + 1][0]) i++;
  float t = clampf((k - s[i][0]) / (s[i + 1][0] - s[i][0]), 0, 1);
  auto c = [&](int j) { return (Rgb)std::lround(s[i][j] + (s[i + 1][j] - s[i][j]) * t); };
  return c(1) << 16 | c(2) << 8 | c(3);
}

static V2 polar(float r, float a) { a = (a - 90) * kRad; return {120 + r * std::cos(a), 120 + r * std::sin(a)}; }

constexpr float kRing = 87;  // from here outwards the logo's colors follow the ring

// ---- collecting shapes

void Canvas::begin() { points_.clear(); ends_.clear(); shapes_.clear(); open_ = shapeEnd_ = 0; noClip(); slide = 0; zoom = fade = 1; }
void Canvas::add(float x, float y) {
  x = 120 + (x - 120) * zoom + slide; y = 120 + (y - 120) * zoom;
  // Rounding by adding half is much faster on the dial's chip than lround.
  points_.push_back({(int16_t)((int)(clampf(x, -500, 500) * 64 + 32768.5f) - 32768), (int16_t)((int)(clampf(y, -500, 500) * 64 + 32768.5f) - 32768)});
}
void Canvas::close() { if (points_.size() > open_) { ends_.push_back(points_.size()); open_ = points_.size(); } }
void Canvas::fill(Rgb color, float alpha, float bold) {
  close();
  uint32_t first = shapes_.empty() ? 0 : ends_[shapes_.back().end0 + shapes_.back().ends - 1];
  if (points_.size() == first) { shapeEnd_ = ends_.size(); return; }
  int x0 = 32767, y0 = 32767, x1 = -32768, y1 = -32768;
  for (size_t i = first; i < points_.size(); i++) {
    x0 = std::min<int>(x0, points_[i].x); x1 = std::max<int>(x1, points_[i].x);
    y0 = std::min<int>(y0, points_[i].y); y1 = std::max<int>(y1, points_[i].y);
  }
  float clip = clip_ < 0 ? clip_ : 120 + (clip_ - 120) * zoom;
  bool still = color >> 24 && field.ring;  // nothing moves along the ring
  for (size_t i = first; still && i < points_.size(); i++) still = std::hypot(points_[i].x / 64.f - 120 - slide, points_[i].y / 64.f - 120) > kRing * zoom;
  shapes_.push_back({shapeEnd_, (uint32_t)ends_.size() - shapeEnd_, first, color, clampf(alpha * fade, 0, 1), clip, bold,
                     (int16_t)std::max(0, x0 * kSharp >> 6), (int16_t)std::max({0, y0 * kSharp >> 6, (int)std::floor(clip * kSharp)}),
                     (int16_t)std::min(kWide, (x1 * kSharp + 63) >> 6), (int16_t)std::min(kWide, (y1 * kSharp + 63) >> 6), still});
  shapeEnd_ = ends_.size();
}
// Points along a curve from c + u towards c + v. Each one turns the last a little, which saves a sine and cosine.
void Canvas::round(float cx, float cy, V2 u, V2 v, float angle, int steps, bool last) {
  const float dc = std::cos(angle / steps), ds = std::sin(angle / steps);
  float c = 1, s = 0;
  for (int i = 0; i < steps + last; i++) {
    add(cx + u.x * c + v.x * s, cy + u.y * c + v.y * s);
    const float n = c * dc - s * ds;
    s = s * dc + c * ds; c = n;
  }
}
void Canvas::corner(V2 a, V2 at, V2 b) {  // a quarter circle from a to b that would otherwise meet at a sharp corner
  V2 c{a.x + b.x - at.x, a.y + b.y - at.y}, u{a.x - c.x, a.y - c.y}, v{b.x - c.x, b.y - c.y};
  int n = std::max(2, (int)std::ceil(std::sqrt(std::hypot(u.x, u.y)) * 1.5f));
  round(c.x, c.y, u, v, kPi / 2, n, true);
}
// Its points are every three degrees, wherever it starts and ends. So when one end moves, the rest of it stays the same.
void Canvas::arc(float r, float a0, float a1) {
  static V2 all[120];
  if (all[0].y == 0) for (int i = 0; i < 120; i++) all[i] = {std::sin(i * 3 * kRad), -std::cos(i * 3 * kRad)};
  const int way = a1 < a0 ? -1 : 1;
  add(polar(r, a0));
  for (int i = way > 0 ? (int)std::floor(a0 / 3) + 1 : (int)std::ceil(a0 / 3) - 1; (a1 - i * 3) * way > 0; i += way) { const V2& p = all[(i % 120 + 120) % 120]; add(120 + p.x * r, 120 + p.y * r); }
  add(polar(r, a1));
}
void Canvas::ring(float a0, float a1, float ri, float ro, float c0, float c1, Rgb color, float alpha) {
  float len = (a1 - a0) * kRad * ri;
  if (len < c0 + c1 + .5f) { c0 = c1 = std::max(0.f, (len - .5f) / 2); if (a1 - a0 < .4f) return; }
  auto o = [](float c, float r) { return c / r / kRad; };
  arc(ro, a0 + o(c0, ro), a1 - o(c1, ro));
  if (c1 > 0) corner(polar(ro, a1 - o(c1, ro)), polar(ro, a1), polar(ro - c1, a1));
  if (c1 > 0) corner(polar(ri + c1, a1), polar(ri, a1), polar(ri, a1 - o(c1, ri)));
  arc(ri, a1 - o(c1, ri), a0 + o(c0, ri));
  if (c0 > 0) corner(polar(ri, a0 + o(c0, ri)), polar(ri, a0), polar(ri + c0, a0));
  if (c0 > 0) corner(polar(ro - c0, a0), polar(ro, a0), polar(ro, a0 + o(c0, ro)));
  fill(color, alpha);
}
void Canvas::dot(float x, float y, float r, Rgb color, float alpha) {
  int n = std::max(12, (int)std::ceil(kPi / std::sqrt(.1f / r)));
  round(x, y, {r, 0}, {0, r}, 2 * kPi, n, false);
  fill(color, alpha);
}
void Canvas::line(float x0, float y0, float x1, float y1, float width, Rgb color, float alpha) {
  const float dx = x1 - x0, dy = y1 - y0, length = std::hypot(dx, dy), r = width / 2;
  if (length < .01f) { dot(x0, y0, r, color, alpha); return; }
  const V2 on = {dx / length * r, dy / length * r}, side = {on.y, -on.x};
  round(x1, y1, side, on, kPi, 8, true);
  round(x0, y0, {-side.x, -side.y}, {-on.x, -on.y}, kPi, 8, true);
  fill(color, alpha);
}
void Canvas::stroke(const V2* p, const float* width, int n, Rgb color, float alpha) {
  if (n < 2) return;
  auto side = [&](int i, float way) {
    const V2 a = p[std::max(0, i - 1)], b = p[std::min(n - 1, i + 1)];
    const float dx = b.x - a.x, dy = b.y - a.y, l = std::max(.001f, std::hypot(dx, dy)), r = width[i] / 2 * way;
    return V2{dy / l * r, -dx / l * r};
  };
  auto cap = [&](int i, float way) { const V2 u = side(i, way); round(p[i].x, p[i].y, u, {-u.y, u.x}, kPi, width[i] > 2 ? 7 : 4, true); };
  for (int i = 1; i < n - 1; i++) { const V2 u = side(i, 1); add(p[i].x + u.x, p[i].y + u.y); }
  cap(n - 1, 1);
  for (int i = n - 2; i > 0; i--) { const V2 u = side(i, -1); add(p[i].x + u.x, p[i].y + u.y); }
  cap(0, -1);
  fill(color, alpha);
}
void Canvas::shape(const V2* p, int n, float r, Rgb color, float alpha) {
  for (int i = 0; i < n; i++) {
    const V2 at = p[i];
    auto near = [&](V2 to) { const float l = std::max(.001f, std::hypot(to.x - at.x, to.y - at.y)), d = std::min(r, l / 2) / l; return V2{at.x + (to.x - at.x) * d, at.y + (to.y - at.y) * d}; };
    const V2 a = near(p[(i + n - 1) % n]), b = near(p[(i + 1) % n]);
    for (int k = 0; k < 5; k++) { const float t = k / 4.f, u = 1 - t; add(u * u * a.x + 2 * u * t * at.x + t * t * b.x, u * u * a.y + 2 * u * t * at.y + t * t * b.y); }
  }
  fill(color, alpha);
}
void Canvas::box(float x, float y, float w, float h, float r, Rgb color, float alpha) {
  r = std::min({r, w / 2, h / 2});
  corner({x + w - r, y}, {x + w, y}, {x + w, y + r});
  corner({x + w, y + h - r}, {x + w, y + h}, {x + w - r, y + h});
  corner({x + r, y + h}, {x, y + h}, {x, y + h - r});
  corner({x, y + r}, {x, y}, {x + r, y});
  fill(color, alpha);
}
void Canvas::below(float y0, float y1, Rgb color, float alpha) { add(0, y0); add(240, y0); add(240, y1); add(0, y1); fill(color, alpha); }
void Canvas::blob(float r, int lobes, float depth, float turn, float cy, Rgb color) {
  float b = r / (1 + depth);
  for (int i = 0; i < 150; i++) {
    float t = i * 2.4f * kRad, q = b * (1 + depth * std::cos(lobes * t)), a = t + turn * kRad;
    add(120 + q * std::cos(a), cy + q * std::sin(a));
  }
  fill(color, 1);
}
void Canvas::cookie(float x, float y, float r, int lobes, float depth, float turn, Rgb color, float alpha) {
  const int n = std::max(48, lobes * 10);
  const float b = r / (1 + depth);
  for (int i = 0; i < n; i++) {
    const float t = i * 2 * kPi / n, q = b * (1 + depth * std::cos(lobes * t)), a = t + (turn - 90) * kRad;
    add(x + q * std::cos(a), y + q * std::sin(a));
  }
  fill(color, alpha);
}
// One shape becomes the next and turns 140 degrees meanwhile. The change springs, and turns it 90 degrees more.
void Canvas::loader(float x, float y, float r, float seconds, Rgb color) {
  constexpr float kEach = .65f, w = 14.142f, z = .6f, d = w * .8f;
  const float steps = seconds / kEach, share = steps - std::floor(steps), t = share * kEach;
  const float to = 1 - std::exp(-z * w * t) * (std::cos(d * t) + z * w / d * std::sin(d * t));
  const int i = (int)std::floor(steps), points = std::size(loadingShapes[0]), n = std::size(loadingShapes);
  const auto &a = loadingShapes[i % n], &b = loadingShapes[(i + 1) % n];
  const float turn = std::fmod(steps * 140 + 90 * (i - 1 + to - share), 360.f) * kRad;
  for (int p = 0; p < points; p++) {
    const float q = (a[p] + (b[p] - a[p]) * clampf(to, 0, 1)) / 1000 * r, angle = p * 2 * kPi / points + turn;
    add(x + std::cos(angle) * q, y + std::sin(angle) * q);
  }
  fill(color, 1);
}
void Canvas::squircle(float r, float cy, Rgb color, float cut) {
  static V2 shape[180];
  if (shape[0].x == 0) for (int i = 0; i < 180; i++) {
    float t = i * 2 * kRad, c = std::fabs(std::cos(t)), s = std::fabs(std::sin(t)), q = 1 / std::pow(std::pow(c, 4.5f) + std::pow(s, 4.5f), 1 / 4.5f);
    shape[i] = {q * std::cos(t), q * std::sin(t)};
  }
  for (auto& p : shape) add(120 + r * p.x, std::min(cy + r * p.y, cut));
  fill(color, 1);
}

// ---- letters and icons

template <class At> void Canvas::outline(uint32_t f, int count, At at) {
  auto curve = [&](V2 a, V2 c, V2 b) {
    float bend = std::hypot(a.x - 2 * c.x + b.x, a.y - 2 * c.y + b.y);
    int n = std::clamp((int)std::ceil(std::sqrt(bend / .3f)), 1, 8);
    for (int i = 1; i <= n; i++) { float t = (float)i / n, u = 1 - t; add(u * u * a.x + 2 * u * t * c.x + t * t * b.x, u * u * a.y + 2 * u * t * c.y + t * t * b.y); }
  };
  auto half = [](V2 a, V2 b) { return V2{(a.x + b.x) / 2, (a.y + b.y) / 2}; };
  for (int s = 0; s < count;) {
    int e = s;
    while (!(outlineFlags[f + e] & 2)) e++;
    int n = e - s + 1;
    auto on = [&](int i) { return outlineFlags[f + s + (i % n)] & 1; };
    auto p = [&](int i) { return at(s + (i % n)); };
    int start = 0;
    while (start < n && !on(start)) start++;
    V2 cur = start < n ? p(start) : half(p(0), p(n - 1));
    if (start == n) start = -1;
    add(cur);
    for (int k = 1; k <= n; k++) {
      int i = start + k;
      if (on(i)) { cur = p(i); if (k < n || start < 0) add(cur); }
      else { V2 c = p(i), to = on(i + 1) ? p(i + 1) : half(c, p(i + 1)); curve(cur, c, to); cur = to; if (on(i + 1)) k++; }
    }
    close();
    s = e + 1;
  }
}
void Canvas::icon(Icon which, float x, float y, float size, Rgb color, float alpha, float turn) {
  if (which == Icon::none || alpha <= 0) return;
  const IconShape& g = iconShapes[(int)which];
  const float k = size / 24 / 64, h = size / 2, cs = turn ? std::cos(turn * kRad) : 1, sn = turn ? std::sin(turn * kRad) : 0;
  outline(g.flags, g.points, [&](int i) { const int16_t* p = outlineXY + (g.xy + i) * 2; const float u = p[0] * k - h, v = p[1] * k - h; return V2{x + u * cs - v * sn, y + u * sn + v * cs}; });
  fill(color, alpha);
}

static uint32_t next(const char*& s) {
  uint8_t c = *s++;
  if (c < 0x80) return c;
  int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
  uint32_t v = c & (0x3F >> more);
  while (more-- && (*s & 0xC0) == 0x80) v = v << 6 | (*s++ & 0x3F);
  return v;
}
static const Glyph* find(const Glyph* set, int count, uint32_t code) {
  auto g = std::lower_bound(set, set + count, code, [](const Glyph& a, uint32_t c) { return a.code < c; });
  return g < set + count && g->code == code ? g : nullptr;
}
static const Glyph* letter(uint32_t c) {
  if (c == 0xA0 || c == 0x202F) c = ' ';  // ones that don't break a line
  if (c == 0x2010 || c == 0x2011) c = '-';
  const Glyph* g = find(textGlyphs, textGlyphsCount, c);
  return g ? g : find(textGlyphs, textGlyphsCount, 0xB7);  // a letter the font doesn't have
}
static float kern(uint32_t a, uint32_t b) {
  if (a > 126 || b > 126) return 0;
  uint16_t k = a << 8 | b;
  auto p = std::lower_bound(kerns, kerns + kernCount, k, [](const Kern& q, uint16_t v) { return q.pair < v; });
  return p < kerns + kernCount && p->pair == k ? p->quarter * 4 : 0;
}
static float weightMix(float w) { return clampf((w - 450) / 200, 0, 1); }

float Canvas::width(const std::string& s, float size, float weight) {
  float w = 0, m = weightMix(weight);
  uint32_t last = 0;
  for (const char* p = s.c_str(); *p;) { uint32_t c = next(p); const Glyph* g = letter(c); w += g->advance[0] + (g->advance[1] - g->advance[0]) * m + (last ? kern(last, c) : 0); last = c; }
  return w * size / 2048;
}
std::string Canvas::fit(const std::string& s, float room, float size) {
  if (width(s, size) <= room) return s;
  std::string t = s;
  while (!t.empty()) {
    do t.pop_back(); while (!t.empty() && ((uint8_t)t.back() & 0xC0) == 0x80);
    if (!t.empty() && (uint8_t)t.back() >= 0xC0) t.pop_back();
    if (width(t + "…", size) <= room) break;
  }
  while (!t.empty() && t.back() == ' ') t.pop_back();
  return t + "…";
}
void Canvas::text(const std::string& s, float x, float y, float size, Rgb color, float weight, Align align, float alpha) {
  if (s.empty() || alpha <= .01f) return;
  if (align == Align::center) x -= width(s, size, weight) / 2;
  if (placed && alpha > .5f) placed->push_back({s, x, x + width(s, size, weight), y, size, clip_});
  float k = size / 2048, m = weightMix(weight);
  uint32_t last = 0;
  for (const char* p = s.c_str(); *p;) {
    uint32_t c = next(p);
    const Glyph* g = letter(c);
    if (last) x += kern(last, c) * k;
    const int16_t *a = outlineXY + g->xy * 2, *b = a + g->points * 2;
    outline(g->flags, g->points, [&](int i) { return V2{x + (a[i * 2] + (b[i * 2] - a[i * 2]) * m) * k, y - (a[i * 2 + 1] + (b[i * 2 + 1] - a[i * 2 + 1]) * m) * k}; });
    x += (g->advance[0] + (g->advance[1] - g->advance[0]) * m) * k;
    last = c;
  }
  fill(color, alpha, kBold);
}
void Canvas::big(const std::string& s, const std::string& unit, float x, float y, float size, Rgb color, float weight, float wide) {
  // Six drawings of each letter: three weights, each narrow and wide. Blend the four around the one we want.
  int row = weight > 500 ? 1 : 0;
  float t = row ? clampf((weight - 500) / 300, 0, 1) : clampf((weight - 300) / 200, 0, 1), q = clampf((wide - 82) / 44, 0, 1);
  float f[4] = {(1 - t) * (1 - q), (1 - t) * q, t * (1 - q), t * q};
  int m = row * 2;
  auto advance = [&](const Glyph* g) { float a = 0; for (int i = 0; i < 4; i++) a += g->advance[m + i] * f[i]; return a; };
  auto measure = [&](const std::string& str, float z) { float w = 0; for (const char* p = str.c_str(); *p;) if (auto g = find(bigGlyphs, bigGlyphsCount, next(p))) w += advance(g); return w * z / 2048; };
  float small = size * .42f, total = measure(s, size) + (unit.empty() ? 0 : 2 + measure(unit, small));
  x -= total / 2;
  if (placed) placed->push_back({s + unit, x, x + total, y, size, clip_});
  auto draw = [&](const std::string& str, float z) {
    float k = z / 2048;
    for (const char* p = str.c_str(); *p;) {
      const Glyph* g = find(bigGlyphs, bigGlyphsCount, next(p));
      if (!g) continue;
      const int16_t* base = outlineXY + g->xy * 2;
      outline(g->flags, g->points, [&](int i) {
        float px = 0, py = 0;
        for (int j = 0; j < 4; j++) { const int16_t* a = base + ((m + j) * g->points + i) * 2; px += a[0] * f[j]; py += a[1] * f[j]; }
        return V2{x + px * k, y - py * k};
      });
      x += advance(g) * k;
    }
  };
  draw(s, size);
  if (!unit.empty()) { x += 2; draw(unit, small); }
  fill(color, 1, kBold);
}
int Canvas::bigSpots(const std::string& s, float x, float size, float weight, float wide, V2* out, int most) {
  const int m = weight > 500 ? 2 : 0;
  const float t = m ? clampf((weight - 500) / 300, 0, 1) : clampf((weight - 300) / 200, 0, 1), q = clampf((wide - 82) / 44, 0, 1);
  const float f[4] = {(1 - t) * (1 - q), (1 - t) * q, t * (1 - q), t * q};
  int n = 0;
  float at = 0;
  for (const char* p = s.c_str(); *p && n < most;) if (auto g = find(bigGlyphs, bigGlyphsCount, next(p))) {
    float a = 0;
    for (int i = 0; i < 4; i++) a += g->advance[m + i] * f[i] * size / 2048;
    out[n++] = {at + a / 2, a}; at += a;
  }
  for (int i = 0; i < n; i++) out[i].x += x - at / 2;
  return n;
}
void Canvas::curved(const std::string& room, const std::string& name, Rgb roomColor, Rgb nameColor) {
  const float r = 101, size = 15, k = size / 2048, gap = room.empty() ? 0 : 7.5f;
  float along = -(width(room, size) + gap + width(name, size)) / 2;
  auto put = [&](const std::string& s, Rgb color) {
    float m = weightMix(600);
    uint32_t last = 0;
    for (const char* p = s.c_str(); *p;) {
      uint32_t c = next(p);
      const Glyph* g = letter(c);
      if (last) along += kern(last, c) * k;
      float adv = (g->advance[0] + (g->advance[1] - g->advance[0]) * m) * k, a = (along + adv / 2) / r, cs = std::cos(a), sn = std::sin(a);
      const int16_t *p0 = outlineXY + g->xy * 2, *p1 = p0 + g->points * 2;
      outline(g->flags, g->points, [&](int i) {
        float gx = (p0[i * 2] + (p1[i * 2] - p0[i * 2]) * m) * k - adv / 2, gy = (p0[i * 2 + 1] + (p1[i * 2 + 1] - p0[i * 2 + 1]) * m) * k + r;
        return V2{120 + gx * cs + gy * sn, 120 + gx * sn - gy * cs};
      });
      along += adv;
      last = c;
    }
    if (!s.empty()) fill(color, 1, kBold);
  };
  put(room, roomColor);
  along += gap;
  put(name, nameColor);
}

// ---- the logo's colors

// Works the colors out where they are needed. As they move, that's a few rows for each picture and the next ones for the next, so
// no picture takes long. Rows next to each other are never far apart in time, and between them the colors are even.
void Canvas::refresh(uint64_t colored, uint64_t moving) {
  constexpr int kEach = kSharp > 1 ? 4 : 12;  // the larger dial has to copy what changed into three pictures, which takes it longest
  static_assert(kStep % kBand == 0, "a strip lies between two rows");
  auto rowsOf = [](uint64_t strips) { uint32_t rows = 0; for (int b = 0; b < kBands; b++) if (strips >> b & 1) rows |= 3u << b * kBand / kStep; return rows; };
  uint32_t where = 2166136261u;
  for (const float f : {(float)field.ring, field.y, field.size, slide, zoom}) where = (where ^ std::bit_cast<uint32_t>(f)) * 16777619u;
  if (where != where_) { where_ = where; ready_ = 0; }
  const uint32_t time = std::lround(field.time * 1000), flows = rowsOf(moving);
  uint32_t rows = rowsOf(colored) & ~ready_;
  for (int j = 0; j < kGrid; j++) if (flows >> j & 1 && std::abs((int)(time - times_[j])) > 400) rows |= 1u << j;  // left alone for a while
  for (int k = 0, from = next_; k < kGrid && std::popcount(rows) < kEach; k++) {
    const int j = (from + k) % kGrid;
    if (flows >> j & 1 && times_[j] != time) { rows |= 1u << j; next_ = (j + 1) % kGrid; }
  }
  for (int j = 0; j < kGrid; j++) if (rows >> j & 1) times_[j] = time;
  ready_ |= rows;
  if (rows) colorGrid(rows);
}
void Canvas::colorGrid(uint32_t rows) {
  struct { float x, y; Rgb color; } lights[5];
  const float t = field.time, step = t * .3f;
  for (int i = 0; i < 5; i++) {  // all the same way around, so only colors that are neighbours in the logo mix
    const float a = t * .6f + i * .4f * kPi + .3f * std::sin(t * .8f + i * 2.1f), far = 27 + 8 * std::sin(t * 1.1f + i * 1.7f);
    lights[i] = {std::cos(a) * far, std::sin(a) * far, logoColor(step + i + 1)};
  }
  const Rgb under = logoColor(step);
  for (int j = 0; j < kGrid; j++) for (int i = 0; i < kGrid && rows >> j & 1; i++) {
    const float x = (i * kStep - 120 - slide) / zoom, y = (j * kStep - 120) / zoom, away = std::sqrt(x * x + y * y);
    float c[3] = {(float)(under >> 16 & 255), (float)(under >> 8 & 255), (float)(under & 255)};
    if (field.ring && away > kRing - 4) {
      const float angle = std::atan2(x, -y) / kRad;
      if (std::fabs(angle) < 150) {
        const Rgb k = logoColor(clampf((angle + 138) / 276, 0, 1) * 5);
        for (int n = 0; n < 3; n++) grid_[j][i][n] = k >> (16 - 8 * n) & 255;
        continue;
      }
    }
    for (auto& l : lights) {
      const float dx = x / field.size - l.x, dy = (y + 120 - field.y) / field.size - l.y, dd = dx * dx + dy * dy;
      if (dd >= 40 * 40) continue;
      const float d = std::sqrt(dd) / 40, a = d < .45f ? .95f - d / .45f * .4f : 1 - d;
      for (int n = 0; n < 3; n++) c[n] += ((l.color >> (16 - 8 * n) & 255) - c[n]) * a;
    }
    // Colors from opposite sides turn grey where they meet, so those places get some color back.
    const float most = std::max({c[0], c[1], c[2]}), least = std::min({c[0], c[1], c[2]}), middle = (most + least) / 2, more = clampf(56 / std::max(most - least, 1.f), 1, 1.5f);
    for (int n = 0; n < 3; n++) grid_[j][i][n] = (uint8_t)clampf(middle + (c[n] - middle) * more + .5f, 0, 255);
  }
}
// The colors of a shape along some rows. They change so little that these rows, and as many pixels next to each other, have the same.
void Canvas::colorLine(Brush& brush, const Shape& s, int row) const {
  constexpr int n = kStep * kSharp, kTimes = n / kSame;
  const int j = row / n, at = (row % n + kSame / 2) * 256 / n, share = s.color >> 24;
  // Mixed with what is under it at both ends of a step, it is mixed everywhere in between.
  auto mixed = [&](int i, int k) {
    const int v = grid_[j][i][k] * (256 - at) + grid_[j + 1][i][k] * at, under = (s.color >> (16 - 8 * k) & 255) * 256;
    return share == 255 ? v : under + (v - under) * share / 255;
  };
  int i = s.x0 / n, b[3] = {mixed(i, 0), mixed(i, 1), mixed(i, 2)};
  for (uint8_t* p = brush.line[i * n]; i * n < s.x1; i++) {
    int v[3], by[3];
    for (int k = 0; k < 3; k++) { const int a = b[k]; b[k] = mixed(i + 1, k); by[k] = (b[k] - a) * 2; v[k] = a * kTimes * 2 + by[k] / 2; }
    for (int q = 0; q < kTimes; q++) {
      const uint32_t c0 = (uint32_t)v[0] / (512 * kTimes), c1 = (uint32_t)v[1] / (512 * kTimes), c2 = (uint32_t)v[2] / (512 * kTimes);
      for (int x = 0; x < kSame; x++, p += 3) { p[0] = c0; p[1] = c1; p[2] = c2; }
      v[0] += by[0]; v[1] += by[1]; v[2] += by[2];
    }
  }
}

// ---- drawing strips

uint64_t Canvas::finish() {
  groups_.resize(points_.size() / kGroup);
  for (size_t g = 0; g < groups_.size(); g++) {
    const P* p = &points_[g * kGroup];
    int16_t y0 = p->y, y1 = p->y;
    for (int i = 1; i < kGroup; i++) { y0 = std::min(y0, p[i].y); y1 = std::max(y1, p[i].y); }
    groups_[g] = {y0, y1};
  }
  auto seen = [](const Shape& s) { return s.alpha > 0 && s.x1 > s.x0 && s.y1 > s.y0; };
  uint64_t colored = 0, moving = 0;  // strips with the logo's colors
  for (auto& s : shapes_) if (s.color >> 24 && seen(s)) for (int b = s.y0 / kTall; b <= (s.y1 - 1) / kTall; b++) { colored |= 1ull << b; if (!s.still) moving |= 1ull << b; }
  if (colored) refresh(colored, moving);

  // A strip is painted again if anything in it changed. Only the edges that go through it matter, and only the part of them that does.
  constexpr int kUnits = kBand * 64;
  uint32_t now[kBands];
  uint64_t dirty = 0;
  for (auto& h : now) h = 2166136261u;
  auto mixin = [](uint32_t& h, uint32_t v) { h = (h ^ v) * 16777619u; h ^= h >> 15; };
  auto both = [](int a, int b) { return (uint32_t)(uint16_t)a | (uint32_t)(uint16_t)b << 16; };
  for (auto& s : shapes_) {
    if (!seen(s)) continue;
    uint32_t look = 2166136261u;
    mixin(look, s.color); mixin(look, std::bit_cast<uint32_t>(s.alpha)); mixin(look, std::bit_cast<uint32_t>(s.bold));
    if (s.color >> 24) mixin(look, where_);
    for (int b = s.y0 / kTall; b <= (s.y1 - 1) / kTall; b++) {
      const int top = b * kTall, j = b * kBand / kStep;
      mixin(now[b], look);
      mixin(now[b], std::bit_cast<uint32_t>(clampf(s.clip * kSharp - top, 0, kTall)));
      mixin(now[b], both(std::max(0, s.y0 - top), std::min(kTall, s.y1 - top)));
      if (s.color >> 24 && !s.still) { mixin(now[b], times_[j]); mixin(now[b], times_[j + 1]); }
    }
    uint32_t i = s.first;
    for (uint32_t c = 0; c < s.ends; c++) {
      const uint32_t end = ends_[s.end0 + c];
      for (P p = points_[end - 1]; i < end; i++) {
        const P q = points_[i];
        const int y0 = std::min(p.y, q.y), y1 = std::max(p.y, q.y);
        for (int b = std::max(0, y0 / kUnits); b < kBands && b * kUnits < y1; b++) {
          if (p.x != q.x) { mixin(now[b], both(p.x, p.y)); mixin(now[b], both(q.x, q.y)); }
          else { mixin(now[b], (uint16_t)p.x); mixin(now[b], both(std::clamp(p.y - b * kUnits, 0, kUnits), std::clamp(q.y - b * kUnits, 0, kUnits))); }
        }
        p = q;
      }
    }
  }
  for (int b = 0; b < kBands; b++) { if (now[b] != last_[b]) dirty |= 1ull << b; last_[b] = now[b]; }
  return dirty;
}

// Adds how much of each pixel lies to the right of one edge. Summed along a row, that is the pixel's coverage.
constexpr float kUnit = 64.f / kSharp;

static inline void edge(Brush& brush, float x0, float y0, float x1, float y1) {
  if (y0 == y1) return;
  float dir = 1;
  if (y0 > y1) { std::swap(x0, x1); std::swap(y0, y1); dir = -1; }
  if (y1 <= 0 || y0 >= kTall) return;
  float slope = (x1 - x0) / (y1 - y0), x = x0;
  if (y0 < 0) { x -= y0 * slope; y0 = 0; }
  int last = kTall;
  if (y1 < kTall) { last = (int)y1; if (last < y1) last++; }
  for (int y = (int)y0; y < last; y++) {
    float dy = std::min(y + 1.f, y1) - std::max((float)y, y0), to = x + slope * dy, d = dy * dir;
    float a = std::max(std::min(x, to), 0.f), b = std::min(std::max(x, to), (float)kWide);
    float* row = brush.cover[y];
    x = to;
    if (b <= 0) { row[0] += d; brush.mark(y, 0, 0); brush.from[y] = 0; brush.to[y] = std::max<int16_t>(brush.to[y], 1); continue; }
    if (a >= kWide) continue;
    int i0 = (int)a, i1 = (int)b;
    if (i1 < b) i1++;
    const int end_at = std::max(i0 + 1, i1);  // the last pixel it changes
    if (i0 < brush.from[y]) brush.from[y] = i0;
    if (end_at + 1 > brush.to[y]) brush.to[y] = end_at + 1;
    brush.mark(y, i0, end_at);
    if (i1 <= i0 + 1) { float m = (a + b) / 2 - i0; row[i0] += d * (1 - m); row[i0 + 1] += d * m; continue; }
    float s = 1 / (b - a), f0 = a - i0, first = .5f * s * (1 - f0) * (1 - f0), f1 = b - i1 + 1, end = .5f * s * f1 * f1;
    row[i0] += d * first;
    if (i1 == i0 + 2) row[i0 + 1] += d * (1 - first - end);
    else {
      float second = s * (1.5f - f0);
      row[i0 + 1] += d * (second - first);
      for (int i = i0 + 2; i < i1 - 1; i++) row[i] += d * s;
      row[i1 - 1] += d * (1 - (second + (i1 - i0 - 3) * s) - end);
    }
    row[i1] += d * end;
  }
}
typedef uint32_t __attribute__((may_alias)) Bits;

// Paints n pixels that are all covered equally. "much" is out of 256, and the row starts at "start".
static inline void paint(uintptr_t start, uint8_t* p, int n, int r, int g, int b, int much) {
  if (much >= 256) {
    if (r == g && g == b) { std::memset(p, r, n * 3); return; }
    for (; n > 0 && (uintptr_t)p % 12 != start % 12; n--, p += 3) { p[0] = r; p[1] = g; p[2] = b; }
    if (n >= 4) {  // four pixels are three words
      alignas(4) uint8_t four[12];
      for (int i = 0; i < 12; i += 3) { four[i] = r; four[i + 1] = g; four[i + 2] = b; }
      const Bits *w = (const Bits*)four, w0 = w[0], w1 = w[1], w2 = w[2];
      for (; n >= 4; n -= 4, p += 12) { Bits* to = (Bits*)p; to[0] = w0; to[1] = w1; to[2] = w2; }
    }
    for (; n > 0; n--, p += 3) { p[0] = r; p[1] = g; p[2] = b; }
    return;
  }
  for (; n > 0; n--, p += 3) {
    p[0] += ((r - p[0]) * much + 128) >> 8; p[1] += ((g - p[1]) * much + 128) >> 8; p[2] += ((b - p[2]) * much + 128) >> 8;
  }
}

// The same with the logo's colors, which are ready in "line".
static inline void paint(const uint8_t* line, uint8_t* p, int n, int much) {
  if (much >= 256) { std::memcpy(p, line, n * 3); return; }
  for (int i = 0; i < n * 3; i++) p[i] += ((line[i] - p[i]) * much + 128) >> 8;
}

void Canvas::paint(int band, Brush& brush) const {
  const int top = band * kTall;
  std::memset(brush.rgb, 0, sizeof brush.rgb);
  brush.used = 0;
  bool colored = false;
  auto put = [&](int y, int x, int n, int r, int g, int b, int much) {
    if (colored) dial::paint(brush.line[x], brush.rgb[y][x], n, much);
    else dial::paint((uintptr_t)brush.rgb[y], brush.rgb[y][x], n, r, g, b, much);
    brush.used |= (2u << (x + n - 1) / kPart) - (1u << x / kPart);
  };
  for (auto& s : shapes_) {
    if (s.alpha <= 0 || s.y1 <= top || s.y0 >= top + kTall || s.x1 <= s.x0) continue;
    for (int y = 0; y < kTall; y++) { brush.from[y] = kWide; brush.to[y] = 0; }
    const int above = top * 64 / kSharp, below = (top + kTall) * 64 / kSharp;
    uint32_t i = s.first;
    for (uint32_t c = 0; c < s.ends; c++) {
      uint32_t end = ends_[s.end0 + c];
      const P* p = &points_[end - 1];
      while (i < end) {
        // Most points are far above or below this strip. A whole group is, if its first line ends there and all others start there.
        if (i % kGroup == 0 && i + kGroup <= end) {
          const Span& g = groups_[i / kGroup];
          if ((g.y1 <= above && p->y <= above) || (g.y0 >= below && p->y >= below)) { i += kGroup; p = &points_[i - 1]; continue; }
        }
        const P* q = &points_[i++];
        if (p->y != q->y && (p->y > above || q->y > above) && (p->y < below || q->y < below)) edge(brush, p->x / kUnit, p->y / kUnit - top, q->x / kUnit, q->y / kUnit - top);
        p = q;
      }
    }
    const int y0 = std::max(0, s.y0 - top), y1 = std::min(kTall, s.y1 - top);
    colored = s.color >> 24;
    int ready = -1;
    const int r = (s.color >> 16) & 255, g = (s.color >> 8) & 255, bl = s.color & 255;
    for (int y = 0; y < kTall; y++) {
      float* row = brush.cover[y];
      const int from = brush.from[y], to = std::min<int>(brush.to[y], kWide);
      if (from >= brush.to[y]) continue;
      if (colored && ready != y / kSame) { ready = y / kSame; colorLine(brush, s, top + ready * kSame); }
      const float k = y >= y0 && y < y1 ? s.alpha * clampf(top + y + 1 - s.clip * kSharp, 0, 1) : 0;
      // The coverage stays the same from one edge to the next, so whole runs are painted at once.
      float sum = 0;
      int run = from;
      auto paint_to = [&](int x) {
        float a = std::min(std::fabs(sum), 1.f);
        a *= (1 + s.bold * (1 - a)) * k;
        const int much = (int)(a * 256 + .5f);
        if (much > 0 && x > run) put(y, run, x - run, r, g, bl, much);
      };
      for (int w = from >> 5; w <= (brush.to[y] - 1) >> 5; w++) {
        uint32_t left = brush.edges[y][w];
        brush.edges[y][w] = 0;
        while (left) {
          const int first = __builtin_clz(left), x = w * 32 + first;
          left ^= 0x80000000u >> first;
          if (x < to) { if (k > 0) paint_to(x); sum += row[x]; run = x; }
          row[x] = 0;
        }
      }
      if (k > 0) {
        paint_to(to);
        // It goes on past the right side of the screen.
        const int much = (int)(std::min(std::fabs(sum), 1.f) * k * 256 + .5f);
        if (much > 0 && to < s.x1) put(y, to, s.x1 - to, r, g, bl, much);
      }
    }
  }
}

// The display has 32 shades of red and blue and 64 of green. Rounding to those tints the greys,
// so neighbours round up or down in a fixed pattern that is too fine to see. It repeats every
// four pixels, so four that look like the four before them come out the same.
void Canvas::convert(const Brush& brush, int y, int x, int count, uint16_t* out) {
  static const uint8_t pattern[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  const Bits* four = (const Bits*)brush.rgb[y][x];
  for (int n = 0; n < count; n += 4, four += 3, out += 4) {
    if (n && four[0] == four[-3] && four[1] == four[-2] && four[2] == four[-1]) { std::memcpy(out, out - 4, 8); continue; }
    if (!(four[0] | four[1] | four[2])) { std::memset(out, 0, 8); continue; }
    const uint8_t* p = (const uint8_t*)four;
    if (const uint32_t c = four[0] << 8 >> 8; four[0] == (c | c << 24) && four[1] == (c >> 8 | c << 16) && four[2] == (c >> 16 | c << 8)) {  // all four are the same
      const uint32_t r = p[0] * 7967 + 2048, g = p[1] * 16191 + 2048, b = p[2] * 7967 + 2048;
      for (int i = 0; i < 4; i++) { const uint32_t t = pattern[y & 3][i] * 4096; out[i] = (r + t) >> 16 << 11 | (g + t) >> 16 << 5 | (b + t) >> 16; }
      continue;
    }
    for (int i = 0; i < 4; i++, p += 3) {
      const uint32_t t = pattern[y & 3][i] * 4096 + 2048;
      out[i] = (p[0] * 7967 + t) >> 16 << 11 | (p[1] * 16191 + t) >> 16 << 5 | (p[2] * 7967 + t) >> 16;
    }
  }
}

}  // namespace dial
