#include "havelo_dial.h"
#include "weather.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include "esphome/components/api/homeassistant_service.h"
#include "esphome/core/application.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#ifdef USE_WIFI
#include "esphome/components/wifi/wifi_component.h"
#endif
#ifdef USE_ESP32
#include <esp_heap_caps.h>
#include <esp_heap_caps_init.h>
#include <esp_timer.h>
#include <freertos/task.h>
#endif
#ifdef USE_HOST
#include <fstream>
#endif

namespace esphome::havelo_dial {

static const char *const TAG = "havelo_dial";
static constexpr uint32_t kTogether = 25;     // a light's values arrive one by one
static constexpr uint32_t kAnswer = 4000;
static constexpr uint32_t kMoreChanges = 300;  // people often change several favorites in a row

// A whole home is thousands of small texts, enough to fill the fast memory. Wi-Fi restarts the dial when it finds none left,
// so while one of these exists, everything goes to the big memory.
struct BigMemory {
#if defined(USE_ESP32) && defined(CONFIG_SPIRAM_USE_MALLOC)
  static inline int in_use = 0;
  BigMemory() { if (in_use++ == 0) heap_caps_malloc_extmem_enable(0); }
  ~BigMemory() { if (--in_use == 0) heap_caps_malloc_extmem_enable(CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL); }
#else
  BigMemory() {}
#endif
};

// CONFIG_SPIRAM_MALLOC_RESERVE_INTERNAL only comes last: malloc still takes from it. This part is only for those who ask for fast memory by name, such as Wi-Fi.
static void reserve_fast_memory() {
#if defined(USE_ESP32) && defined(CONFIG_SPIRAM_USE_MALLOC)
  constexpr size_t SIZE = 16384;
  void *part = heap_caps_malloc(SIZE, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA | MALLOC_CAP_8BIT);
  const uint32_t caps[] = {0, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA, MALLOC_CAP_8BIT | MALLOC_CAP_32BIT};
  if (part == nullptr || heap_caps_add_region_with_caps(caps, (intptr_t) part, (intptr_t) part + SIZE - 1) != ESP_OK) ESP_LOGW(TAG, "No memory set aside for Wi-Fi");
#endif
}

static bool has(const std::string &all, const char *mode) { return all.find("'" + std::string(mode) + "'") != std::string::npos; }
static bool is_color(const std::string &mode) { return mode == "hs" || mode == "xy" || mode == "rgb" || mode == "rgbw" || mode == "rgbww"; }

int HaveloDial::add_(dial::Type type, const char *entity, const char *name, const char *room) {
  Item l;
  l.entity = entity;
  l.now.id = entity;
  l.now.name = name;
  l.now.room = room;
  l.now.type = type;
  l.now.on = type == dial::Type::shade;
  if (type == dial::Type::fan) l.now.step = 100 / 3.f;
  if (type == dial::Type::speaker) l.now.title = "Playing";
  l.now.offline = true;  // until Home Assistant says otherwise
  this->items_.push_back(std::move(l));
  return this->items_.size() - 1;
}

// "None" means the light has no such value right now, for example because it is off.
void HaveloDial::follow_(int light, const char *attribute, void (*read)(Item &, const std::string &)) {
  api::global_api_server->subscribe_home_assistant_state(this->items_[light].entity, attribute, [this, light, read, attribute](StringRef value) {
    const std::string text = value.str();
    ESP_LOGD(TAG, "%s %s: %s", this->items_[light].entity, attribute == nullptr ? "state" : attribute, text.c_str());
#ifdef USE_HOST
    this->raw_[light][attribute == nullptr ? "state" : attribute] = text;
#endif
    Item &l = this->items_[light];
    l.heard = true;
    if (attribute != nullptr && text == "None") {
      if (std::strcmp(attribute, "media_title") == 0) l.now.title = "Playing";
      else if (std::strcmp(attribute, "target_temp_low") == 0) l.now.single = true;
      else return;
    } else {
      read(l, text);
    }
    l.changed = true;
    l.changed_at = millis();
  });
}

static float number(const std::string &v) { return std::atof(v.c_str()); }
static std::string degrees(float v) {
  char text[12];
  snprintf(text, sizeof(text), std::fabs(v - std::round(v)) < .01f ? "%.0f" : "%.1f", v);
  return text;
}

void HaveloDial::follow_light_(int i) {
  this->follow_(i, nullptr, [](Item &l, const std::string &v) {
    l.now.offline = v != "on" && v != "off";
    l.now.on = v == "on";
  });
  this->follow_(i, "supported_color_modes", [](Item &l, const std::string &v) {
    dial::Device &d = l.now;
    d.hasWarm = has(v, "color_temp");
    d.hasColor = has(v, "hs") || has(v, "xy") || has(v, "rgb") || has(v, "rgbw") || has(v, "rgbww");
    d.levels = d.hasWarm || d.hasColor || has(v, "brightness") || has(v, "white");
  });
  this->follow_(i, "brightness", [](Item &l, const std::string &v) { l.now.level = std::max(1.f, number(v) / 2.55f); });
  this->follow_(i, "color_mode", [](Item &l, const std::string &v) { l.now.colored = is_color(v); });
  this->follow_(i, "color_temp_kelvin", [](Item &l, const std::string &v) { l.now.warm = number(v); });
  this->follow_(i, "min_color_temp_kelvin", [](Item &l, const std::string &v) { l.now.warmMin = number(v); });
  this->follow_(i, "max_color_temp_kelvin", [](Item &l, const std::string &v) { l.now.warmMax = number(v); });
  this->follow_(i, "hs_color", [](Item &l, const std::string &v) {  // "(31.181, 31.496)"
    const size_t comma = v.find(',');
    l.now.color = number(v.substr(!v.empty() && v[0] == '('));
    l.now.rich = comma == std::string::npos ? 100 : number(v.substr(comma + 1));
  });
}

void HaveloDial::follow_shade_(int i) {
  this->follow_(i, nullptr, [](Item &l, const std::string &v) {
    l.now.offline = v == "unavailable" || v == "None";
    l.now.moving = v == "opening" ? 1 : v == "closing" ? -1 : 0;
    l.closed = v == "closed";
  });
  this->follow_(i, "supported_features", [](Item &l, const std::string &v) {
    const int can = std::atoi(v.c_str());
    l.now.levels = can & 4;     // can go to a position
    l.now.hasTilt = can & 128;  // can tilt to a position
  });
  this->follow_(i, "current_position", [](Item &l, const std::string &v) { l.now.pos = l.now.level = number(v); });
  this->follow_(i, "current_tilt_position", [](Item &l, const std::string &v) { l.now.tilt = number(v); });
}

void HaveloDial::follow_fan_(int i) {
  this->follow_(i, nullptr, [](Item &l, const std::string &v) {
    l.now.offline = v != "on" && v != "off";
    l.now.on = v == "on";
  });
  this->follow_(i, "supported_features", [](Item &l, const std::string &v) { l.now.levels = std::atoi(v.c_str()) & 1; });
  this->follow_(i, "percentage_step", [](Item &l, const std::string &v) {
    if (number(v) > 0) l.now.step = number(v);
    if (!l.known) l.now.level = l.now.step;  // its last speed isn't known while it is off
  });
  this->follow_(i, "percentage", [](Item &l, const std::string &v) {
    if (number(v) <= 0) return;
    l.now.level = number(v);
    l.known = true;
  });
}

void HaveloDial::follow_speaker_(int i) {
  this->follow_(i, nullptr, [](Item &l, const std::string &v) {
    l.now.offline = v == "unavailable" || v == "unknown" || v == "None";
    l.now.on = !l.now.offline && v != "off" && v != "standby";
    l.now.playing = v == "playing" || v == "buffering";
    l.now.idle = v == "idle" || v == "on";
  });
  this->follow_(i, "device_class", [](Item &l, const std::string &v) { l.now.tv = v == "tv"; });
  this->follow_(i, "volume_level", [](Item &l, const std::string &v) { l.now.level = number(v) * 100; });
  this->follow_(i, "media_title", [](Item &l, const std::string &v) { l.now.title = v; });
  this->follow_(i, "supported_features", [](Item &l, const std::string &v) {
    const int can = std::atoi(v.c_str());
    l.now.previous = can & 16;
    l.now.next = can & 32;
  });
}

void HaveloDial::follow_thermostat_(int i) {
  this->follow_(i, nullptr, [](Item &l, const std::string &v) {
    l.now.offline = v == "unavailable" || v == "unknown" || v == "None";
    l.now.on = !l.now.offline && v != "off";
    if (v == "heat") l.now.mode = dial::Mode::heat;
    else if (v == "cool" || v == "dry") l.now.mode = dial::Mode::cool;
    else if (l.now.on) l.now.mode = dial::Mode::both;
  });
  this->follow_(i, "hvac_modes", [](Item &l, const std::string &v) {
    auto bit = [](dial::Mode m) { return 1 << (int) m; };
    l.both = has(v, "heat_cool") ? "heat_cool" : "auto";
    l.now.modes = (has(v, "heat") ? bit(dial::Mode::heat) : 0) | (has(v, "cool") ? bit(dial::Mode::cool) : 0) | (has(v, l.both) ? bit(dial::Mode::both) : 0) | (has(v, "off") ? bit(dial::Mode::off) : 0);
  });
  // Without a step, whole degrees Fahrenheit and half degrees Celsius
  this->follow_(i, "temperature_unit", [](Item &l, const std::string &v) { if (!l.known && v.find('C') != std::string::npos) l.now.step = .5f; });
  this->follow_(i, "target_temp_step", [](Item &l, const std::string &v) { if (number(v) > 0) { l.now.step = number(v); l.known = true; } });
  this->follow_(i, "min_temp", [](Item &l, const std::string &v) { l.now.min = number(v); });
  this->follow_(i, "max_temp", [](Item &l, const std::string &v) { l.now.max = number(v); });
  this->follow_(i, "current_temperature", [](Item &l, const std::string &v) { l.now.now = number(v); });
  this->follow_(i, "temperature", [](Item &l, const std::string &v) { l.now.temp = number(v); });
  this->follow_(i, "target_temp_low", [](Item &l, const std::string &v) { l.now.low = number(v); l.now.single = false; });
  this->follow_(i, "target_temp_high", [](Item &l, const std::string &v) { l.now.high = number(v); });
}

void HaveloDial::follow_item_(int i) {
  switch (this->items_[i].now.type) {
    case dial::Type::shade: this->follow_shade_(i); break;
    case dial::Type::fan: this->follow_fan_(i); break;
    case dial::Type::speaker: this->follow_speaker_(i); break;
    case dial::Type::climate: this->follow_thermostat_(i); break;
    default: this->follow_light_(i);
  }
}

// ---- the weather on the clock

void HaveloDial::follow_weather_(const std::string &entity) {
  this->sky_ = -1;
  for (int i = 0; i < (int) this->skies_.size(); i++) if (entity == this->skies_[i].entity) this->sky_ = i;
  if (this->sky_ < 0 && !entity.empty()) {
    auto *api = api::global_api_server;
    const int i = this->sky_ = this->skies_.size();
    this->skies_.push_back({strdup(entity.c_str())});
    api->subscribe_home_assistant_state(this->skies_[i].entity, nullptr, [this, i](StringRef v) {
      const std::string text = v.str();
      this->skies_[i].gone = text == "unavailable" || text == "None";
      this->skies_[i].now.sky = dial::skyOf(text);
      this->tell_weather_();
    });
    api->subscribe_home_assistant_state(this->skies_[i].entity, "temperature", [this, i](StringRef v) {
      char *end;
      const std::string text = v.str();
      const float temp = std::strtof(text.c_str(), &end);
      if ((this->skies_[i].now.known = end != text.c_str() && std::isfinite(temp))) this->skies_[i].now.temp = temp;
      this->tell_weather_();
    });
  }
  this->tell_weather_();
}

// Older versions had fewer settings, and ESPHome only gives back what has the same size.
template<size_t N> static bool load_older(dial::Settings &to) {
  std::array<uint8_t, N> before;
  if (!global_preferences->make_preference<std::array<uint8_t, N>>(fnv1_hash("havelo_dial_settings")).load(&before)) return false;
  static_assert(sizeof(dial::Settings) > N);
  to = {};
  std::memcpy(&to, before.data(), N);
  return true;
}
void HaveloDial::load_settings_() {
  dial::Settings saved;
  if (!this->settings_.load(&saved) && !load_older<7>(saved) && !load_older<6>(saved)) return;  // up to 0.1.9, and up to 0.1.5
  if (saved.look < 3 && saved.glow < 3 && saved.rest < 5 && saved.wake < 3 && saved.clock < 2 && saved.night < 3 && saved.color < dial::kColorCount && saved.bright >= 10 && saved.bright <= 100) this->dial_.setSettings(saved);
}

// "#ddb9f8" as a number, or -1.
static int64_t color_of(const std::string &text) {
  const size_t at = !text.empty() && text[0] == '#';
  if (text.size() != at + 6 || text.find_first_not_of("0123456789abcdefABCDEF", at) != std::string::npos) return -1;
  return strtol(text.c_str() + at, nullptr, 16);
}

bool HaveloDial::set_colors(const std::string &color, const std::string &on_color, const std::string &container, const std::string &person) {
  const int64_t main = color_of(color), on = color_of(on_color), box = color_of(container);
  this->problem_ = main < 0 || on < 0 || box < 0 ? "A color looks like #ddb9f8" : person.size() >= sizeof this->colors_.person ? "That person's ID is too long" : "";
  if (!this->problem_.empty()) return false;
  AppColors next{{(uint32_t) main, (uint32_t) on, (uint32_t) box}, {}};
  std::copy(person.begin(), person.end(), next.person);
  if (this->has_colors_ && std::memcmp(&next, &this->colors_, sizeof next) == 0) return true;
  this->colors_ = next;
  this->has_colors_ = true;
  this->dial_.setColors(next.now);
  this->saved_colors_.save(&this->colors_);
  global_preferences->sync();
  return true;
}

void HaveloDial::load_colors_() {
  this->saved_colors_ = global_preferences->make_preference<AppColors>(fnv1_hash("havelo_dial_colors"));
  this->has_colors_ = this->saved_colors_.load(&this->colors_);
  this->colors_.person[sizeof this->colors_.person - 1] = 0;
  if (this->has_colors_) this->dial_.setColors(this->colors_.now);
}

#ifdef USE_API_USER_DEFINED_ACTION_RESPONSES_JSON
void HaveloDial::tell_colors(JsonObject root) const {
  char mac[MAC_ADDRESS_PRETTY_BUFFER_SIZE];
  get_mac_address_pretty_into_buffer(mac);
  root["mac"] = std::string(mac);
  root["choice"] = this->option(Setting::color);
  root["person"] = std::string(this->has_colors_ ? this->colors_.person : "");
  const std::pair<const char *, uint32_t> all[] = {{"color", this->colors_.now.main}, {"on_color", this->colors_.now.on}, {"container", this->colors_.now.box}};
  for (auto &[name, color] : all) {
    char text[8] = "";
    if (this->has_colors_) snprintf(text, sizeof text, "#%06x", (unsigned) color);
    root[name] = std::string(text);
  }
}
#endif

void HaveloDial::tell_weather_() {
  this->dial_.setDark(this->dark_);
  dial::Weather w;
  if (this->sky_ >= 0 && !this->skies_[this->sky_].gone) { w = this->skies_[this->sky_].now; w.dark = this->dark_; }
  this->dial_.setWeather(w);
}

// ---- the whole home

// Home Assistant fills this in. It lists every device the dial could show, one per line, and gives it to
// the dial piece by piece. It also says which room the dial is in, and the ID of every room. "Dial favorite" and "Dial hidden" are labels people can put on devices.
static const char *const LIST = R"({%- set fav = label_entities('Dial favorite') + label_devices('Dial favorite') | map('device_entities') | sum(start=[]) -%}{%- set hide = label_entities('Dial hidden') + label_devices('Dial hidden') | map('device_entities') | sum(start=[]) -%}{%- set ns = namespace(rows=[]) -%}
{%- for d in ['light','cover','climate','fan','media_player','scene','weather'] -%}{%- for s in states[d] if s.entity_id not in hide and not is_hidden_entity(s.entity_id) -%}
{%- set a = s.attributes -%}{%- set ns.rows = ns.rows + [[s.entity_id, s.name, area_name(s.entity_id) or '', a.get('icon' if d == 'scene' else 'device_class') or '', ('u' if s.state == 'unavailable' else '') ~ ('g' if 'entity_id' in a else '') ~ ('v' if 'volume_level' in a else '') ~ ('f' if s.entity_id in fav else '')] | join('\t')] -%}
{%- endfor -%}{%- endfor -%}{%- for d in integration_entities('esphome') | map('device_id') | unique if d and ('mac', mac) in (device_attr(d, 'connections') or []) -%}{%- set ns.rows = ns.rows + ['here\t' ~ (area_name(d) or '')] -%}{%- endfor -%}{%- for a in areas() -%}{%- set ns.rows = ns.rows + ['area\t' ~ a ~ '\t' ~ area_name(a)] -%}{%- endfor -%}{%- set all = ns.rows | join('\n') -%})";
static constexpr uint32_t kPiece = 4000, kFirstStates = 3000;

