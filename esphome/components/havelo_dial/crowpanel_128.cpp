#include "esphome/core/defines.h"
#if defined(USE_ESP32) && defined(HAVELO_DIAL_128)
#include "crowpanel_128.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <driver/spi_master.h>
#include <esp_heap_caps.h>
#include <esp_lcd_gc9a01.h>
#include <esp_lcd_panel_io.h>
#include "esphome/core/log.h"

namespace esphome::havelo_dial {

static const char *const TAG = "havelo_dial.crowpanel";
static constexpr gpio_num_t kScreenPower = GPIO_NUM_1, kLightPower = GPIO_NUM_2, kBacklight = GPIO_NUM_46, kPowerLight = GPIO_NUM_40;
static constexpr gpio_num_t kClock = GPIO_NUM_10, kData = GPIO_NUM_11, kSelect = GPIO_NUM_9, kCommand = GPIO_NUM_3, kReset = GPIO_NUM_14;
static constexpr gpio_num_t kTouchData = GPIO_NUM_6, kTouchClock = GPIO_NUM_7, kTouchSignal = GPIO_NUM_5, kTouchReset = GPIO_NUM_13;
static constexpr gpio_num_t kKnobA = GPIO_NUM_45, kKnobB = GPIO_NUM_42, kKnobPress = GPIO_NUM_41, kLights = GPIO_NUM_48;

// ---- the screen

bool CrowPanel128::begin_screen_() {
  gpio_config_t out = {};
  out.mode = GPIO_MODE_OUTPUT;
  out.pin_bit_mask = 1ULL << kScreenPower | 1ULL << kLightPower | 1ULL << kPowerLight;
  TRY(gpio_config(&out));
  gpio_set_level(kScreenPower, 1);
  gpio_set_level(kLightPower, 1);
  gpio_set_level(kPowerLight, 1);  // this one is on when low, and would tint the glow

  if (!this->begin_backlight_(kBacklight)) return false;

  for (auto &strip : {&this->strips_[0][0], &this->strips_[0][1], &this->strips_[1][0], &this->strips_[1][1]}) {
    *strip = (uint16_t *) heap_caps_malloc(kStrip * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (*strip == nullptr) { ESP_LOGE(TAG, "Not enough memory to draw"); return false; }
  }
  this->sending_ = xSemaphoreCreateMutex();
  std::memset(this->is_, 0xFF, sizeof(this->is_));  // nobody knows what it shows after the power comes on, so everything is sent once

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
  esp_lcd_panel_io_handle_t io = nullptr;
  TRY(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t) SPI2_HOST, &spi, &io));

  esp_lcd_panel_dev_config_t panel = {};
  panel.reset_gpio_num = kReset;
  panel.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR;
  panel.bits_per_pixel = 16;
  TRY(esp_lcd_new_panel_gc9a01(io, &panel, &this->screen_));
  TRY(esp_lcd_panel_reset(this->screen_));
  TRY(esp_lcd_panel_init(this->screen_));
  TRY(esp_lcd_panel_invert_color(this->screen_, true));
  TRY(esp_lcd_panel_mirror(this->screen_, true, false));  // it counts its columns from the right
  TRY(esp_lcd_panel_disp_on_off(this->screen_, true));
  return true;
}

// Both cores do this. The screen takes a strip once the one before it has arrived, so of a core's two strips the older one is always free again.
void CrowPanel128::strip_painted_(int band, const dial::Brush &brush) {
  // Only what changed, from the first such part to the last
  int from = dial::kParts, to = 0;
  for (int part = first_part_(band), last = dial::kParts - part; part < last; part++) {
    const uint32_t sum = sum_of_(brush, part);
    if (sum == this->is_[band][part]) continue;
    this->is_[band][part] = sum;
    from = std::min(from, part);
    to = part + 1;
  }
  if (from >= to) return;
  const int core = &brush == this->brushes_[1], x = from * dial::kPart, wide = (to - from) * dial::kPart;
  uint16_t *strip = this->strips_[core][this->now_[core] ^= 1];
  for (int y = 0; y < dial::kTall; y++) dial::Canvas::convert(brush, y, x, wide, strip + y * wide);
  for (int i = 0; i < wide * dial::kTall; i++) strip[i] = __builtin_bswap16(strip[i]);  // the screen wants the high byte first
  xSemaphoreTake(this->sending_, portMAX_DELAY);
  const esp_err_t sent = esp_lcd_panel_draw_bitmap(this->screen_, x, band * dial::kBand, x + wide, (band + 1) * dial::kBand, strip);
  xSemaphoreGive(this->sending_);
  if (sent == ESP_OK) return;
  for (int part = from; part < to; part++) this->is_[band][part] = ~this->is_[band][part];
  this->canvas_->redrawAll();  // try again with the next picture
}

// ---- the knob

bool CrowPanel128::begin_knob_() {
  gpio_config_t in = {};
  in.mode = GPIO_MODE_INPUT;
  in.pull_up_en = GPIO_PULLUP_ENABLE;
  in.pin_bit_mask = 1ULL << kKnobA | 1ULL << kKnobB | 1ULL << kKnobPress;
  TRY(gpio_config(&in));
  return this->begin_clicks_(kKnobA, kKnobB);
}

bool CrowPanel128::knob_down_(uint32_t now) { return gpio_get_level(kKnobPress) == 0; }

// ---- touch

bool CrowPanel128::begin_touch_() {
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

  if (!this->begin_bus_(kTouchData, kTouchClock) || !this->add_device_(0x15, 400000, &this->touch_)) return false;
  const uint8_t awake[] = {0xFE, 1};  // otherwise it sleeps after a few seconds and misses the first tap
  TRY(i2c_master_transmit(this->touch_, awake, sizeof(awake), 20));
  return true;
}

bool CrowPanel128::read_finger_(uint32_t now, Finger &finger) {
  if (now - this->touch_at_ < 8 || (!this->finger_ && gpio_get_level(kTouchSignal) != 0)) return false;
  this->touch_at_ = now;
  return this->ask_touch_(finger);
}

// ---- the lights

bool CrowPanel128::begin_lights_() {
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

void CrowPanel128::light(const dial::Glow &glow, int backlight, uint32_t now) {
  this->backlight_(backlight);
  if (this->lights_ == nullptr || now - this->glow_at_ < 16) return;
  this->glow_at_ = now;
  // Fade to the new color, as in the simulator.
  this->strength_ += (glow.strength - this->strength_) * .12f;
  this->on_ += (glow.lit - this->on_) * .12f;
  uint8_t bytes[15];
  static const int shift[3] = {8, 16, 0};  // green, red, blue
  for (int i = 0; i < 5; i++) {
    const dial::Rgb to = dial::lightOf(glow, i);
    const float share = dial::clampf(this->on_ - i, 0, 1);  // the timer puts them out one by one
    for (int k = 0; k < 3; k++) {
      float &c = this->glow_[i][k];
      c += ((to >> shift[k] & 255) / 255.f - c) * .12f;
      bytes[i * 3 + k] = std::lround(c * c * this->strength_ * share * 255);
    }
  }
  if (this->lit_ && std::memcmp(bytes, this->sent_, sizeof(bytes)) == 0) return;
  std::memcpy(this->sent_, bytes, sizeof(bytes));  // it has to stay in place while it is sent
  this->lit_ = true;
  rmt_transmit_config_t once = {};
  rmt_transmit(this->lights_, this->encoder_, this->sent_, sizeof(this->sent_), &once);
}

}  // namespace esphome::havelo_dial
#endif
