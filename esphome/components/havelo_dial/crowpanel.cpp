#ifdef USE_ESP32
#include "crowpanel.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <driver/gpio.h>
#include <driver/ledc.h>
#include <driver/spi_master.h>
#include <esp_heap_caps.h>
#include <esp_lcd_gc9a01.h>
#include <esp_lcd_panel_io.h>
#include <esp_timer.h>
#include "esphome/core/application.h"
#include "esphome/core/log.h"

namespace esphome::havelo_dial {

static const char *const TAG = "havelo_dial.panel";
static constexpr gpio_num_t kScreenPower = GPIO_NUM_1, kLightPower = GPIO_NUM_2, kBacklight = GPIO_NUM_46, kPowerLight = GPIO_NUM_40;
static constexpr gpio_num_t kClock = GPIO_NUM_10, kData = GPIO_NUM_11, kSelect = GPIO_NUM_9, kCommand = GPIO_NUM_3, kReset = GPIO_NUM_14;
static constexpr gpio_num_t kTouchData = GPIO_NUM_6, kTouchClock = GPIO_NUM_7, kTouchSignal = GPIO_NUM_5, kTouchReset = GPIO_NUM_13;
static constexpr gpio_num_t kKnobA = GPIO_NUM_45, kKnobB = GPIO_NUM_42, kKnobPress = GPIO_NUM_41, kLights = GPIO_NUM_48;
static constexpr int kStrip = dial::kSize * dial::kBand;
static constexpr int kPerClick = 4;        // signal changes from one click of the knob to the next
static constexpr uint32_t kBounce = 12;    // ms until a press or release counts

// A click counts just before the knob settles, and only once: turning back takes as long.
static constexpr int clicks_in(int past) { return past >= 0 ? (past + 1) / kPerClick : -((1 - past) / kPerClick); }
static_assert(clicks_in(2) == 0 && clicks_in(3) == 1 && clicks_in(4) == 1 && clicks_in(8) == 2, "forward");
static_assert(clicks_in(-2) == 0 && clicks_in(-3) == -1 && clicks_in(-4) == -1 && clicks_in(-8) == -2, "back");
static_assert(clicks_in(3 - 4) == 0 && clicks_in(2 - 4) == 0 && clicks_in(1 - 4) == -1, "shaking around a click does nothing");

#define TRY(what) if (esp_err_t e = (what); e != ESP_OK) { ESP_LOGE(TAG, "%s: %s", #what, esp_err_to_name(e)); return false; }

bool CrowPanel::begin() {
  // Everything the drawing touches for each pixel stays in the chip's own fast memory.
  heap_caps_malloc_extmem_enable(1 << 20);
  this->canvas_ = new dial::Canvas();  // NOLINT: lives as long as the dial
  this->canvas_->reserve(8000, 400, 160);
#ifdef CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL
  heap_caps_malloc_extmem_enable(CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL);
#endif
  for (auto &s : this->strips_) {
    s = (uint16_t *) heap_caps_malloc(kStrip * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (s == nullptr) { ESP_LOGE(TAG, "Not enough memory to draw"); return false; }
  }
  this->free_ = xSemaphoreCreateCounting(2, 2);
#ifdef HAVELO_TEST
  // A virtual chip has no screen or knob. It keeps the picture, and gestures arrive as actions.
  this->picture_ = (uint16_t *) heap_caps_calloc(dial::kSize * dial::kSize, 2, MALLOC_CAP_SPIRAM);
#else
  if (!this->begin_screen_()) return false;
  // Without these the dial can still show what is going on.
  if (!this->begin_touch_()) ESP_LOGE(TAG, "The touch screen doesn't answer");
  if (!this->begin_knob_()) ESP_LOGE(TAG, "The knob doesn't work");
  if (!this->begin_lights_()) ESP_LOGE(TAG, "The lights don't work");
#endif
  return xTaskCreatePinnedToCore(draw_task_, "draw", 6144, this, 2, &this->task_, 0) == pdPASS;
}

// ---- the screen

bool CrowPanel::begin_screen_() {
  gpio_config_t out = {};
  out.mode = GPIO_MODE_OUTPUT;
  out.pin_bit_mask = 1ULL << kScreenPower | 1ULL << kLightPower | 1ULL << kPowerLight;
  TRY(gpio_config(&out));
  gpio_set_level(kScreenPower, 1);
  gpio_set_level(kLightPower, 1);
  gpio_set_level(kPowerLight, 1);  // this one is on when low, and would tint the glow

  ledc_timer_config_t timer = {};
  timer.speed_mode = LEDC_LOW_SPEED_MODE;
  timer.duty_resolution = LEDC_TIMER_12_BIT;
  timer.timer_num = LEDC_TIMER_0;
  timer.freq_hz = 5000;
  timer.clk_cfg = LEDC_AUTO_CLK;
  TRY(ledc_timer_config(&timer));
  ledc_channel_config_t channel = {};
  channel.gpio_num = kBacklight;
  channel.speed_mode = LEDC_LOW_SPEED_MODE;
  channel.channel = LEDC_CHANNEL_0;
  channel.timer_sel = LEDC_TIMER_0;
  TRY(ledc_channel_config(&channel));  // dark until there is a picture

  spi_bus_config_t bus = {};
  bus.sclk_io_num = kClock;
  bus.mosi_io_num = kData;
  bus.miso_io_num = bus.quadwp_io_num = bus.quadhd_io_num = -1;
  bus.max_transfer_sz = kStrip * 2;
  TRY(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));

  esp_lcd_panel_io_spi_config_t spi = {};
  spi.cs_gpio_num = kSelect;
  spi.dc_gpio_num = kCommand;
  spi.pclk_hz = 80 * 1000 * 1000;
  spi.lcd_cmd_bits = spi.lcd_param_bits = 8;
  spi.trans_queue_depth = 2;
  spi.user_ctx = this;
  spi.on_color_trans_done = [](esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t *, void *self) {
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(static_cast<CrowPanel *>(self)->free_, &woken);
    return woken == pdTRUE;
  };
  esp_lcd_panel_io_handle_t io = nullptr;
  TRY(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t) SPI2_HOST, &spi, &io));

  esp_lcd_panel_dev_config_t panel = {};
  panel.reset_gpio_num = kReset;
  panel.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR;
  panel.bits_per_pixel = 16;
  TRY(esp_lcd_new_panel_gc9a01(io, &panel, &this->panel_));
  TRY(esp_lcd_panel_reset(this->panel_));
  TRY(esp_lcd_panel_init(this->panel_));
  TRY(esp_lcd_panel_invert_color(this->panel_, true));
  TRY(esp_lcd_panel_mirror(this->panel_, true, false));  // it counts its columns from the right
  TRY(esp_lcd_panel_disp_on_off(this->panel_, true));
  return true;
}