static size_t letters(const std::string &s) { return std::count_if(s.begin(), s.end(), [](char c) { return (c & 0xC0) != 0x80; }); }

void HaveloDial::ask_home_() {
#ifdef USE_API_CUSTOM_SERVICES
  const std::string from = std::to_string(letters(this->list_));
  std::string action = "esphome." + std::string(App.get_name()) + "_home_list";
  std::replace(action.begin(), action.end(), '-', '_');
  char mac[MAC_ADDRESS_PRETTY_BUFFER_SIZE];
  get_mac_address_pretty_into_buffer(mac);
  for (char &c : mac) c = std::tolower(c);
  this->asking_ = true;
  this->ask_(kList, action.c_str(), {{"part", std::string("{%- set mac = '") + mac + "' -%}" + LIST + ("list " + from + " {{ all | length }}\n{{ all[" + from + ":" + from + " + " + std::to_string(kPiece) + "] }}|")}}, true);
#endif
}

void HaveloDial::on_home_(std::string part) {
  const BigMemory big;
  size_t from = 0, size = 0;
  int start = 0;
  if (sscanf(part.c_str(), "list %zu %zu%n", &from, &size, &start) < 2 || part.size() < (size_t) start + 2 || part.back() != '|') {
    ESP_LOGW(TAG, "This isn't a list of devices");
    return;
  }
  if (from == 0) { this->list_.clear(); this->list_size_ = size; }
  if (from != letters(this->list_) || size != this->list_size_) {  // the home changed while asking
    this->list_.clear();
    this->ask_at_ = millis() + 1000;
    this->asking_ = false;
    return;
  }
  this->list_.append(part, start + 1, part.size() - start - 2);
  if (letters(this->list_) < size && part.size() > (size_t) start + 2) { this->ask_home_(); return; }
  this->asking_ = false;
  this->ask_at_ = millis() + this->ask_again_;
  ESP_LOGD(TAG, "Home Assistant listed %u characters", (unsigned) size);
  this->home_text_ = std::move(this->list_);
  this->list_ = {};
  if (!this->arrange_home_(this->rest_)) this->ask_at_ = millis() + 5000;
}

