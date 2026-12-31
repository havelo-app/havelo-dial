// Draws smooth shapes and text in 240 x 240 steps, one strip of the screen at a time.
// A frame is first collected as a list of shapes. Only strips whose shapes changed are drawn again.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "assets.h"

namespace dial {

using Rgb = uint32_t;  // 0xRRGGBB. The highest byte is how much of the logo's colors covers it, from 0 to 255
constexpr Rgb multi(int share, Rgb under = 0) { return (Rgb)share << 24 | under; }
#ifndef HAVELO_SHARP
#define HAVELO_SHARP 1
#endif
constexpr int kSharp = HAVELO_SHARP;  // the 2.1" dial and the web page draw with twice the pixels
#ifndef HAVELO_BAND
#define HAVELO_BAND (HAVELO_SHARP > 1 ? 4 : 8)
#endif
constexpr int kSize = 240, kBand = HAVELO_BAND, kBands = kSize / kBand;
constexpr int kWide = kSize * kSharp, kTall = kBand * kSharp;
constexpr int kPart = 16 * kSharp, kParts = kWide / kPart;  // a strip is this many parts next to each other
static_assert(kBands <= 64 && kParts <= 32, "each has its bit");
constexpr float kPi = 3.14159265f, kRad = kPi / 180;

struct V2 { float x, y; };
enum class Align : uint8_t { left, center };

Rgb mix(Rgb a, Rgb b, float t);
Rgb hue(float degrees, float rich = 100);
Rgb kelvin(float k);
Rgb logoColor(float step);  // the logo's colors in their order, again and again
inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

// Where the logo's colors are. They follow the ring, which stays as it is, and everywhere else five soft lights circle, as in Havelo's Assist.
struct Field { bool ring = false; float time = 0, y = 120, size = 2.3f; };
constexpr int kSame = 2 * kSharp, kStep = 8, kGrid = kSize / kStep + 1;  // they are worked out every eight steps, and are even in between

// What it takes to draw one strip. With two of them, both cores of the dial's chip can draw at once.
struct Brush {
  float cover[kTall][kWide + 2] = {};
  int16_t from[kTall], to[kTall];  // where in each row a shape has edges
  uint32_t edges[kTall][(kWide + 2 + 31) / 32] = {};  // and the pixels they go through, the first one in the highest bit
  void mark(int y, int x0, int x1) {
    const int a = x0 >> 5, b = x1 >> 5;
    const uint32_t from_a = ~0u >> (x0 & 31), to_b = ~0u << (31 - (x1 & 31));
    if (a == b) { edges[y][a] |= from_a & to_b; return; }
    edges[y][a] |= from_a;
    for (int i = a + 1; i < b; i++) edges[y][i] = ~0u;
    edges[y][b] |= to_b;
  }
  alignas(4) uint8_t rgb[kTall][kWide][3];
  alignas(4) uint8_t line[kWide][3];  // the logo's colors along a row
  uint32_t used;                   // parts with something in them. All others are black
};

class Canvas {
 public:
  // Moves everything: sideways while swiping, slightly smaller while pressed.
  float slide = 0, zoom = 1, fade = 1;
  Field field;

  void begin();
  void reserve(size_t points, size_t outlines, size_t shapes) { points_.reserve(points); groups_.reserve(points / kGroup); ends_.reserve(outlines); shapes_.reserve(shapes); }
  void clipFrom(float y) { clip_ = y; }  // draw only below this line
  void noClip() { clip_ = -1000; }

  void ring(float a0, float a1, float inner, float outer, float c0, float c1, Rgb color, float alpha = 1);
  void dot(float x, float y, float r, Rgb color, float alpha = 1);
  void line(float x0, float y0, float x1, float y1, float width, Rgb color, float alpha = 1);  // with round ends
  void stroke(const V2* p, const float* width, int count, Rgb color, float alpha = 1);  // through all points, as wide as each says
  void shape(const V2* p, int count, float r, Rgb color, float alpha = 1);  // straight sides, with its corners rounded
  void box(float x, float y, float w, float h, float r, Rgb color, float alpha = 1);
  void below(float y0, float y1, Rgb color, float alpha = 1);
  void blob(float r, int lobes, float depth, float turn, float cy, Rgb color);
  void cookie(float x, float y, float r, int lobes, float depth, float turn, Rgb color, float alpha = 1);
  void loader(float x, float y, float r, float seconds, Rgb color);  // Material's loading indicator
  void squircle(float r, float cy, Rgb color, float cut = kSize);
  void icon(Icon which, float x, float y, float size, Rgb color, float alpha = 1, float turn = 0);

  static float width(const std::string& s, float size, float weight = 600);
  static std::string fit(const std::string& s, float room, float size);
  void text(const std::string& s, float x, float y, float size, Rgb color, float weight = 500,
            Align align = Align::center, float alpha = 1);
  void big(const std::string& s, const std::string& unit, float x, float y, float size, Rgb color,
           float weight, float wide);
  // Where big() puts each letter: its middle and its width.
  static int bigSpots(const std::string& s, float x, float size, float weight, float wide, V2* out, int most);
  void curved(const std::string& room, const std::string& name, Rgb roomColor, Rgb nameColor);

  // For tests: where each piece of text went.
  struct Placed { std::string text; float x0, x1, y, size, clip; };
  std::vector<Placed>* placed = nullptr;

  // Bit n is set when strip n differs from the last frame that was finished.
  uint64_t finish();
  // Draws one strip in full color.
  void paint(int band, Brush& brush) const;
  // Turns count pixels of a row into RGB565, from x on. Both can be divided by four.
  static void convert(const Brush& brush, int y, int x, int count, uint16_t* out);
  // Draws one strip as RGB565 into kWide x kTall pixels.
  static void convert(const Brush& brush, uint16_t* out) { for (int y = 0; y < kTall; y++) convert(brush, y, 0, kWide, out + y * kWide); }
  size_t shapes() const { return shapes_.size(); }
  size_t points() const { return points_.size(); }
  void redrawAll() { for (auto& h : last_) h = 0; }

 private:
  struct P { int16_t x, y; };
  struct Shape { uint32_t end0, ends, first; Rgb color; float alpha, clip, bold; int16_t x0, y0, x1, y1; bool still; };
  std::vector<P> points_;
  static constexpr int kGroup = 16;
  struct Span { int16_t y0, y1; };
  std::vector<Span> groups_;  // how far up and down each 16 points go, so that most can be skipped at once
  std::vector<uint32_t> ends_;
  std::vector<Shape> shapes_;
  uint32_t last_[kBands] = {};
  float clip_ = -1000;
  uint8_t grid_[kGrid][kGrid][3];
  uint32_t times_[kGrid] = {}, where_ = 0, ready_ = 0;  // when each row is from, where the colors were, and the rows that are right for that
  int next_ = 0;
  void refresh(uint64_t colored, uint64_t moving);
  void colorGrid(uint32_t rows);
  void colorLine(Brush& brush, const Shape& s, int row) const;

  void add(float x, float y);
  void add(V2 p) { add(p.x, p.y); }
  void close();
  void fill(Rgb color, float alpha, float bold = 0);
  void corner(V2 from, V2 at, V2 to);
  void arc(float r, float a0, float a1);
  void round(float cx, float cy, V2 u, V2 v, float angle, int steps, bool last);
  template <class At> void outline(uint32_t flags, int count, At at);
  uint32_t open_ = 0, shapeEnd_ = 0;
};

}  // namespace dial
