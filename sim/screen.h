// What the display shows, in its own 16 bit color and in full color for a Mac screen.
#pragma once
#include <cstring>
#include "dial.h"

struct Screen {
  dial::Canvas canvas;
  std::vector<uint16_t> pixels = std::vector<uint16_t>(dial::kWide * dial::kWide);
  std::vector<uint8_t> color = std::vector<uint8_t>(dial::kWide * dial::kWide * 3);
  long drawn = 0, bands = 0;
  void draw(dial::Dial& d) {
    d.draw(canvas);
    const uint32_t dirty = canvas.finish();
    for (int b = 0; b < dial::kBands; b++) {
      if (!(dirty >> b & 1)) continue;
      canvas.render(b, &pixels[b * dial::kTall * dial::kWide]);
      std::memcpy(&color[b * dial::kTall * dial::kWide * 3], canvas.fullColor(), dial::kTall * dial::kWide * 3);
      bands++;
    }
    drawn++;
  }
};
