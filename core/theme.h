// The dial's colors. Lights and thermostats have their own; everything else takes the color people choose.
#pragma once
#include "canvas.h"
#include "model.h"
#include <algorithm>

namespace dial {

// hi: the control itself, on: text on it, box: a container, rail: the empty track, ink: text on a container, if that isn't hi.
struct Pal { Rgb hi, on, box, mid, rail, ink = 0; Rgb text() const { return ink ? ink : hi; } bool operator==(const Pal&) const = default; };
struct Theme { Pal prim, blue; Rgb glow, glowBlue; bool operator==(const Theme&) const = default; };

// Their place here is what a dial saves, so new ones go last.
inline const char* const kColors[] = {"Standard", "Havelo", "Red", "Orange", "Amber", "Lime", "Green", "Teal", "Cyan", "Blue", "Indigo", "Purple", "Pink", "Rose", "Multicolor"};
constexpr int kColorCount = std::size(kColors), kHavelo = 1, kMulticolor = 14;  // Havelo: whatever colors the app has. Multicolor: those of its logo
constexpr uint8_t kColorList[] = {0, kHavelo, kMulticolor, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13};  // as the dial lists them
// The same as Havelo's presets: Material's dark, tonal palettes of Tailwind's colors.
constexpr Colors kPresets[] = {
    {0xffb3ad, 0x571e1b, 0x5d3f3d},  // Red
    {0xffb694, 0x542105, 0x5d4033},  // Orange
    {0xfbb974, 0x492900, 0x59422c},  // Amber
    {0xb0d18b, 0x1e3702, 0x404a33},  // Lime
    {0x9ed49d, 0x033912, 0x3a4b39},  // Green
    {0x83d5c6, 0x003731, 0x334b47},  // Teal
    {0x86d1e9, 0x003641, 0x344a51},  // Cyan
    {0xaec6ff, 0x122f60, 0x3f4759},  // Blue
    {0xc1c1ff, 0x2a2a60, 0x454559},  // Indigo
    {0xddb9f8, 0x402357, 0x4e4256},  // Purple
    {0xffb0cd, 0x531d36, 0x5a3f49},  // Pink
    {0xffb2b7, 0x561d24, 0x5c3f41},  // Rose
};
static_assert(std::size(kPresets) + 3 == kColorCount && std::size(kColorList) == kColorCount);

constexpr Theme kStandard = {
    {0xa8c7fa, 0x041e49, 0x3e4759, 0x5c6d82, 0x30353d},
    {0xc2e7ff, 0x13245e, 0x424f63, 0x5c6d82, 0x30353d},  // shades and fans
    0x7fa8ff, 0x8fcfff,
};

constexpr Pal kLogoPal = {multi(255), 0x1d1238, multi(52, 0x27252c), multi(120, 0x27252c), multi(36, 0x232226), 0xeae2f7};
constexpr Theme kLogoTheme = {kLogoPal, kLogoPal, multi(255), multi(255)};

// The five built-in lights look pale, so they get the color with less white in it.
inline Rgb vivid(Rgb c) {
  const int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255, most = std::max({r, g, b});
  const float white = .55f * std::min({r, g, b}), k = most > white ? most / (most - white) : 1;
  auto part = [&](int v) { return (Rgb)std::clamp((v - white) * k + .5f, 0.f, 255.f); };
  return part(r) << 16 | part(g) << 8 | part(b);
}
inline Theme themeOf(const Colors& c) {
  if (c == Colors{kStandard.prim.hi, kStandard.prim.on, kStandard.prim.box}) return kStandard;  // Havelo without a color of its own
  const Pal p = {c.main, c.on, c.box, mix(c.box, c.main, .3f), mix(0x1e1f20, c.box, .55f)};
  return {p, p, vivid(c.main), vivid(c.main)};
}
inline Theme blend(const Theme& a, const Theme& b, float k) {
  auto pal = [k](const Pal& x, const Pal& y) { return Pal{mix(x.hi, y.hi, k), mix(x.on, y.on, k), mix(x.box, y.box, k), mix(x.mid, y.mid, k), mix(x.rail, y.rail, k), mix(x.text(), y.text(), k)}; };
  return {pal(a.prim, b.prim), pal(a.blue, b.blue), mix(a.glow, b.glow, k), mix(a.glowBlue, b.glowBlue, k)};
}

}  // namespace dial