// Makes rooms of the last list. Returns false when someone used the dial just now, so nothing moves under their fingers.
bool HaveloDial::arrange_home_(uint32_t quiet) {
  const BigMemory big;
  this->picks_.areas = dial::readAreas(this->home_text_);
  dial::Home home = dial::arrange(dial::readRows(this->home_text_), this->home_, dial::readRoom(this->home_text_), this->own_ ? &this->picks_ : nullptr);
  const std::string looks = dial::describe(home);
  if (looks == this->shown_home_ && this->shown_at_ != 0) return true;
  if (this->online_ && !this->dial_.untouched(quiet)) return false;
  this->shown_home_ = looks;
  this->show_home_(std::move(home));
  return true;
}

// ---- this dial's own favorites

bool HaveloDial::set_favorites(const std::vector<std::string> &devices, bool all_rooms) {
  dial::Picks picks;
  picks.list = devices;
  picks.rooms = all_rooms;
  return this->change_favorites_(std::move(picks), true);
}

bool HaveloDial::use_labels() { return this->change_favorites_({}, false); }

bool HaveloDial::change_favorites_(dial::Picks picks, bool own) {
  const BigMemory big;
  this->problem_ = !this->whole_home_ ? "This dial's devices are in its configuration" : dial::wrongWith(picks.list);
  if (!this->problem_.empty()) return false;
  this->newest_ = own ? dial::newest(this->favorite_list_(), picks.list) : "";
  this->own_ = own;
  this->picks_ = std::move(picks);
  this->new_picks_ = true;
  this->picked_at_ = millis();
  this->save_favorites_();
  if (own) ESP_LOGI(TAG, "This dial has its own list of favorites now: %u", (unsigned) this->picks_.list.size());
  else ESP_LOGI(TAG, "Favorites come from labels again");
  return true;
}

