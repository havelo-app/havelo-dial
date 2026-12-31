// Connects the dial to Home Assistant through ESPHome.
#pragma once
#include <algorithm>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include "esphome/components/api/api_server.h"
#include "esphome/components/api/custom_api_device.h"
#include "esphome/core/component.h"
#include "esphome/core/helpers.h"
#include "esphome/core/preferences.h"
#include "arrange.h"
#include "dial.h"
#ifdef USE_API_USER_DEFINED_ACTION_RESPONSES_JSON
#include "esphome/components/json/json_util.h"
#endif
#ifdef USE_TIME
#include "esphome/components/time/real_time_clock.h"
#endif
#ifdef USE_ESP32
#include "crowpanel_128.h"
#include "crowpanel_210.h"
#ifdef USE_OTA_STATE_LISTENER
#include "esphome/components/ota/ota_backend.h"
#endif
#ifdef HAVELO_TEST
#include "steps.h"
#endif
#endif
#ifdef USE_HOST
#include "../sim/steps.h"
#include "window.h"
#endif

namespace esphome::havelo_dial {

class HaveloDial final : public Component, public dial::Backend, public api::CustomAPIDevice
#ifdef USE_OTA_STATE_LISTENER
    , public ota::OTAGlobalStateListener
#endif
{
 public:
  void add_light(const char *entity, const char *name, const char *room) { this->add_(dial::Type::light, entity, name, room); }
  void add_shade(const char *entity, const char *name, const char *room) { this->add_(dial::Type::shade, entity, name, room); }
  void add_thermostat(const char *entity, const char *name, const char *room) { this->add_(dial::Type::climate, entity, name, room); }
  void add_scene(const char *entity, const char *name, const char *room);
  void set_weather(const char *entity) { this->weather_ = entity; }
  void add_fan(const char *entity, const char *name, const char *room) { this->add_(dial::Type::fan, entity, name, room); }
  void add_speaker(const char *entity, const char *name, const char *room) { this->add_(dial::Type::speaker, entity, name, room); }
#ifdef USE_TIME
  void set_time(time::RealTimeClock *time) { this->time_ = time; }
#endif
  // The dial's settings, for its page in Home Assistant.
  using Setting = dial::Dial::Screen;
  std::string option(Setting s) const { return dial::Dial::options(s)[this->dial_.choice(s)]; }
  int percent(Setting s) const { return this->dial_.choice(s); }
  bool in_use() const { return this->dial_.inUse(); }
  const char *timer() const { return this->dial_.timer(); }
  void choose(Setting s, int option) { this->dial_.choose(s, option); }
  void choose(Setting s, const std::string &name) {
    const auto all = dial::Dial::options(s);
    this->dial_.choose(s, std::find(all.begin(), all.end(), name) - all.begin());
  }

  // This dial's own favorites, for its actions in Home Assistant. Without them the "Dial favorite" labels decide.
  bool set_favorites(const std::vector<std::string> &devices, bool all_rooms);  // false: problem() says why
  bool use_labels();
  const std::string &problem() const { return this->problem_; }
  std::optional<float> favorites() const;  // how many there are, once that is known
#ifdef USE_API_USER_DEFINED_ACTION_RESPONSES_JSON
  void tell_favorites(JsonObject root) const;
#endif

  // The colors of the Havelo app and whose they are, for the choice "Havelo". The app sends them.
  bool set_colors(const std::string &color, const std::string &on_color, const std::string &container, const std::string &person);
#ifdef USE_API_USER_DEFINED_ACTION_RESPONSES_JSON
  void tell_colors(JsonObject root) const;
#endif

  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::LATE; }

  void send(const std::vector<dial::Command> &together) override;
  void save(const dial::Settings &settings) override;
  void restart() override;
#ifdef USE_OTA_STATE_LISTENER
  void on_ota_global_state(ota::OTAState state, float progress, uint8_t error, ota::OTAComponent *component) override;
#endif

 protected:
  struct Item {
    const char *entity;
    dial::Device now;       // the last thing Home Assistant said
    int shown = -1;         // its place on the dial, if it has one
    bool heard = false;     // Home Assistant said something about it
    bool changed = false, closed = false, known = false;
    uint32_t changed_at = 0;
    const char *both = "heat_cool";  // what this thermostat calls heating and cooling
  };
  struct Asked { uint32_t id, at; int item; };
  static constexpr int kScene = -1, kList = -2;  // questions that aren't about one device

