#ifdef USE_ESP32
#include "panel.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <driver/ledc.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include "esphome/core/application.h"
#include "esphome/core/log.h"

namespace esphome::havelo_dial {

static const char *const TAG = "havelo_dial.panel";
static constexpr int kPerClick = 4;        // signal changes from one click of the knob to the next
static constexpr uint32_t kBounce = 12;    // ms until a press or release counts

// A click counts just before the knob settles, and only once: turning back takes as long.
static constexpr int clicks_in(int past) { return past >= 0 ? (past + 1) / kPerClick : -((1 - past) / kPerClick); }
static_assert(clicks_in(2) == 0 && clicks_in(3) == 1 && clicks_in(4) == 1 && clicks_in(8) == 2, "forward");
static_assert(clicks_in(-2) == 0 && clicks_in(-3) == -1 && clicks_in(-4) == -1 && clicks_in(-8) == -2, "back");
static_assert(clicks_in(3 - 4) == 0 && clicks_in(2 - 4) == 0 && clicks_in(1 - 4) == -1, "shaking around a click does nothing");

bool Panel::begin() {
  // Everything the drawing touches for each pixel stays in the chip's own fast memory.
  heap_caps_malloc_extmem_enable(1 << 20);
  this->canvas_ = new dial::Canvas();  // NOLINT: lives as long as the dial
  this->canvas_->reserve(5000, 400, 200);  // the most any page has needed is 3186 points and 145 shapes
  for (auto &brush : this->brushes_) brush = new dial::Brush();  // NOLINT
#ifdef CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL
  heap_caps_malloc_extmem_enable(CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL);
#endif
  if (!this->begin_screen_()) return false;
  // Without these the dial can still show what is going on.
  if (!this->begin_touch_()) ESP_LOGE(TAG, "The touch screen doesn't answer");
  if (!this->begin_knob_()) ESP_LOGE(TAG, "The knob doesn't work");
  if (!this->begin_lights_()) ESP_LOGE(TAG, "The lights don't work");
  return xTaskCreatePinnedToCore(draw_task_, "draw", 6144, this, 2, &this->task_, 0) == pdPASS;
}

// ---- the screen

// A virtual chip has no screen or knob. It keeps the picture, and gestures arrive as actions.
bool Panel::begin_screen_() {
#ifdef HAVELO_TEST
  this->picture_ = (uint16_t *) heap_caps_calloc(dial::kWide * dial::kWide, 2, MALLOC_CAP_SPIRAM);
  return this->picture_ != nullptr;
#else
  return false;
#endif
}
void Panel::strip_painted_(int band, const dial::Brush &brush) {
#ifdef HAVELO_TEST
  dial::Canvas::convert(brush, this->picture_ + band * kStrip);
#endif
}

// The same number for the same pixels. All black is 0, as in a new picture.
uint32_t Panel::sum_of_(const dial::Brush &brush, int part) {
  if (!(brush.used >> part & 1)) return 0;
  typedef uint32_t __attribute__((may_alias)) Bits;
  uint32_t h = 0;
  for (int y = 0; y < dial::kTall; y++) {
    const Bits *four = (const Bits *) brush.rgb[y][part * dial::kPart];
    for (int i = 0; i < dial::kPart * 3 / 4; i += 4) {
      h = (h ^ four[i] ^ (four[i + 1] << 11 | four[i + 1] >> 21)) * 0x9E3779B1u;
      h = (h ^ h >> 15 ^ four[i + 2] ^ (four[i + 3] << 11 | four[i + 3] >> 21)) * 0x85EBCA77u;
      h ^= h >> 13;
    }
  }
  return h;
}

// The first part of a strip that can be seen on the round screen. The others are cut off, as many on the right as on the left.
int Panel::first_part_(int band) {
  const int from = std::abs(dial::kBands / 2 * 2 - 1 - band * 2) - 1, near = from / 2 * dial::kTall, half = dial::kWide / 2;  // rows from the middle
  const int wide = (int) std::ceil(std::sqrt((float) (half * half - near * near)));
  return std::max(0, half - wide - 1) / dial::kPart;
}

// Each core takes the next strip until there are none left. That way they finish together, whatever else one of them has to do.
void Panel::show() {
  this->began_ = esp_timer_get_time();
  this->changed_ = this->canvas_->finish();
  this->begin_picture_(this->changed_);
  this->next_.store(0);
  this->drawing_.store(2);
  this->busy_.store(true, std::memory_order_release);
  xTaskNotifyGive(this->task_);
  this->draw_(*this->brushes_[1]);
  this->speed_.shared_us += esp_timer_get_time() - this->began_;
}

void Panel::draw_task_(void *self) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    static_cast<Panel *>(self)->draw_(*static_cast<Panel *>(self)->brushes_[0]);
    App.wake_loop_threadsafe();
  }
}

void Panel::draw_(dial::Brush &brush) {
  for (int b; (b = this->next_.fetch_add(1)) < dial::kBands;) {
    if (!(this->changed_ >> b & 1)) continue;
    this->canvas_->paint(b, brush);
    this->strip_painted_(b, brush);
  }
  if (this->drawing_.fetch_sub(1) != 1) return;  // the other core still has a strip to finish
  this->end_picture_();
  const uint32_t took = esp_timer_get_time() - this->began_;
  portENTER_CRITICAL(&this->lock_);
  this->speed_.pictures++;
  this->speed_.strips += __builtin_popcountll(this->changed_);
  this->speed_.total_us += took;
  this->speed_.worst_us = std::max(this->speed_.worst_us, took);
  portEXIT_CRITICAL(&this->lock_);
  this->shown_.store(true, std::memory_order_release);
  this->busy_.store(false, std::memory_order_release);
}