std::vector<std::string> HaveloDial::favorite_list_() const {
  if (this->own_) return this->picks_.list;
  if (!this->new_picks_) return dial::favoritesOf(this->home_);
  return dial::favoritesOf(dial::arrange(dial::readRows(this->home_text_), this->home_));  // the dial doesn't show it yet
}

std::optional<float> HaveloDial::favorites() const {
  if (this->shown_at_ == 0 && !this->own_) return {};
  const BigMemory big;
  const auto list = this->favorite_list_();
  const auto scene = [](const std::string &entry) { return entry.rfind("scene.", 0) == 0; };
  const int scenes = std::count_if(list.begin(), list.end(), scene);
  return list.size() - scenes + (scenes > 0);  // scenes share a page
}

#ifdef USE_API_USER_DEFINED_ACTION_RESPONSES_JSON
void HaveloDial::tell_favorites(JsonObject root) const {
  const BigMemory big;
  char mac[MAC_ADDRESS_PRETTY_BUFFER_SIZE];
  get_mac_address_pretty_into_buffer(mac);
  root["mac"] = std::string(mac);
  JsonArray devices = root["devices"].to<JsonArray>();
  for (auto &entry : this->favorite_list_()) devices.add(entry);
  root["all_rooms"] = !this->own_ || this->picks_.rooms;
  root["labels"] = !this->own_;
  const auto rows = dial::readRows(this->home_text_);
  root["labeled"] = (int) std::count_if(rows.begin(), rows.end(), [](const dial::Listed &r) { return r.favorite && r.entity.rfind("weather.", 0) != 0; });
}
#endif

// ESPHome keeps small things of a fixed size, so the list is saved in pieces.
struct SavedList { uint32_t size, check; };

void HaveloDial::save_favorites_() {
  std::string text;
  if (this->own_) {
    text = this->picks_.rooms ? "rooms" : "alone";
    for (auto &entry : this->picks_.list) text += "\n" + entry;
  }
  for (size_t i = 0; i * kPieceSize < text.size(); i++) {
    std::array<char, kPieceSize> piece{};
    std::copy_n(text.begin() + i * kPieceSize, std::min(kPieceSize, text.size() - i * kPieceSize), piece.begin());
    this->saved_favorites_[i + 1].save(&piece);
  }
  const SavedList head{(uint32_t) text.size(), fnv1_hash(text)};
  this->saved_favorites_[0].save(&head);
  global_preferences->sync();
}

void HaveloDial::load_favorites_() {
  const BigMemory big;
  const uint32_t key = fnv1_hash("havelo_dial_favorites");
  this->saved_favorites_.push_back(global_preferences->make_preference<SavedList>(key));
  for (size_t i = 0; i < kPieces; i++) this->saved_favorites_.push_back(global_preferences->make_preference<std::array<char, kPieceSize>>(key + 1 + i));
  SavedList head;
  if (!this->saved_favorites_[0].load(&head) || head.size == 0 || head.size > kPieces * kPieceSize) return;
  std::string text;
  for (size_t i = 0; text.size() < head.size; i++) {
    std::array<char, kPieceSize> piece;
    if (!this->saved_favorites_[i + 1].load(&piece)) return;
    text.append(piece.data(), std::min<size_t>(kPieceSize, head.size - text.size()));
  }
  if (fnv1_hash(text) != head.check) { ESP_LOGW(TAG, "The saved favorites are damaged"); return; }
  size_t at = text.find('\n');
  this->own_ = true;
  this->picks_.rooms = text.substr(0, at) != "alone";
  while (at != std::string::npos) {
    const size_t end = text.find('\n', at + 1);
    this->picks_.list.push_back(text.substr(at + 1, end == std::string::npos ? end : end - at - 1));
    at = end;
  }
}

void HaveloDial::show_home_(dial::Home home) {
  this->home_ = home;
  for (auto &l : this->items_) l.shown = -1;
  this->order_.clear();
  for (size_t d = 0; d < home.devices.size(); d++) {
    dial::Device &device = home.devices[d];
    int i = 0;
    while (i < (int) this->items_.size() && device.id != this->items_[i].entity) i++;
    // What it follows is kept for good: ESPHome can't forget it, and devices often come back.
    if (i == (int) this->items_.size()) { this->add_(device.type, strdup(device.id.c_str()), "", ""); this->follow_item_(i); }
    Item &l = this->items_[i];
    l.now.name = device.name;
    l.now.room = device.room;
    l.now.tv = device.tv;
    l.shown = d;
    this->order_.push_back(i);
    device = l.now;
  }
  this->scenes_.clear();
  for (auto &s : home.scenes) this->scenes_.push_back({this->scene_ids_.insert(s.id).first->c_str(), "", ""});
  this->follow_weather_(home.weather);
  this->shown_at_ = millis();
  ESP_LOGI(TAG, "The home has %u devices in %u rooms", (unsigned) home.devices.size(), (unsigned) home.rooms.size());
  this->dial_.setHome(std::move(home));
}

