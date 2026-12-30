// What the rotary displays have in common: a round screen that is drawn on the other core, a knob, its press, and touch.
#pragma once
#ifdef USE_ESP32
#include <atomic>
#include <driver/gpio.h>
#include <driver/i2c_master.h>
#include <driver/pulse_cnt.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include "dial.h"
#include "esphome/core/defines.h"

namespace esphome::havelo_dial {

class Panel {
 public:
  bool begin();
  void input(dial::Dial &dial, uint32_t now);  // passes on the knob and the touch screen
  virtual void light(const dial::Glow &glow, int backlight, uint32_t now) {}
  bool touched() const { return this->finger_ || this->pressed_; }

  // Collecting shapes and drawing them take turns: fill canvas() only while ready().
  // Drawing happens on the other core, so the knob and Home Assistant never wait for it.
  bool ready() const { return !this->busy_.load(std::memory_order_acquire); }
  dial::Canvas &canvas() { return *this->canvas_; }
  void show();

  struct Speed { uint32_t pictures = 0, strips = 0, total_us = 0, worst_us = 0, shared_us = 0; };  // shared: how long show() helped
  Speed speed();  // since the last time it was asked
#ifdef HAVELO_TEST
  const uint16_t *picture() const { return this->picture_; }
#endif

 protected:
  static constexpr int kStrip = dial::kWide * dial::kTall;  // pixels

  // What each display does its own way. Without a display, for tests, the picture is only kept.
  virtual bool begin_screen_();
  virtual bool begin_touch_() { return true; }
  virtual bool begin_knob_() { return true; }
  virtual bool begin_lights_() { return true; }
  virtual void begin_picture_(uint64_t changed) {}
  virtual void strip_painted_(int band, const dial::Brush &brush);  // puts it on the screen, for two strips at the same time
  virtual void end_picture_() {}
  static uint32_t sum_of_(const dial::Brush &brush, int part);
  static int first_part_(int band);
  virtual bool knob_down_(uint32_t now) { return false; }
  struct Finger { bool down; float x, y; };          // in the dial's own 240 steps
  virtual bool read_finger_(uint32_t now, Finger &finger) { return false; }  // false when there is nothing new

  bool begin_bus_(gpio_num_t data, gpio_num_t clock);
  bool add_device_(uint8_t address, uint32_t speed, i2c_master_dev_handle_t *device);
  bool ask_touch_(Finger &finger);
  bool begin_clicks_(gpio_num_t a, gpio_num_t b);
  bool begin_backlight_(gpio_num_t pin);
  void backlight_(int percent);  // once there is a picture

  dial::Canvas *canvas_ = nullptr;
  dial::Brush *brushes_[2] = {};
  i2c_master_bus_handle_t bus_ = nullptr;
  i2c_master_dev_handle_t touch_ = nullptr;
  bool finger_ = false, pressed_ = false;

 private:
  static void draw_task_(void *self);
  void draw_(dial::Brush &brush);

  TaskHandle_t task_ = nullptr;
  std::atomic<bool> busy_{false}, shown_{false};
  std::atomic<int> next_{0}, drawing_{0};  // the next strip, and how many cores are at it
  uint64_t changed_ = 0;
  int64_t began_ = 0;
  pcnt_unit_handle_t knob_ = nullptr;
  portMUX_TYPE lock_ = portMUX_INITIALIZER_UNLOCKED;
  Speed speed_;
  int clicks_ = 0, bright_ = -1;
  bool bounce_ = false;
  uint32_t bounce_at_ = 0;
#ifdef HAVELO_TEST
  uint16_t *picture_ = nullptr;
#endif
};

}  // namespace esphome::havelo_dial

#define TRY(what) if (esp_err_t e = (what); e != ESP_OK) { ESP_LOGE(TAG, "%s: %s", #what, esp_err_to_name(e)); return false; }
#endif
