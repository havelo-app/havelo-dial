// Runs the dial with a pretend clock, for tests and pictures.
#pragma once
#include "house.h"
#include "screen.h"

struct Runner {
  House house;
  dial::Dial dial{house};
  Screen screen;
  uint32_t now;

  explicit Runner(HomeFile f, uint32_t start = 1000) : house(f), now(start) {
    house.connect(dial);
    dial.setHome(f.home);
    dial.setClock(9, 30);
    house.tick(now); dial.tick(now);
  }
  void wait(uint32_t ms) {
    for (uint32_t left = ms; left;) {
      const uint32_t step = std::min<uint32_t>(16, left);
      left -= step; now += step;
      house.tick(now);
      dial.tick(now);
    }
  }
};