void HaveloDial::follow_home_(uint32_t now, bool connected) {
  if (!connected) { this->asking_ = false; this->asked_.clear(); this->list_.clear(); this->ask_at_ = now + 500; this->told_ = 0; return; }
  if (!this->asking_ && (int32_t) (now - this->ask_at_) >= 0) this->ask_home_();
  if (this->new_picks_ && (int32_t) (now - this->picked_at_) > (int32_t) kMoreChanges && !this->home_text_.empty() && (!this->online_ || this->dial_.untouched(1500)) && this->arrange_home_(0)) {
    this->new_picks_ = false;
    if (!this->newest_.empty()) this->dial_.showFavorite(dial::favoritePage(this->home_, this->newest_, this->picks_));
  }
  // Home Assistant only asks once, when it connects, what the dial wants to follow. Tell it about newer things.
  const auto &all = api::global_api_server->get_state_subs();
  for (int n = 0; n < 20 && this->told_ < all.size(); n++) {
    api::SubscribeHomeAssistantStateResponse one;
    one.entity_id = StringRef(all[this->told_].entity_id);
    one.attribute = StringRef(all[this->told_].attribute != nullptr ? all[this->told_].attribute : "");
    for (auto &client : api::global_api_server->active_clients())
      if (!client->send_message(one)) return;
    this->told_++;
  }
}

void HaveloDial::add_scene(const char *entity, const char *name, const char *room) { this->scenes_.push_back({entity, name, room}); }

void HaveloDial::setup() {
  reserve_fast_memory();
  this->whole_home_ = this->items_.empty() && this->scenes_.empty();
#ifdef USE_API_CUSTOM_SERVICES
  if (this->whole_home_) this->register_service(&HaveloDial::on_home_, "home_list", {"part"});
#endif
  dial::Home home;
  auto room = [&home](const std::string &name) {
    size_t r = 0;
    while (r < home.rooms.size() && home.rooms[r].name != name) r++;
    if (r == home.rooms.size()) { home.rooms.emplace_back(); home.rooms[r].name = name; }
    return (int) r;
  };
  for (size_t i = 0; i < this->items_.size(); i++) {
    const dial::Device &d = this->items_[i].now;
    home.devices.push_back(d);
    this->items_[i].shown = i;
    this->order_.push_back(i);
    const int r = room(d.room);
    home.rooms[r].pages.push_back({dial::Page::device, (int) i});
  }
  // a room with several lights or shades gets a page for all of them
  for (int r = 0; r < (int) home.rooms.size(); r++) {
    auto &pages = home.rooms[r].pages;
    auto count = [&](dial::Type t) { return std::count_if(pages.begin(), pages.end(), [&](const dial::Page &p) { return p.kind == dial::Page::device && home.devices[p.index].type == t; }); };
    const bool lights = count(dial::Type::light) > 1, shades = count(dial::Type::shade) > 1;
    if (shades) pages.insert(pages.begin(), {dial::Page::shades, r});
    if (lights) pages.insert(pages.begin(), {dial::Page::lights, r});
  }
  for (size_t i = 0; i < this->scenes_.size(); i++) {
    home.scenes.push_back({this->scenes_[i].entity, this->scenes_[i].name, dial::sceneIcon("", this->scenes_[i].name)});
    const int r = room(this->scenes_[i].room);
    if (home.rooms[r].scenes.empty()) home.rooms[r].pages.push_back({dial::Page::scenes, r});
    home.rooms[r].scenes.push_back(i);
  }
  this->dial_.setHome(std::move(home));

  this->settings_ = global_preferences->make_preference<dial::Settings>(fnv1_hash("havelo_dial_settings"));
  this->load_settings_();
  this->load_colors_();
  if (this->whole_home_) this->load_favorites_();
  this->dial_.connected(false, this->waiting_(false));
#ifdef USE_ESP32
#ifdef HAVELO_TEST
  this->register_service(&HaveloDial::on_test_, "test", {"what"});
#endif
#ifdef USE_OTA_STATE_LISTENER
  ota::get_global_ota_callback()->add_global_state_listener(this);
#endif
#ifdef HAVELO_DIAL_210
  this->dial_.setLights(false);
#endif
  if (!this->panel_.begin()) { this->mark_failed(); return; }
#endif

  for (int i = 0; i < (int) this->items_.size(); i++) this->follow_item_(i);
  api::global_api_server->subscribe_home_assistant_state("sun.sun", nullptr, [this](StringRef v) { this->dark_ = v.str() == "below_horizon"; this->tell_weather_(); });
  if (this->weather_ != nullptr) this->follow_weather_(this->weather_);

#ifdef USE_HOST
  this->window_ = std::make_unique<window::Window>();
  if (std::string error = this->window_->open(getenv("HAVELO_HIDDEN") != nullptr, "havelo-dial, REAL devices"); !error.empty()) {
    ESP_LOGE(TAG, "Can't open a window: %s", error.c_str());
    this->mark_failed();
    return;
  }
  if (const char *path = getenv("HAVELO_STEPS")) {
    this->steps_.open(path);
    if (const char *again = getenv("HAVELO_ASK_AGAIN")) this->ask_again_ = this->rest_ = std::atoi(again);
    this->steps_wait_ = getenv("HAVELO_STEPS_ANYTIME") == nullptr;
    for (int i = 0; i < (int) this->items_.size(); i++) if (this->items_[i].now.type == dial::Type::light) this->follow_(i, "xy_color", [](Item &, const std::string &) {});
  }
#endif
}

void HaveloDial::dump_config() {
  if (this->whole_home_) { ESP_LOGCONFIG(TAG, "Dial for every room in Home Assistant"); return; }
  ESP_LOGCONFIG(TAG, "Dial, allowed to control %u device(s):", (unsigned) this->items_.size());
  for (auto &l : this->items_) ESP_LOGCONFIG(TAG, "  %s in %s: %s", l.now.name.c_str(), l.now.room.c_str(), l.entity);
  for (auto &s : this->scenes_) ESP_LOGCONFIG(TAG, "  scene %s in %s: %s", s.name, s.room, s.entity);
}

