#include "esphome/core/defines.h"
#if defined(USE_ESP32) && defined(HAVELO_MEASURE)
#include "havelo_dial.h"
#include <algorithm>
#include <cstring>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include "esphome/core/application.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "steps.h"
#include "arrange.h"

namespace esphome::havelo_dial {

static const char *const TAG = "havelo_dial.measure";

// Its commands go nowhere, so nothing in the real home changes.
struct Nowhere : dial::Backend { void send(const std::vector<dial::Command> &) override {} };

void HaveloDial::measure_() {
  if (this->measured_) return;
  this->measured_ = true;
  static Nowhere nowhere;
  static dial::Dial pretend{nowhere};
  dial::Home home = dial::arrange(dial::readRows("light.a\tFloor lamp\tLiving room\nlight.b\tCeiling light\tLiving room\ncover.c\tFront shades\tLiving room\nlight.d\tPendants\tKitchen\nfan.e\tCeiling fan\tBedroom\nlight.f\tDesk lamp\tOffice\nclimate.g\tThermostat\tUpstairs\nlight.h\tNightstand\tBedroom\nlight.i\tMirror\tBathroom"));
  for (auto &d : home.devices) { d.level = 70; d.hasWarm = d.hasColor = d.type == dial::Type::light; }
  pretend.setLights(false);
  pretend.setClock(10, 8);
  pretend.setHome(std::move(home));
  pretend.connected(true);

  // Goes to a page with this kind of device, through the list of rooms.
  auto open = [&](dial::Type type) {
    auto rest = [&] { for (const uint32_t until = millis() + 30; millis() < until;) { pretend.tick(millis()); delay(5); } };
    const auto &h = pretend.home();
    int room = 0, page = -1;
    for (int r = 0; r < (int) h.rooms.size() && page < 0; r++)
      for (int i = 0; i < (int) h.rooms[r].pages.size() && page < 0; i++)
        if (const auto &p = h.rooms[r].pages[i]; p.kind == dial::Page::device && h.devices[p.index].type == type) { room = r; page = i; }
    for (int i = 0; i < 9 && pretend.screen() != dial::Dial::Screen::rooms; i++) { pretend.hold(); rest(); }
    for (int i = 0; i < 40 && pretend.row() != room; i++) { pretend.turn(pretend.row() < room ? 1 : -1, true); rest(); }
    pretend.press(); rest();
    for (int i = 0; i < 40 && pretend.page() != page; i++) { pretend.swipe(1); rest(); }
  };
  auto play = [&](const char *name, const char *start, const char *step, uint32_t every, uint32_t length) {
    std::istringstream steps(start);
    for (std::string s; std::getline(steps, s, ',');) {
      dial::step(s, pretend);
      for (const uint32_t until = millis() + 30; millis() < until;) { pretend.tick(millis()); delay(5); }
    }
    while (!this->panel_.ready()) delay(1);
    this->panel_.speed();
    uint32_t frames = 0, longest = 0;
    int64_t collect = 0, began = esp_timer_get_time(), last = 0;
    int way = 1;
    for (uint32_t t0 = millis(), at = t0; millis() - t0 < length;) {
      App.feed_wdt();
      if (*step && millis() >= at) {
        at += every;
        std::string s = step;
        if (s == "swing") { s = way > 0 ? "turn 1" : "turn -1"; const float v = pretend.value(); if (v >= 96) way = -1; if (v <= 20) way = 1; }
        dial::step(s, pretend);
      }
      if (!this->panel_.ready()) { ulTaskNotifyTake(pdTRUE, 1); continue; }
      const int64_t a = esp_timer_get_time();
      if (!pretend.tick(millis())) { delay(1); continue; }
      pretend.draw(this->panel_.canvas());
      collect += esp_timer_get_time() - a;
      this->panel_.show();
      if (last != 0) longest = std::max<uint32_t>(longest, a - last);
      last = a; frames++;
    }
    const float seconds = (esp_timer_get_time() - began) / 1e6f;
    while (!this->panel_.ready()) delay(1);
    const auto s = this->panel_.speed();
    if (frames == 0) return;
    ESP_LOGI(TAG, "%-14s %5.1f a second, longest gap %3u ms, shapes %4.1f ms, drawing %5.1f ms (worst %3.0f, %4.1f shared), %4.1f of %d strips, %u points", name, frames / seconds,
             (unsigned) (longest / 1000), collect / 1000.f / frames, s.total_us / 1000.f / std::max<uint32_t>(1, s.pictures), s.worst_us / 1000.f, s.shared_us / 1000.f / std::max<uint32_t>(1, s.pictures), (float) s.strips / std::max<uint32_t>(1, s.pictures), dial::kBands, (unsigned) this->panel_.canvas().points());
  };
  ESP_LOGI(TAG, "Free memory: %u KB fast, largest piece %u KB", (unsigned) (heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024), (unsigned) (heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024));
  play("turn, ring", "press", "swing", 60, 2500);
  play("swipe", "", "swipe 1", 450, 2700);
  play("rooms", "hold", "turn 1", 250, 2500);
  dial::Settings look; look.look = 1; pretend.setSettings(look);
  open(dial::Type::light);
  play("turn, fill", "", "swing", 60, 2500);
  look.look = 2; pretend.setSettings(look);
  play("turn, shape", "", "swing", 60, 2500);
  open(dial::Type::fan);
  static const char *const names[2][3] = {{"green, ring", "green, fill", "green, shape"}, {"multi, ring", "multi, fill", "multi, shape"}};
  for (const int multi : {0, 1}) for (const int which : {0, 1, 2}) {
    look.look = which; look.color = multi ? dial::kMulticolor : 6; pretend.setSettings(look);
    play(names[multi][which], "", "swing", 60, 2000);
  }
  look.look = 0; pretend.setSettings(look);
  play("multi, rooms", "hold", "turn 1", 250, 2000);
  open(dial::Type::fan);
  play("multi, swipe", "", "swipe 1", 450, 2000);
  pretend.connected(false, "Connecting");
  play("multi, waiting", "", "", 0, 2000);
  pretend.connected(true);
  look.look = look.color = 0; pretend.setSettings(look);
  pretend.setWeather({dial::Sky::rainy, false, true, 54});
  play("clock, rain", "sleep", "", 0, 2500);

  ESP_LOGI(TAG, "Done");
}

}  // namespace esphome::havelo_dial
#endif
