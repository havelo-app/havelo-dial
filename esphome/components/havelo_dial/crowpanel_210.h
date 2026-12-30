// The Elecrow CrowPanel 2.1" rotary display: round 480 x 480 screen, touch and knob. It has no lights.
#pragma once
#ifdef USE_ESP32
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_rgb.h>
#include "panel.h"

namespace esphome::havelo_dial {

class CrowPanel210 : public Panel {
 public:
  void light(const dial::Glow &glow, int backlight, uint32_t now) override { this->backlight_(backlight); }

 protected:
  bool begin_screen_() override;
  bool begin_touch_() override;
  bool begin_knob_() override;
  void begin_picture_(uint64_t changed) override;
  void strip_painted_(int band, const dial::Brush &brush) override;
  void end_picture_() override;
  bool knob_down_(uint32_t now) override;
  bool read_finger_(uint32_t now, Finger &finger) override;
  bool set_pins_(uint8_t high);

  // The screen has no memory of its own and is fed from here all the time. One picture is on it,
  // one may be waiting for its turn, and one is free to draw, so nobody ever sees half a picture.
  static constexpr int kPictures = 3;
  uint16_t *pictures_[kPictures] = {};
  uint64_t old_[kPictures] = {};  // strips that changed since this picture was drawn
  int now_ = 1, latest_ = 0;      // the one being drawn, and the last one that was
  uint64_t changed_now_ = 0;
  // What each part of each picture shows, as a number. Writing to them takes longer than drawing, so only parts that differ are written.
  struct Parts { uint32_t is[dial::kBands][dial::kParts]; };
  Parts *parts_[kPictures] = {};
  std::atomic<int> handed_{0}, showing_{0};
  esp_lcd_panel_handle_t screen_ = nullptr;
  i2c_master_dev_handle_t pins_ = nullptr;
  bool down_ = false;
  uint32_t press_at_ = 0, touch_at_ = 0, touch_every_ = 8;
};

}  // namespace esphome::havelo_dial
#endif