void CrowPanel::show() {
  this->busy_.store(true, std::memory_order_release);
  xTaskNotifyGive(this->task_);
}

void CrowPanel::draw_task_(void *self) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    static_cast<CrowPanel *>(self)->draw_();
    App.wake_loop_threadsafe();
  }
}

// One strip is drawn while the one before it is on its way to the screen.
void CrowPanel::draw_() {
  const int64_t start = esp_timer_get_time();
  const uint32_t changed = this->canvas_->finish();
  int next = 0;
  for (int b = 0; b < dial::kBands; b++) {
    if (!(changed >> b & 1)) continue;
    uint16_t *strip = this->strips_[next ^= 1];
    xSemaphoreTake(this->free_, portMAX_DELAY);
    this->canvas_->render(b, strip);
#ifdef HAVELO_TEST
    std::memcpy(this->picture_ + b * kStrip, strip, kStrip * 2);
    xSemaphoreGive(this->free_);
#else
    for (int i = 0; i < kStrip; i++) strip[i] = __builtin_bswap16(strip[i]);  // the screen wants the high byte first
    if (esp_lcd_panel_draw_bitmap(this->panel_, 0, b * dial::kBand, dial::kSize, (b + 1) * dial::kBand, strip) != ESP_OK) {
      xSemaphoreGive(this->free_);
      this->canvas_->redrawAll();  // try again with the next picture
    }
#endif
  }
  const uint32_t took = esp_timer_get_time() - start;
  portENTER_CRITICAL(&this->lock_);
  this->speed_.pictures++;
  this->speed_.strips += __builtin_popcount(changed);
  this->speed_.total_us += took;
  this->speed_.worst_us = std::max(this->speed_.worst_us, took);
  portEXIT_CRITICAL(&this->lock_);
  this->shown_.store(true, std::memory_order_release);
  this->busy_.store(false, std::memory_order_release);
}

