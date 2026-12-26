// Outlines for text and icons. The data is in assets.gen.cpp.
#pragma once
#include <cstdint>
#include "icons.gen.h"
namespace dial {
struct Glyph { uint32_t code, xy, flags; uint16_t points; int16_t advance[6]; };
struct IconShape { uint32_t xy, flags; uint16_t points; };
struct Kern { uint16_t pair; int8_t quarter; };  // move, in units of 4
extern const int16_t outlineXY[];
extern const uint8_t outlineFlags[];             // 1: on the curve, 2: last point of a contour
extern const Glyph textGlyphs[], bigGlyphs[];
extern const int textGlyphsCount, bigGlyphsCount, kernCount;
extern const IconShape iconShapes[];
extern const Kern kerns[];
}