void HaveloDial::ask_(int item, const char *action, const Data &data, bool as_template, const char *entity) {
  if (entity == nullptr) entity = item >= 0 ? this->items_[item].entity : "";
  api::HomeassistantActionRequest request;
  request.service = StringRef(action);
  auto add = [](FixedVector<api::HomeassistantServiceMap> &to, const char *k, StringRef v) {
    auto &one = to.emplace_back();
    one.key = StringRef(k);
    one.value = v;
  };
  request.data.init(as_template ? 1 : 1 + data.size());
  if (item != kList) add(request.data, "entity_id", StringRef(entity));
  if (as_template) request.data_template.init(data.size());
  std::string told;
  for (auto &[key, value] : data) {
    add(as_template ? request.data_template : request.data, key, StringRef(value));
    told += std::string(" ") + key + " " + value;
  }
  const uint32_t id = this->next_id_++;
  request.call_id = id;
  this->asked_.push_back({id, millis(), item});
  const uint32_t asked_at = millis();
  api::global_api_server->register_action_response_callback(id, [this, id, item, entity, asked_at](const api::ActionResponse &answer) {
    ESP_LOGD(TAG, "answer %u after %u ms: %s", (unsigned) id, (unsigned) (millis() - asked_at), answer.is_success() ? "done" : "refused");
    this->answered_ = true;
    std::erase_if(this->asked_, [id](const Asked &a) { return a.id == id; });
    if (!answer.is_success()) ESP_LOGW(TAG, "%s refused: %s", entity, answer.get_error_message().c_str());
    if (item == kList && !answer.is_success()) { this->asking_ = false; this->ask_at_ = millis() + 2000; }
    if (item < 0) return;
    const int shown = this->items_[item].shown;
    if (shown < 0) return;
    if (!answer.is_success()) this->dial_.refused(shown);
    // only the answer to the newest change counts
    else if (std::none_of(this->asked_.begin(), this->asked_.end(), [item](const Asked &a) { return a.item == item; })) this->dial_.accepted(shown);
  });
  if (item == kList) ESP_LOGD(TAG, "asking for the devices in this home");
  else ESP_LOGI(TAG, "%s %s%s", action, entity, told.c_str());
  api::global_api_server->send_homeassistant_action(request);
}

void HaveloDial::send(const std::vector<dial::Command> &together) {
  using dial::Command;
  for (auto &c : together) {
    if (c.kind == Command::scene && c.index >= 0 && c.index < (int) this->scenes_.size()) this->ask_(kScene, "scene.turn_on", {}, false, this->scenes_[c.index].entity);
    if (c.kind == Command::scene || c.index < 0 || c.index >= (int) this->order_.size()) continue;
    const int item = this->order_[c.index];
    auto number = [](float v) { return std::to_string((int) std::lround(v)); };
    const dial::Device &d = this->items_[item].now;
    if (d.type == dial::Type::shade) {
      switch (c.kind) {
        case Command::level:
          if (d.levels) this->ask_(item, "cover.set_cover_position", {{"position", number(c.value)}});
          else this->ask_(item, c.value >= 50 ? "cover.open_cover" : "cover.close_cover");
          break;
        case Command::stop: this->ask_(item, "cover.stop_cover"); break;
        case Command::tilt: this->ask_(item, "cover.set_cover_tilt_position", {{"tilt_position", number(c.value)}}); break;
        default: break;
      }
      continue;
    }
    if (d.type == dial::Type::climate) {
      if (c.kind == Command::target) this->ask_(item, "climate.set_temperature", {{"temperature", degrees(c.value)}});
      if (c.kind == Command::range) this->ask_(item, "climate.set_temperature", {{"target_temp_low", degrees(c.value)}, {"target_temp_high", degrees(c.value2)}});
      if (c.kind == Command::mode) this->ask_(item, "climate.set_hvac_mode", {{"hvac_mode", !c.on ? "off" : c.to == dial::Mode::heat ? "heat" : c.to == dial::Mode::cool ? "cool" : this->items_[item].both}});
      continue;
    }
    if (d.type == dial::Type::fan) {
      if (c.kind == Command::power) this->ask_(item, c.on ? "fan.turn_on" : "fan.turn_off");
      if (c.kind == Command::level && d.levels) this->ask_(item, "fan.set_percentage", {{"percentage", number(c.value)}});
      if (c.kind == Command::level && !d.levels) this->ask_(item, "fan.turn_on");
      continue;
    }
    if (d.type == dial::Type::speaker) {
      if (c.kind == Command::power) this->ask_(item, c.on ? "media_player.turn_on" : "media_player.turn_off");
      if (c.kind == Command::play) this->ask_(item, c.on ? "media_player.media_play" : "media_player.media_pause");
      if (c.kind == Command::skip) this->ask_(item, c.value > 0 ? "media_player.media_next_track" : "media_player.media_previous_track");
      if (c.kind == Command::level) {
        char volume[8];
        snprintf(volume, sizeof(volume), "%.2f", c.value / 100);
        this->ask_(item, "media_player.volume_set", {{"volume_level", volume}});
      }
      continue;
    }
    switch (c.kind) {
      case Command::power: this->ask_(item, c.on ? "light.turn_on" : "light.turn_off"); break;
      case Command::level: this->ask_(item, "light.turn_on", {{"brightness", number(std::max(1.f, c.value * 2.55f))}}); break;
      case Command::warm: this->ask_(item, "light.turn_on", {{"color_temp_kelvin", number(c.value)}}); break;
      case Command::color: this->ask_(item, "light.turn_on", {{"hs_color", "{{ [" + number(c.value) + ", 100] }}"}}, true); break;
      default: break;
    }
  }
}

void HaveloDial::save(const dial::Settings &settings) {
  this->settings_.save(&settings);
  global_preferences->sync();
}

void HaveloDial::restart() {
#ifdef USE_HOST
  this->online_ = false;
  this->back_at_ = millis() + 2000;
#else
  App.safe_reboot();
#endif
}

