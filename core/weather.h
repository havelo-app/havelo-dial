// The weather on the clock: an icon that moves, and the temperature.
#pragma once
#include <string>
#include "canvas.h"
#include "model.h"

namespace dial {

Sky skyOf(const std::string& condition);  // Home Assistant's word for it
bool moves(const Weather&);
// Centered at x, y. ms is any clock that keeps running.
void drawWeather(Canvas&, const Weather&, float x, float y, uint32_t ms);

}  // namespace dial