CrowPanel::Speed CrowPanel::speed() {
  portENTER_CRITICAL(&this->lock_);
  const Speed s = this->speed_;
  this->speed_ = {};
  portEXIT_CRITICAL(&this->lock_);
  return s;
}

// ---- the knob

bool CrowPanel::begin_knob_() {
  gpio_config_t in = {};
  in.mode = GPIO_MODE_INPUT;
  in.pull_up_en = GPIO_PULLUP_ENABLE;
  in.pin_bit_mask = 1ULL << kKnobA | 1ULL << kKnobB | 1ULL << kKnobPress;
  TRY(gpio_config(&in));

  // The chip counts the clicks by itself, so none get lost while something else is going on.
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
  TRY(channel(kKnobA, kKnobB, false));
  TRY(channel(kKnobB, kKnobA, true));
  TRY(pcnt_unit_add_watch_point(this->knob_, unit.low_limit));
  TRY(pcnt_unit_add_watch_point(this->knob_, unit.high_limit));
  TRY(pcnt_unit_enable(this->knob_));
  TRY(pcnt_unit_clear_count(this->knob_));
  TRY(pcnt_unit_start(this->knob_));
  return true;
}

// ---- touch

bool CrowPanel::begin_touch_() {
  gpio_config_t out = {};
  out.mode = GPIO_MODE_OUTPUT;
  out.pin_bit_mask = 1ULL << kTouchReset;
  TRY(gpio_config(&out));
  gpio_config_t in = {};
  in.mode = GPIO_MODE_INPUT;
  in.pull_up_en = GPIO_PULLUP_ENABLE;
  in.pin_bit_mask = 1ULL << kTouchSignal;
  TRY(gpio_config(&in));
  gpio_set_level(kTouchReset, 0);
  vTaskDelay(pdMS_TO_TICKS(10));
  gpio_set_level(kTouchReset, 1);
  vTaskDelay(pdMS_TO_TICKS(50));

  i2c_master_bus_config_t bus = {};
  bus.i2c_port = I2C_NUM_0;
  bus.sda_io_num = kTouchData;
  bus.scl_io_num = kTouchClock;
  bus.clk_source = I2C_CLK_SRC_DEFAULT;
  bus.glitch_ignore_cnt = 7;
  bus.flags.enable_internal_pullup = true;
  i2c_master_bus_handle_t handle = nullptr;
  TRY(i2c_new_master_bus(&bus, &handle));
  i2c_device_config_t device = {};
  device.dev_addr_length = I2C_ADDR_BIT_LEN_7;
  device.device_address = 0x15;
  device.scl_speed_hz = 400000;
  TRY(i2c_master_bus_add_device(handle, &device, &this->touch_));
  const uint8_t awake[] = {0xFE, 1};  // otherwise it sleeps after a few seconds and misses the first tap
  TRY(i2c_master_transmit(this->touch_, awake, sizeof(awake), 20));
  return true;
}