#ifdef USE_HOST
void HaveloDial::restore_(const std::string &what) {
  // each is about the first device of its kind
  const auto type = what == "position" || what == "stop" ? dial::Type::shade : what == "speed" ? dial::Type::fan : what == "volume" ? dial::Type::speaker : dial::Type::light;
  int i = 0;
  while (i < (int) this->items_.size() && this->items_[i].now.type != type) i++;
  if (i == (int) this->items_.size()) return;
  auto &was = this->before_[i];
  auto list = [&](const char *key) { const std::string v = was[key]; return v.size() > 2 ? "{{ [" + v.substr(1, v.size() - 2) + "] }}" : std::string(); };
  auto known = [&](const char *key) { return !was[key].empty() && was[key] != "None"; };
  const std::string mode = was["color_mode"];
  if (what == "color" && mode == "color_temp") this->ask_(i, "light.turn_on", {{"color_temp_kelvin", was["color_temp_kelvin"]}});
  else if (what == "color" && mode == "xy" && known("xy_color")) this->ask_(i, "light.turn_on", {{"xy_color", list("xy_color")}}, true);
  else if (what == "color" && is_color(mode) && known("hs_color")) this->ask_(i, "light.turn_on", {{"hs_color", list("hs_color")}}, true);
  if (what == "level" && known("brightness")) this->ask_(i, "light.turn_on", {{"brightness", was["brightness"]}});
  if (what == "off") this->ask_(i, "light.turn_off");
  if (what == "position" && known("current_position")) this->ask_(i, "cover.set_cover_position", {{"position", was["current_position"]}});
  if (what == "stop") this->ask_(i, "cover.stop_cover");
  if (what == "volume" && known("volume_level")) this->ask_(i, "media_player.volume_set", {{"volume_level", was["volume_level"]}});
  if (what == "speed" && was["state"] == "off") this->ask_(i, "fan.turn_off");
  if (what == "speed" && was["state"] == "on" && known("percentage")) this->ask_(i, "fan.set_percentage", {{"percentage", was["percentage"]}});
}
#endif

void HaveloDial::loop() {
  const bool connected = api::global_api_server->is_connected_with_state_subscription() && (this->back_at_ == 0 || (int32_t) (millis() - this->back_at_) >= 0);
  if (this->whole_home_) this->follow_home_(millis(), connected);
  const uint32_t now = millis();  // read after asking, or a new question would look 49 days old
  // Wait until everything has a value, but not for things that never answer.
  const bool settled = !this->whole_home_ || (this->shown_at_ != 0 && !this->order_.empty() && (now - this->shown_at_ > kFirstStates || std::all_of(this->order_.begin(), this->order_.end(), [this](int i) { return this->items_[i].heard && !this->items_[i].changed; })));
  const bool online = connected && (this->online_ || settled);
  for (size_t i = 0; i < this->items_.size(); i++) {
    Item &l = this->items_[i];
    if (!l.changed || now - l.changed_at < kTogether) continue;
    l.changed = false;
    this->seen_ = true;
    if (l.now.type == dial::Type::shade && !l.now.levels) l.now.pos = l.now.level = l.closed ? 0 : 100;
    if (l.shown >= 0) this->dial_.update(l.shown, l.now);
  }
  if (online != this->online_ && (!online || this->seen_ || this->whole_home_)) {
    this->online_ = online;
    this->back_at_ = 0;
    ESP_LOGI(TAG, online ? "Home Assistant is connected" : "Home Assistant is gone");
    if (!online) { this->seen_ = this->answered_ = false; this->asked_.clear(); }
    this->was_online_ |= online;
    this->hint_.clear();
    this->dial_.connected(online, this->waiting_(connected));
  }
#ifdef USE_OTA_STATE_LISTENER
  if (this->update_failed_at_ != 0 && now - this->update_failed_at_ > 4000) {
    this->update_failed_at_ = 0;
    if (this->online_) this->dial_.connected(true);
  }
#endif
  if (!connected) this->hint_.clear();
  else if (this->whole_home_ && !this->online_ && this->shown_at_ != 0 && this->order_.empty()) this->hint_ = "No devices yet\nAdd some to a room";
  while (!this->asked_.empty() && now - this->asked_.front().at > kAnswer) {
    const int item = this->asked_.front().item;
    if (item == kList) { this->asking_ = false; this->ask_at_ = now + (this->answered_ ? 15000 : 60000); }  // just after connecting, one can get lost
    this->asked_.erase(this->asked_.begin());
    // Once it has answered, the permission is there and something else is slow.
    if (this->answered_) ESP_LOGW(TAG, "Home Assistant didn't answer in time: %s", item == kList ? "list of devices" : item == kScene ? "scene" : this->items_[item].entity);
    else if (!this->online_) this->hint_ = "Allow actions\nin Home Assistant";
    if (!this->answered_) ESP_LOGW(TAG, "Home Assistant didn't answer. Is \"Allow the device to perform Home Assistant actions\" turned on?");
  }

  if (!this->online_)
    if (const std::string say = this->hint_.empty() ? this->waiting_(connected) : this->hint_; say != this->dial_.message()) this->dial_.connected(false, say);

#ifdef USE_HOST
  if (this->is_failed()) return;
  const std::time_t time = std::time(nullptr);
  const std::tm *local = std::localtime(&time);
  this->dial_.setClock(local->tm_hour, local->tm_min);
  if (!this->window_->input(this->dial_)) { App.run_safe_shutdown_hooks(); exit(0); }
  if (this->online_ || !this->steps_wait_) {
    const std::string said = this->steps_.play(now, this->dial_);
    if (said == "end") { App.run_safe_shutdown_hooks(); exit(0); }
    if (said == "remember") { this->before_ = this->raw_; for (auto &[i, all] : this->before_) for (auto &[k, v] : all) ESP_LOGI(TAG, "remembered %s %s: %s", this->items_[i].entity, k.c_str(), v.c_str()); }
    else if (said == "stop") this->restore_("stop");
    else if (said.rfind("restore ", 0) == 0) this->restore_(said.substr(8));
    else if (said == "home") for (size_t from = 0, to; from < this->shown_home_.size(); from = to + 1) { to = this->shown_home_.find('\n', from); ESP_LOGI(TAG, "home: %s", this->shown_home_.substr(from, to - from).c_str()); }
    else if (said.rfind("picture ", 0) == 0) this->window_->save(said.substr(8));
    else if (!said.empty()) ESP_LOGI(TAG, "state: %s", said.c_str());
  }
  const bool changed = this->dial_.tick(now) || this->first_;
  this->first_ = false;
  if (changed) this->screen_.draw(this->dial_);
  this->window_->show(this->dial_, changed ? &this->screen_ : nullptr);
  this->window_->present();
#else
  if (this->is_failed()) return;
#ifdef USE_TIME
  if (this->time_ != nullptr) if (const ESPTime t = this->time_->now(); t.is_valid()) this->dial_.setClock(t.hour, t.minute);
#endif
#ifdef HAVELO_MEASURE
  if (now > 15000) this->measure_();
#endif
  this->panel_.input(this->dial_, now);
  // One step for each picture, so motion is as smooth as the drawing allows.
  if (this->panel_.ready() || now - this->ticked_at_ > 30) {
    this->ticked_at_ = now;
    if (this->dial_.tick(now)) {
      this->changed_ = true;
      if (this->dial_.screen() != dial::Dial::Screen::idle) this->moved_at_ = now;  // the weather needs no hurry
    }
  }
  this->panel_.light(this->dial_.glow(), this->dial_.backlight(), now);
  if (this->changed_ && this->panel_.ready()) {
    this->changed_ = false;
    this->dial_.draw(this->panel_.canvas());
    this->panel_.show();
  }
  if (now - this->moved_at_ < 250 || this->panel_.touched()) this->fast_.start(); else this->fast_.stop();
  this->tell_speed_();
#endif
}

