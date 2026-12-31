// The Elecrow CrowPanel 1.28" rotary display: round screen, touch, knob and five lights.
#pragma once
#ifdef USE_ESP32
#include <driver/rmt_tx.h>
#include <esp_lcd_panel_ops.h>
#include "panel.h"

namespace esphome::havelo_dial {

class CrowPanel128 : public Panel {
 public:
  void light(const dial::Glow &glow, int backlight, uint32_t now) override;

 protected:
  bool begin_screen_() override;
  bool begin_touch_() override;
  bool begin_knob_() override;
  bool begin_lights_() override;
  void strip_painted_(int band, const dial::Brush &brush) override;
  bool knob_down_(uint32_t now) override;
  bool read_finger_(uint32_t now, Finger &finger) override;

  uint16_t *strips_[2][2] = {};        // two for each core
  int now_[2] = {};
  uint32_t is_[dial::kBands][dial::kParts] = {};  // what each part of the screen shows, as a number. Sending takes longer than drawing
  SemaphoreHandle_t sending_ = nullptr;
  esp_lcd_panel_handle_t screen_ = nullptr;
  rmt_channel_handle_t lights_ = nullptr;
  rmt_encoder_handle_t encoder_ = nullptr;
  uint32_t touch_at_ = 0, glow_at_ = 0;
  float glow_[5][3] = {}, strength_ = 0, on_ = 0;
  uint8_t sent_[15] = {};
  bool lit_ = false;
};

}  // namespace esphome::havelo_dial
#endif
