// The clock, with the weather above it and the temperature below.
#pragma once
#include <string>
#include "canvas.h"
#include "model.h"

namespace dial {

Sky skyOf(const std::string& condition);  // Home Assistant's word for it
bool moves(const Weather&);
// ms is any clock that keeps running. shown: how long this weather has been there.
void drawClock(Canvas&, const std::string& time, const Weather&, uint32_t ms, uint32_t shown);

}  // namespace dial