#ifdef USE_OTA_STATE_LISTENER
// An update holds up everything else, so this draws by itself.
void HaveloDial::on_ota_global_state(ota::OTAState state, float progress, uint8_t error, ota::OTAComponent *component) {
  if (state == ota::OTA_STARTED || state == ota::OTA_IN_PROGRESS) this->dial_.progress("Updating", progress);
  else if (state == ota::OTA_COMPLETED) this->dial_.connected(false, "Restarting");
  else {
    this->dial_.connected(false, "Update failed");
    this->update_failed_at_ = std::max<uint32_t>(millis(), 1);
  }
  if (this->is_failed()) return;
  for (int i = 0; i < 20 && !this->panel_.ready(); i++) delay(5);
  this->dial_.tick(millis());
  this->panel_.light(this->dial_.glow(), this->dial_.backlight(), millis());
  this->dial_.draw(this->panel_.canvas());
  this->panel_.show();
#ifdef HAVELO_TEST
  ESP_LOGI(TAG, "update: %s %.0f", this->dial_.message().c_str(), progress);
  if (state == ota::OTA_IN_PROGRESS && progress > 40 && !this->told_update_) {
    this->told_update_ = true;
    while (!this->panel_.ready()) delay(5);
    this->tell_picture_();
  }
#endif
}
#endif

#ifdef USE_ESP32
void HaveloDial::tell_speed_() {
#if ESPHOME_LOG_LEVEL >= ESPHOME_LOG_LEVEL_DEBUG
  const uint32_t now = millis();
  if (now - this->told_speed_at_ < 10000) return;
  this->told_speed_at_ = now;
  const auto s = this->panel_.speed();
  if (s.pictures < 5) return;
  ESP_LOGD(TAG, "Drew %u pictures, %.1f ms each and %.1f ms at worst, %.1f of %d strips. Free memory: %u KB fast, %u KB slow, %u B stack", (unsigned) s.pictures, s.total_us / 1000.f / s.pictures,
           s.worst_us / 1000.f, (float) s.strips / s.pictures, dial::kBands, (unsigned) (heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024), (unsigned) (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024), (unsigned) uxTaskGetStackHighWaterMark(nullptr));
#endif
}

#ifdef HAVELO_TEST
void HaveloDial::tell_picture_() {
  static const char *const digits = "0123456789abcdef";
  for (int y = 0; y < dial::kWide; y++) {
    std::string line = "picture " + std::to_string(y) + " ";
    for (int i = 0; i < dial::kWide * 4; i++) line += digits[this->panel_.picture()[y * dial::kWide + i / 4] >> (12 - 4 * (i % 4)) & 15];
    puts(line.c_str());  // too long for the log
  }
  ESP_LOGI(TAG, "picture: done");
}

void HaveloDial::on_test_(std::string what) {
  this->moved_at_ = millis();
  if (what == "home") {
    for (size_t from = 0, to; from < this->shown_home_.size(); from = to + 1) { to = this->shown_home_.find('\n', from); ESP_LOGI(TAG, "home: %s", this->shown_home_.substr(from, to - from).c_str()); }
  } else if (what == "picture") {
    this->tell_picture_();
  } else if (what == "sample") {  // a home without Home Assistant
    dial::Home home = dial::arrange(dial::readRows("light.a\tFloor lamp\tLiving room\nlight.b\tCeiling light\tLiving room\ncover.c\tFront shades\tLiving room\nlight.d\tPendants\tKitchen\nfan.e\tCeiling fan\tBedroom\nlight.f\tDesk lamp\tOffice\nclimate.g\tThermostat\tUpstairs"));
    for (auto &d : home.devices) { d.level = 70; d.hasWarm = d.type == dial::Type::light; }
    this->dial_.setHome(std::move(home));
    this->dial_.connected(true);
  } else if (what == "speed") {  // the whole picture, ten times, on this core
    static dial::Canvas canvas;
    static dial::Brush brush;
    std::vector<uint16_t> strip(dial::kWide * dial::kTall);
    int64_t collect = 0, render = 0;
    for (int n = 0; n < 10; n++) {
      const int64_t a = esp_timer_get_time();
      this->dial_.draw(canvas); canvas.redrawAll(); canvas.finish();
      const int64_t b = esp_timer_get_time();
      for (int i = 0; i < dial::kBands; i++) { canvas.paint(i, brush); dial::Canvas::convert(brush, strip.data()); }
      collect += b - a; render += esp_timer_get_time() - b;
    }
    ESP_LOGI(TAG, "speed: %.1f ms to collect, %.1f ms to draw, %u shapes, %u points", collect / 10000.f, render / 10000.f, (unsigned) canvas.shapes(), (unsigned) canvas.points());
  } else if (what.rfind("progress ", 0) == 0) this->dial_.progress("Updating", std::atof(what.c_str() + 9));
  else if (const std::string said = dial::step(what, this->dial_); !said.empty()) ESP_LOGI(TAG, "state: %s", said.c_str());
}
#endif
#endif

std::string HaveloDial::waiting_(bool connected) const {
#ifdef USE_WIFI
  const auto *wifi = wifi::global_wifi_component;
  if (!wifi->has_sta()) return "Set up Wi-Fi\nJoin \u201CHavelo dial\u201D";
  if (!wifi->is_connected()) return wifi->is_ap_active() ? "No Wi-Fi\nJoin \u201CHavelo dial\u201D" : "Connecting\nto Wi-Fi";
#endif
#if defined(USE_ESP32) && defined(USE_API_NOISE)
  // Home Assistant gives the dial a key when someone adds it.
  if (!connected && !api::global_api_server->get_noise_ctx().has_psk()) return "Add this dial\nin Home Assistant";
#endif
  return this->was_online_ ? "Reconnecting" : "Connecting";
}

}  // namespace esphome::havelo_dial