  int add_(dial::Type type, const char *entity, const char *name, const char *room);
  void follow_item_(int i);
  void follow_(int light, const char *attribute, void (*read)(Item &, const std::string &));
  void follow_light_(int i);
  void follow_shade_(int i);
  void follow_fan_(int i);
  void follow_speaker_(int i);
  void follow_thermostat_(int i);
  void follow_weather_(const std::string &entity);
  void tell_weather_();
  void load_settings_();
  void load_colors_();
  using Data = std::vector<std::pair<const char *, std::string>>;
  void ask_(int item, const char *action, const Data &data = {}, bool as_template = false, const char *entity = nullptr);

  // The home, when no devices are listed in the configuration: ask Home Assistant for all of them.
  void ask_home_();
  void on_home_(std::string part);
  bool arrange_home_(uint32_t quiet);
  void show_home_(dial::Home home);
  void follow_home_(uint32_t now, bool connected);
  bool whole_home_ = false, asking_ = false;
  std::string list_, home_text_, shown_home_;  // what is still arriving, the last complete list, and what became of it
  size_t list_size_ = 0;
  uint32_t ask_at_ = 0, shown_at_ = 0;
  uint32_t ask_again_ = 120000, rest_ = 20000;  // how often to look for changes, and how long to leave a dial in use alone
  size_t told_ = 0;               // how many of the things to follow Home Assistant knows about
  dial::Home home_;

  bool change_favorites_(dial::Picks picks, bool own);
  void save_favorites_();
  void load_favorites_();
  std::vector<std::string> favorite_list_() const;
  static constexpr size_t kPieceSize = 240, kPieces = dial::kMostLetters / kPieceSize + 1;
  bool own_ = false, new_picks_ = false;
  uint32_t picked_at_ = 0;
  dial::Picks picks_;
  std::string newest_, problem_;
  std::vector<ESPPreferenceObject> saved_favorites_;  // first how long the list is, then its pieces

  dial::Dial dial_{*this};
  std::vector<Item> items_;
  std::vector<int> order_;        // which item each device on the dial is
  struct Scene { const char *entity, *name, *room; };
  std::vector<Scene> scenes_;
  std::set<std::string> scene_ids_;  // of every scene so far, for scenes_
  std::vector<Asked> asked_;
  struct Source { const char *entity; dial::Weather now = {}; bool gone = false; };
  std::vector<Source> skies_;     // every weather it has followed
  const char *weather_ = nullptr;  // the one in the configuration
  int sky_ = -1;
  bool dark_ = false;
  ESPPreferenceObject settings_, saved_colors_;
  struct AppColors { dial::Colors now; char person[44]; } colors_{};  // saved as it is, so without gaps
  bool has_colors_ = false;
  uint32_t next_id_ = 1, back_at_ = 0;
  bool online_ = false, seen_ = false, answered_ = false, was_online_ = false;
  std::string waiting_(bool connected) const;  // what to show while there is no home
  std::string hint_;                           // something for people to do in Home Assistant
#ifdef USE_TIME
  time::RealTimeClock *time_ = nullptr;
#endif
#ifdef USE_ESP32
#if defined(HAVELO_TEST)
  Panel panel_;
#elif defined(HAVELO_DIAL_210)
  CrowPanel210 panel_;
#else
  CrowPanel128 panel_;
#endif
  HighFrequencyLoopRequester fast_;
  bool changed_ = true;
  uint32_t ticked_at_ = 0, moved_at_ = 0, told_speed_at_ = 0;
  void tell_speed_();
#ifdef HAVELO_MEASURE
  void measure_();
  bool measured_ = false;
#endif
#ifdef USE_OTA_STATE_LISTENER
  uint32_t update_failed_at_ = 0;
#endif
#ifdef HAVELO_TEST
  void on_test_(std::string what);  // a virtual chip has no knob
  void tell_picture_();
  bool told_update_ = false;
#endif
#endif
#ifdef USE_HOST
  std::unique_ptr<window::Window> window_;
  Screen screen_;
  LiveSteps steps_;
  // for tests on real devices: how it was, and putting it back
  std::map<int, std::map<std::string, std::string>> raw_, before_;
  void restore_(const std::string &what);
  bool first_ = true, steps_wait_ = true;
#endif
};

}  // namespace esphome::havelo_dial