void CrowPanel::input(dial::Dial &dial, uint32_t now) {
#ifndef HAVELO_TEST
  if (this->knob_ != nullptr) {
    int count = 0;
    pcnt_unit_get_count(this->knob_, &count);
    const int n = clicks_in(count - this->clicks_ * kPerClick);
    if (n != 0) { this->clicks_ += n; dial.turn(n); }

    const bool down = gpio_get_level(kKnobPress) == 0;
    if (down != this->bounce_) { this->bounce_ = down; this->bounce_at_ = now; }
    if (down != this->pressed_ && now - this->bounce_at_ >= kBounce) {
      this->pressed_ = down;
      if (down) dial.knobDown(); else dial.knobUp();
    }
  }
  if (this->touch_ != nullptr && now - this->touch_at_ >= 8 && (this->finger_ || gpio_get_level(kTouchSignal) == 0)) {
    this->touch_at_ = now;
    const uint8_t first = 0x02;
    uint8_t got[5];  // fingers, then x and y
    if (i2c_master_transmit_receive(this->touch_, &first, 1, got, sizeof(got), 5) == ESP_OK) {
      const float x = (got[1] & 15) << 8 | got[2], y = (got[3] & 15) << 8 | got[4];
      const bool down = got[0] != 0 && x < dial::kSize && y < dial::kSize;
      if (down && !this->finger_) dial.touchDown(x, y);
      else if (down) dial.touchMove(x, y);
      else if (this->finger_) dial.touchUp();
      this->finger_ = down;
    }
  }
#endif
}

// ---- the lights

bool CrowPanel::begin_lights_() {
  rmt_tx_channel_config_t channel = {};
  channel.gpio_num = kLights;
  channel.clk_src = RMT_CLK_SRC_DEFAULT;
  channel.resolution_hz = 10 * 1000 * 1000;  // steps of 0.1 µs
  channel.mem_block_symbols = 64;
  channel.trans_queue_depth = 2;
  TRY(rmt_new_tx_channel(&channel, &this->lights_));
  rmt_bytes_encoder_config_t bits = {};  // WS2812: a short pulse is 0, a long one is 1
  bits.bit0 = {.duration0 = 3, .level0 = 1, .duration1 = 9, .level1 = 0};
  bits.bit1 = {.duration0 = 9, .level0 = 1, .duration1 = 3, .level1 = 0};
  bits.flags.msb_first = 1;
  TRY(rmt_new_bytes_encoder(&bits, &this->encoder_));
  TRY(rmt_enable(this->lights_));
  return true;
}

void CrowPanel::backlight_(int percent) {
  if (percent == this->bright_) return;
  this->bright_ = percent;
  const float p = percent / 100.f;  // equal steps to the eye
  ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, percent <= 0 ? 0 : std::max(40L, std::lround(4095 * p * p)));
  ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

void CrowPanel::light(const dial::Glow &glow, int backlight, uint32_t now) {
#ifndef HAVELO_TEST
  if (this->shown_.load(std::memory_order_acquire)) this->backlight_(backlight);
  if (this->lights_ == nullptr || now - this->glow_at_ < 16) return;
  this->glow_at_ = now;
  // Fade to the new color, as in the simulator.
  const float to[5] = {(float) (glow.color >> 16 & 255), (float) (glow.color >> 8 & 255), (float) (glow.color & 255), glow.strength, glow.lit};
  for (int i = 0; i < 5; i++) this->glow_[i] += (to[i] - this->glow_[i]) * .12f;
  uint8_t bytes[15];
  static const int order[3] = {1, 0, 2};  // green, red, blue
  for (int i = 0; i < 15; i++) {
    const float c = this->glow_[order[i % 3]] / 255;
    const float share = dial::clampf(this->glow_[4] - i / 3, 0, 1);  // the timer puts them out one by one
    bytes[i] = std::lround(c * c * this->glow_[3] * share * 255);
  }
  if (this->lit_ && std::memcmp(bytes, this->sent_, sizeof(bytes)) == 0) return;
  std::memcpy(this->sent_, bytes, sizeof(bytes));  // it has to stay in place while it is sent
  this->lit_ = true;
  rmt_transmit_config_t once = {};
  rmt_transmit(this->lights_, this->encoder_, this->sent_, sizeof(this->sent_), &once);
#endif
}

}  // namespace esphome::havelo_dial
#endif
