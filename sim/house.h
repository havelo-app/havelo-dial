// A pretend house. It answers like Home Assistant does: a little later, and with shades that take time.
#pragma once
#include <functional>
#include <set>
#include <string>
#include "../core/dial.h"

struct SceneChange { int device; dial::Device to; bool power, level, warm; };
struct HomeFile { dial::Home home; std::vector<std::vector<SceneChange>> scenes; };
HomeFile loadHome(const std::string& path);
HomeFile readHome(const std::string& text);

class House : public dial::Backend {
 public:
  explicit House(HomeFile file) : devices(file.home.devices), scenes_(std::move(file.scenes)) {}
  void connect(dial::Dial& d) { dial_ = &d; }
  void tick(uint32_t now);
  void send(const std::vector<dial::Command>& together) override;
  void restart() override { restartAt_ = now_ + 1; }
  void save(const dial::Settings&) override { saves++; }
  void lose();                  // Wi-Fi goes away
  void find();                  // and comes back
  void change(int device, const std::function<void(dial::Device&)>& by);  // someone else uses a switch

  std::vector<dial::Device> devices;
  std::set<int> silent;         // devices that never answer
  bool nearest = false;        // fans say 17% for the second of 12 speeds. Most say 16%
  uint32_t delay = 120;
  uint32_t echo = 0;            // a device that reports each change again, this much later, even if it's old by then
  bool livePosition = true;     // false: a shade only reports where it is once it stops
  int saves = 0;
  std::vector<dial::Command> log;

 private:
  struct Later { uint32_t at; std::vector<dial::Command> what; };
  struct Echo { uint32_t at; int device; dial::Device was; };
  std::vector<Echo> echoes_;
  struct Travel { int device; float to; uint32_t reported; };
  dial::Dial* dial_ = nullptr;
  std::vector<std::vector<SceneChange>> scenes_;
  std::vector<Later> later_;
  std::vector<Travel> travels_;
  uint32_t now_ = 0, last_ = 0, restartAt_ = 0;
  int restartStep_ = 0;
  bool online_ = true;
  void apply(const dial::Command&);
  void travel(int device, float to);
  void tell(int device) { if (dial_ && online_) dial_->update(device, devices[device]); }
};