Panel::Speed Panel::speed() {
  portENTER_CRITICAL(&this->lock_);
  const Speed s = this->speed_;
  this->speed_ = {};
  portEXIT_CRITICAL(&this->lock_);
  return s;
}

bool Panel::begin_backlight_(gpio_num_t pin) {
  ledc_timer_config_t timer = {};
  timer.speed_mode = LEDC_LOW_SPEED_MODE;
  timer.duty_resolution = LEDC_TIMER_12_BIT;
  timer.timer_num = LEDC_TIMER_0;
  timer.freq_hz = 5000;
  timer.clk_cfg = LEDC_AUTO_CLK;
  TRY(ledc_timer_config(&timer));
  ledc_channel_config_t channel = {};
  channel.gpio_num = pin;
  channel.speed_mode = LEDC_LOW_SPEED_MODE;
  channel.channel = LEDC_CHANNEL_0;
  channel.timer_sel = LEDC_TIMER_0;
  TRY(ledc_channel_config(&channel));  // dark until there is a picture
  return true;
}

void Panel::backlight_(int percent) {
  if (percent == this->bright_ || !this->shown_.load(std::memory_order_acquire)) return;
  this->bright_ = percent;
  const float p = percent / 100.f;  // equal steps to the eye
  ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, percent <= 0 ? 0 : std::max(40L, std::lround(4095 * p * p)));
  ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

// ---- the knob

// The chip counts the clicks by itself, so none get lost while something else is going on.
bool Panel::begin_clicks_(gpio_num_t a, gpio_num_t b) {
  pcnt_unit_config_t unit = {};
  unit.low_limit = -30000;
  unit.high_limit = 30000;
  unit.flags.accum_count = true;
  TRY(pcnt_new_unit(&unit, &this->knob_));
  pcnt_glitch_filter_config_t filter = {};
  filter.max_glitch_ns = 10000;
  TRY(pcnt_unit_set_glitch_filter(this->knob_, &filter));
  const auto channel = [this](gpio_num_t edge, gpio_num_t level, bool with) -> esp_err_t {
    pcnt_chan_config_t config = {};
    config.edge_gpio_num = edge;
    config.level_gpio_num = level;
    pcnt_channel_handle_t c = nullptr;
    if (esp_err_t e = pcnt_new_channel(this->knob_, &config, &c); e != ESP_OK) return e;
    pcnt_channel_set_edge_action(c, PCNT_CHANNEL_EDGE_ACTION_INCREASE, PCNT_CHANNEL_EDGE_ACTION_DECREASE);
    return pcnt_channel_set_level_action(c, with ? PCNT_CHANNEL_LEVEL_ACTION_KEEP : PCNT_CHANNEL_LEVEL_ACTION_INVERSE, with ? PCNT_CHANNEL_LEVEL_ACTION_INVERSE : PCNT_CHANNEL_LEVEL_ACTION_KEEP);
  };
  TRY(channel(a, b, false));
  TRY(channel(b, a, true));
  TRY(pcnt_unit_add_watch_point(this->knob_, unit.low_limit));
  TRY(pcnt_unit_add_watch_point(this->knob_, unit.high_limit));
  TRY(pcnt_unit_enable(this->knob_));
  TRY(pcnt_unit_clear_count(this->knob_));
  TRY(pcnt_unit_start(this->knob_));
  return true;
}

// ---- touch

bool Panel::begin_bus_(gpio_num_t data, gpio_num_t clock) {
  i2c_master_bus_config_t bus = {};
  bus.i2c_port = I2C_NUM_0;
  bus.sda_io_num = data;
  bus.scl_io_num = clock;
  bus.clk_source = I2C_CLK_SRC_DEFAULT;
  bus.glitch_ignore_cnt = 7;
  bus.flags.enable_internal_pullup = true;
  TRY(i2c_new_master_bus(&bus, &this->bus_));
  return true;
}

bool Panel::add_device_(uint8_t address, uint32_t speed, i2c_master_dev_handle_t *device) {
  i2c_device_config_t config = {};
  config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
  config.device_address = address;
  config.scl_speed_hz = speed;
  TRY(i2c_master_bus_add_device(this->bus_, &config, device));
  return true;
}

bool Panel::ask_touch_(Finger &finger) {
  const uint8_t first = 0x02;
  uint8_t got[5];  // fingers, then x and y
  if (i2c_master_transmit_receive(this->touch_, &first, 1, got, sizeof(got), 5) != ESP_OK) return false;
  finger.x = (float) ((got[1] & 15) << 8 | got[2]) / dial::kSharp;
  finger.y = (float) ((got[3] & 15) << 8 | got[4]) / dial::kSharp;
  finger.down = got[0] != 0 && finger.x < dial::kSize && finger.y < dial::kSize;
  return true;
}

void Panel::input(dial::Dial &dial, uint32_t now) {
  if (this->knob_ != nullptr) {
    int count = 0;
    pcnt_unit_get_count(this->knob_, &count);
    const int n = clicks_in(count - this->clicks_ * kPerClick);
    if (n != 0) { this->clicks_ += n; dial.turn(n); }

    const bool down = this->knob_down_(now);
    if (down != this->bounce_) { this->bounce_ = down; this->bounce_at_ = now; }
    if (down != this->pressed_ && now - this->bounce_at_ >= kBounce) {
      this->pressed_ = down;
      if (down) dial.knobDown(); else dial.knobUp();
    }
  }
  Finger f;
  if (this->touch_ != nullptr && this->read_finger_(now, f)) {
    if (f.down && !this->finger_) dial.touchDown(f.x, f.y);
    else if (f.down) dial.touchMove(f.x, f.y);
    else if (this->finger_) dial.touchUp();
    this->finger_ = f.down;
  }
}

}  // namespace esphome::havelo_dial
#endif
