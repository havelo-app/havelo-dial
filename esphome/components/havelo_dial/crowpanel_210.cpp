#include "esphome/core/defines.h"
#if defined(USE_ESP32) && defined(HAVELO_DIAL_210)
#include "crowpanel_210.h"
#include <cstring>
#include <esp_heap_caps.h>
#include <esp_rom_sys.h>
#include "esphome/core/log.h"

namespace esphome::havelo_dial {

static const char *const TAG = "havelo_dial.crowpanel";
static constexpr gpio_num_t kBacklight = GPIO_NUM_6, kIndicator = GPIO_NUM_43;
static constexpr gpio_num_t kSelect = GPIO_NUM_16, kClock = GPIO_NUM_2, kData = GPIO_NUM_1;  // only to set the screen up
static constexpr gpio_num_t kPixel = GPIO_NUM_41, kRow = GPIO_NUM_15, kPicture = GPIO_NUM_7, kVisible = GPIO_NUM_40;
static constexpr int kColors[16] = {5, 45, 48, 47, 21, 14, 13, 12, 11, 10, 9, 46, 3, 8, 18, 17};  // blue, green, red, each from its lowest bit
static constexpr gpio_num_t kBusData = GPIO_NUM_38, kBusClock = GPIO_NUM_39;
static constexpr gpio_num_t kKnobA = GPIO_NUM_4, kKnobB = GPIO_NUM_42;
// These are on a chip of their own, on the same bus as the touch screen.
static constexpr uint8_t kPins = 0x21, kTouchReset = 1 << 0, kScreenOff = 1 << 3, kScreenReset = 1 << 4, kKnobPress = 1 << 5;

// ---- the screen

// What this screen needs to be told once, from its maker: a register, how many values follow, and the values.
static constexpr uint8_t kStart[] = {
    0xFF, 5, 0x77, 0x01, 0x00, 0x00, 0x10,  // size and colors
    0xC0, 2, 0x3B, 0x00, 0xC1, 2, 0x0B, 0x02, 0xC2, 2, 0x00, 0x02, 0xCC, 1, 0x10, 0xCD, 1, 0x08,
    0xB0, 16, 0x02, 0x13, 0x1B, 0x0D, 0x10, 0x05, 0x08, 0x07, 0x07, 0x24, 0x04, 0x11, 0x0E, 0x2C, 0x33, 0x1D,
    0xB1, 16, 0x05, 0x13, 0x1B, 0x0D, 0x11, 0x05, 0x08, 0x07, 0x07, 0x24, 0x04, 0x11, 0x0E, 0x2C, 0x33, 0x1D,
    0xFF, 5, 0x77, 0x01, 0x00, 0x00, 0x11,  // voltages, and in which order its rows light up
    0xB0, 1, 0x5D, 0xB1, 1, 0x43, 0xB2, 1, 0x81, 0xB3, 1, 0x80, 0xB5, 1, 0x43, 0xB7, 1, 0x85, 0xB8, 1, 0x20,
    0xC1, 1, 0x78, 0xC2, 1, 0x78, 0xD0, 1, 0x88,
    0xE0, 3, 0x00, 0x00, 0x02,
    0xE1, 11, 0x03, 0xA0, 0x00, 0x00, 0x04, 0xA0, 0x00, 0x00, 0x00, 0x20, 0x20,
    0xE2, 13, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xE3, 4, 0x00, 0x00, 0x11, 0x00, 0xE4, 2, 0x22, 0x00,
    0xE5, 16, 0x05, 0xEC, 0xA0, 0xA0, 0x07, 0xEE, 0xA0, 0xA0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xE6, 4, 0x00, 0x00, 0x11, 0x00, 0xE7, 2, 0x22, 0x00,
    0xE8, 16, 0x06, 0xED, 0xA0, 0xA0, 0x08, 0xEF, 0xA0, 0xA0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xEB, 7, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x00,
    0xED, 16, 0xFF, 0xFF, 0xFF, 0xBA, 0x0A, 0xBF, 0x45, 0xFF, 0xFF, 0x54, 0xFB, 0xA0, 0xAB, 0xFF, 0xFF, 0xFF,
    0xEF, 6, 0x10, 0x0D, 0x04, 0x08, 0x3F, 0x1F,
    0xFF, 5, 0x77, 0x01, 0x00, 0x00, 0x13, 0xEF, 1, 0x08,
    0xFF, 5, 0x77, 0x01, 0x00, 0x00, 0x00,
    0x36, 1, 0x00,  // red first
    0x3A, 1, 0x60,
};
static constexpr bool complete() { size_t i = 0; while (i < sizeof(kStart)) i += 2 + kStart[i + 1]; return i == sizeof(kStart); }
static_assert(complete(), "every count matches its values");

// Nine bits: whether it is a value, then the byte.
static void tell(bool value, uint8_t byte) {
  for (int bit = 8; bit >= 0; bit--) {
    gpio_set_level(kClock, 0);
    gpio_set_level(kData, bit == 8 ? value : byte >> bit & 1);
    esp_rom_delay_us(1);
    gpio_set_level(kClock, 1);
    esp_rom_delay_us(1);
  }
}
static void tell(uint8_t what, int count = 0, const uint8_t *values = nullptr) {
  gpio_set_level(kSelect, 0);
  tell(false, what);
  for (int i = 0; i < count; i++) tell(true, values[i]);
  gpio_set_level(kSelect, 1);
}

bool CrowPanel210::set_pins_(uint8_t high) { TRY(i2c_master_transmit(this->pins_, &high, 1, 20)); return true; }

bool CrowPanel210::begin_screen_() {
  gpio_config_t out = {};
  out.mode = GPIO_MODE_OUTPUT;
  out.pin_bit_mask = 1ULL << kSelect | 1ULL << kClock | 1ULL << kData | 1ULL << kIndicator;
  TRY(gpio_config(&out));
  gpio_set_level(kIndicator, 0);
  gpio_set_level(kSelect, 1);
  gpio_set_level(kClock, 1);
  if (!this->begin_backlight_(kBacklight)) return false;

  if (!this->begin_bus_(kBusData, kBusClock) || !this->add_device_(kPins, 100000, &this->pins_)) return false;
  if (!this->set_pins_(0xFF)) return false;
  vTaskDelay(pdMS_TO_TICKS(50));
  if (!this->set_pins_(0xFF & ~(kScreenReset | kTouchReset))) return false;
  vTaskDelay(pdMS_TO_TICKS(20));
  if (!this->set_pins_(0xFF)) return false;
  vTaskDelay(pdMS_TO_TICKS(120));  // both need this long to start

  for (size_t i = 0; i < sizeof(kStart); i += 2 + kStart[i + 1]) tell(kStart[i], kStart[i + 1], kStart + i + 2);
  tell(0x11);  // wake up
  vTaskDelay(pdMS_TO_TICKS(120));
  tell(0x29);  // show the picture

  esp_lcd_rgb_panel_config_t rgb = {};
  rgb.clk_src = LCD_CLK_SRC_DEFAULT;
  rgb.timings.pclk_hz = 12 * 1000 * 1000;  // 45 pictures a second
  rgb.timings.h_res = rgb.timings.v_res = dial::kWide;
  rgb.timings.hsync_front_porch = rgb.timings.vsync_front_porch = 10;
  rgb.timings.hsync_pulse_width = rgb.timings.vsync_pulse_width = 4;
  rgb.timings.hsync_back_porch = rgb.timings.vsync_back_porch = 20;
  rgb.data_width = rgb.bits_per_pixel = 16;
  rgb.num_fbs = kPictures;
  rgb.bounce_buffer_size_px = dial::kWide * 20;  // it reads these rows from the fast memory, so it never has to wait for the big one
  rgb.pclk_gpio_num = kPixel;
  rgb.hsync_gpio_num = kRow;
  rgb.vsync_gpio_num = kPicture;
  rgb.de_gpio_num = kVisible;
  rgb.disp_gpio_num = GPIO_NUM_NC;
  for (int i = 0; i < 16; i++) rgb.data_gpio_nums[i] = kColors[i];
  rgb.flags.fb_in_psram = true;
  TRY(esp_lcd_new_rgb_panel(&rgb, &this->screen_));
  void *pictures[kPictures] = {};
  TRY(esp_lcd_rgb_panel_get_frame_buffer(this->screen_, kPictures, &pictures[0], &pictures[1], &pictures[2]));
  for (int i = 0; i < kPictures; i++) {
    this->pictures_[i] = (uint16_t *) pictures[i];  // black to start with
    this->parts_[i] = (Parts *) heap_caps_calloc(1, sizeof(Parts), MALLOC_CAP_SPIRAM);
    if (this->parts_[i] == nullptr) return false;
  }
  esp_lcd_rgb_panel_event_callbacks_t on = {};
  on.on_frame_buf_complete = [](esp_lcd_panel_handle_t, const esp_lcd_rgb_panel_event_data_t *, void *self) {
    auto *panel = static_cast<CrowPanel210 *>(self);
    panel->showing_.store(panel->handed_.load(std::memory_order_relaxed), std::memory_order_release);
    return false;
  };
  TRY(esp_lcd_rgb_panel_register_event_callbacks(this->screen_, &on, this));
  TRY(esp_lcd_panel_reset(this->screen_));
  TRY(esp_lcd_panel_init(this->screen_));
  return this->set_pins_(0xFF & ~kScreenOff);
}

void CrowPanel210::begin_picture_(uint64_t changed) {
  // Of the pictures nobody needs, take the one with the least to catch up on.
  this->changed_now_ = changed;
  const int showing = this->showing_.load(std::memory_order_acquire);
  int least = dial::kBands + 1;
  for (int i = 0; i < kPictures; i++) {
    if (i == this->latest_ || i == showing) continue;
    const int behind = __builtin_popcountll(this->old_[i] & ~changed);
    if (behind < least) { least = behind; this->now_ = i; }
  }
}

// Both cores do this at the same time, each with a strip of its own.
void CrowPanel210::strip_painted_(int band, const dial::Brush &brush) {
  uint16_t *strip = this->pictures_[this->now_] + band * kStrip;
  uint32_t *is = this->parts_[this->now_]->is[band];
  for (int part = first_part_(band), last = dial::kParts - part; part < last; part++) {
    const uint32_t sum = sum_of_(brush, part);
    if (sum == is[part]) continue;
    is[part] = sum;
    for (int y = 0; y < dial::kTall; y++) dial::Canvas::convert(brush, y, part * dial::kPart, dial::kPart, strip + y * dial::kWide + part * dial::kPart);
  }
}

void CrowPanel210::end_picture_() {
  if (this->changed_now_ == 0) return;
  const int now = this->now_;
  const uint64_t behind = this->old_[now] & ~this->changed_now_;
  for (int b = 0; b < dial::kBands; b++) {
    if (!(behind >> b & 1)) continue;
    uint16_t *to = this->pictures_[now] + b * kStrip;
    const uint16_t *from = this->pictures_[this->latest_] + b * kStrip;
    for (int part = 0; part < dial::kParts; part++) {
      const uint32_t sum = this->parts_[this->latest_]->is[b][part];
      if (this->parts_[now]->is[b][part] == sum) continue;
      this->parts_[now]->is[b][part] = sum;
      for (int y = 0; y < dial::kTall; y++) std::memcpy(to + y * dial::kWide + part * dial::kPart, from + y * dial::kWide + part * dial::kPart, dial::kPart * 2);
    }
  }
  for (auto &old : this->old_) old |= this->changed_now_;
  this->old_[now] = 0;
  // Its own memory is only pointed to, whatever the size says. It takes over once the one before is complete.
  if (esp_lcd_panel_draw_bitmap(this->screen_, 0, 0, 1, 1, this->pictures_[now]) != ESP_OK) ESP_LOGE(TAG, "The screen didn't take the picture");
  this->latest_ = now;
  this->handed_.store(now, std::memory_order_release);  // afterwards: until then the one before still counts as shown
}

// ---- the knob

bool CrowPanel210::begin_knob_() {
  gpio_config_t in = {};
  in.mode = GPIO_MODE_INPUT;
  in.pull_up_en = GPIO_PULLUP_ENABLE;
  in.pin_bit_mask = 1ULL << kKnobA | 1ULL << kKnobB;
  TRY(gpio_config(&in));
  return this->begin_clicks_(kKnobA, kKnobB);
}

bool CrowPanel210::knob_down_(uint32_t now) {
  if (now - this->press_at_ < 5) return this->down_;
  this->press_at_ = now;
  uint8_t pins;
  if (i2c_master_receive(this->pins_, &pins, 1, 5) == ESP_OK) this->down_ = !(pins & kKnobPress);
  return this->down_;
}

// ---- touch

bool CrowPanel210::begin_touch_() {
  if (!this->add_device_(0x15, 400000, &this->touch_)) return false;
  Finger finger;
  return this->ask_touch_(finger);
}

// Its signal goes to the chip with the pins, where a short one could be missed. So this asks the touch screen itself.
bool CrowPanel210::read_finger_(uint32_t now, Finger &finger) {
  if (now - this->touch_at_ < this->touch_every_) return false;
  this->touch_at_ = now;
  const bool answered = this->ask_touch_(finger);
  this->touch_every_ = answered ? 8 : 50;
  return answered;
}

}  // namespace esphome::havelo_dial
#endif
