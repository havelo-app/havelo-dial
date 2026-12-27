// Draws smooth shapes and text into the dial's 240 x 240 screen, one strip at a time.
// A frame is first collected as a list of shapes. Only strips whose shapes changed are drawn again.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "assets.h"

namespace dial {

using Rgb = uint32_t;  // 0xRRGGBB
constexpr int kSize = 240, kBand = 16, kBands = kSize / kBand;
#ifndef HAVELO_SHARP
#define HAVELO_SHARP 1
#endif
constexpr int kSharp = HAVELO_SHARP, kWide = kSize * kSharp, kTall = kBand * kSharp;  // the web page draws with twice the pixels
constexpr float kPi = 3.14159265f, kRad = kPi / 180;

struct V2 { float x, y; };
enum class Align : uint8_t { left, center };

Rgb mix(Rgb a, Rgb b, float t);
Rgb hue(float degrees, float rich = 100);
Rgb kelvin(float k);
inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

class Canvas {
 public:
  // Moves everything: sideways while swiping, slightly smaller while pressed.
  float slide = 0, zoom = 1, fade = 1;

  void begin();
  void reserve(size_t points, size_t outlines, size_t shapes) { points_.reserve(points); ends_.reserve(outlines); shapes_.reserve(shapes); }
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
  uint32_t finish();
  // Draws one strip as RGB565 into 240 x 16 pixels (kWide x kTall).
  void render(int band, uint16_t* out);
  // The same strip in full color, until the next one is drawn. 3 bytes a pixel.
  const uint8_t* fullColor() const { return &rgb_[0][0][0]; }
  size_t shapes() const { return shapes_.size(); }
  size_t points() const { return points_.size(); }
  void redrawAll() { for (auto& h : last_) h = 0; }

 private:
  struct P { int16_t x, y; };
  struct Shape { uint32_t end0, ends, first; Rgb color; float alpha, clip, bold; int16_t x0, y0, x1, y1; };
  std::vector<P> points_;
  std::vector<uint32_t> ends_;
  std::vector<Shape> shapes_;
  uint32_t last_[kBands] = {};
  float clip_ = -1000;
  float cover_[kTall][kWide + 2] = {};
  int16_t from_[kTall], to_[kTall];  // where in each row a shape has edges
  alignas(4) uint8_t rgb_[kTall][kWide][3];

  void add(float x, float y);
  void add(V2 p) { add(p.x, p.y); }
  void close();
  void fill(Rgb color, float alpha, float bold = 0);
  void corner(V2 from, V2 at, V2 to);
  void arc(float r, float a0, float a1);
  void edge(float x0, float y0, float x1, float y1);
  void round(float cx, float cy, V2 u, V2 v, float angle, int steps, bool last);
  template <class At> void outline(uint32_t flags, int count, At at);
  uint32_t open_ = 0, shapeEnd_ = 0;
};

}  // namespace dial
