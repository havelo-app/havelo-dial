// The Elecrow CrowPanel 1.28" rotary display: round screen, touch, knob and five lights.
#pragma once
#ifdef USE_ESP32
#include <atomic>
#include <driver/i2c_master.h>
#include <driver/pulse_cnt.h>
#include <driver/rmt_tx.h>
#include <esp_lcd_panel_ops.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include "dial.h"

namespace esphome::havelo_dial {

class CrowPanel {
 public:
  bool begin();
  void input(dial::Dial &dial, uint32_t now);  // passes on the knob and the touch screen
  void light(const dial::Glow &glow, int backlight, uint32_t now);
  bool touched() const { return this->finger_ || this->pressed_; }

  // Collecting shapes and drawing them take turns: fill canvas() only while ready().
  // Drawing happens on the other core, so the knob and Home Assistant never wait for it.
  bool ready() const { return !this->busy_.load(std::memory_order_acquire); }
  dial::Canvas &canvas() { return *this->canvas_; }
  void show();

  struct Speed { uint32_t pictures = 0, strips = 0, total_us = 0, worst_us = 0; };
  Speed speed();  // since the last time it was asked
#ifdef HAVELO_TEST
  const uint16_t *picture() const { return this->picture_; }
#endif

 protected:
  static void draw_task_(void *self);
  void draw_();
  bool begin_screen_();
  bool begin_touch_();
  bool begin_knob_();
  bool begin_lights_();
  void backlight_(int percent);

  dial::Canvas *canvas_ = nullptr;
  TaskHandle_t task_ = nullptr;
  std::atomic<bool> busy_{false}, shown_{false};
  uint16_t *strips_[2] = {};
  SemaphoreHandle_t free_ = nullptr;  // strips that aren't on their way to the screen
  esp_lcd_panel_handle_t panel_ = nullptr;
  i2c_master_dev_handle_t touch_ = nullptr;
  pcnt_unit_handle_t knob_ = nullptr;
  rmt_channel_handle_t lights_ = nullptr;
  rmt_encoder_handle_t encoder_ = nullptr;
  portMUX_TYPE lock_ = portMUX_INITIALIZER_UNLOCKED;
  Speed speed_;

  int clicks_ = 0;
  bool finger_ = false, pressed_ = false, bounce_ = false;
  uint32_t bounce_at_ = 0, touch_at_ = 0, glow_at_ = 0;
  int bright_ = -1;
  float glow_[5] = {};
  uint8_t sent_[15] = {};
  bool lit_ = false;
#ifdef HAVELO_TEST
  uint16_t *picture_ = nullptr;
#endif
};

}  // namespace esphome::havelo_dial
#endif
