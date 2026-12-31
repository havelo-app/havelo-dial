// How the dial behaves: gestures in, commands out, and one picture per frame.
//
// A change shows at once and is then checked. Each changed value is held for a moment, since the home
// still reports earlier ones, and then until it reports the same value. If the home stays silent for a few seconds the dial goes back to the truth and says so.
#pragma once
#include "view.h"

namespace dial {

struct Spring {
  float x = 0, v = 0, to = 0, damping = .6f, stiffness = 800;
  void jump(float value) { x = to = value; v = 0; }
  bool step(float dt, float close);  // true while it still moves
};

class Dial {
 public:
  enum class Screen : uint8_t { device, idle, wait, rooms, here, settings, timer, look, color, bright, glow, rest, wake, clock, night, link };

  explicit Dial(Backend& backend) : backend_(backend) {}

  // from the home
  void setHome(Home home);
  void showFavorite(int page);  // someone just put it there, so show it, unless the dial rests or is open somewhere else
  void update(int device, const Device& now);
  void accepted(int device);  // the home did the last change, though it may not report it back
  const std::string& message() const { return message_; }  // while there is nothing to show
  bool untouched(uint32_t ms) const { return now_ - lastInput_ > ms; }
  bool inUse() const { return used_; }  // from the first touch until it rests
  void refused(int device);  // the home answered that it can't do the last change
  void connected(bool yes, const std::string& message = "Reconnecting");
  void progress(const std::string& title, float percent);  // instead of a wait message
  void setClock(int hour, int minute);
  void setWeather(const Weather&);
  void setDark(bool dark) { dark_ = dark; }  // the sun is down
  const Weather& weather() const { return weather_; }
  const std::string& time() const { return time_; }
  void setSettings(const Settings& s) { set_ = s; dirty_ = true; }
  void setColors(const Colors&);  // the app's, for the choice "Havelo"
  const Theme& shownTheme() const { return shown_; }
  void setLights(bool has) { lights_ = has; dirty_ = true; }  // without them there is no glow, and the screen itself flashes for the timer

  // from the knob and the screen, in display pixels
  void turn(int clicks, bool single = false);
  void knobDown();
  void knobUp();
  void touchDown(float x, float y);
  void touchMove(float x, float y);
  void touchUp();

  // what those gestures mean
  void press();
  void hold();
  void swipe(int direction);
  void tapTop();
  void tapLow(float x = -1);  // the icon near x, or without x the next one

  bool tick(uint32_t ms);   // call every frame, returns true when there is something new to draw
  void draw(Canvas&);
  Glow glow() const;        // the built-in lights
  const char* timer() const;  // Off, Running, Paused or Done, as Home Assistant shows it
  std::string timeLeft() const;
  int backlight() const;

  // The settings as Home Assistant shows them, by name.
  static std::vector<std::string> options(Screen setting);
  int choice(Screen setting) const;
  void choose(Screen setting, int option);

  Screen screen() const { return screen_; }
  const Home& home() const { return home_; }
  const Settings& settings() const { return set_; }
  const Device& current();  // the device or whole-room page on screen
  const Device& reported(int device) const { return real_[device]; }
  Control::Id control();
  float value();
  bool failed();
  int room() const { return room_; }
  int page() const { return page_; }
  int row() const { return row_; }
  int pick() const { return pick_; }
  bool started() const { return started_; }
  float knobAngle() const { return turn_.x; }
  const std::vector<Row>& rows() { refresh(); return rows_; }
  void sleep();

 private:
  enum Field : uint16_t { fOn = 1, fLevel = 2, fWarm = 4, fColor = 8, fTilt = 16, fMode = 32, fTarget = 64, fRange = 128, fPlay = 256, fStop = 512, fSkip = 1024 };
  struct Held {
    uint16_t fields = 0, met = 0;  // met: the home has reported that value
    bool sent = false, heard = false, moved = false, failed = false, accepted = false, settled = false;
    uint32_t at = 0;
  };

  Backend& backend_;
  Home home_;                // what is shown
  std::vector<Device> real_; // what the home last reported
  std::vector<Device> told_; // the same, without the colors kept below
  std::vector<char> kept_;   // the home accepted a color but still reports the old one
  std::vector<char> nearest_; // this fan says 17% for the second of 12 speeds, and not 16%
  std::vector<Held> held_;
  std::vector<Command> out_; // waiting to be sent
  uint32_t due_ = 0, sentAt_ = 0, now_ = 0, lastTick_ = 0;
  bool ticked_ = false;

  Settings set_;
  Colors colors_;                 // the app's
  bool hasColors_ = false;
  Theme from_ = kStandard, to_ = kStandard, shown_ = kStandard;
  float flow_ = 4, flowing_ = 0;  // how long the logo's colors have moved, and how fast they do
  float recolored_ = 1;           // how far it is from one to the next
  Screen screen_ = Screen::device;
  int room_ = 0, page_ = 0, control_ = 0, row_ = 0, pick_ = -1;
  std::string left_;  // what was on in Favorites when they went away, until someone uses the dial
  bool started_ = false, dirty_ = true, redraw_ = true;
  std::string message_, time_ = "12:00";
  float progress_ = -1;
  Weather weather_;
  uint32_t movedAt_ = 0, skyAt_ = 0;  // when the weather last moved, and when it came
  bool used_ = false, dark_ = false, lights_ = true;
  float light_ = -1;           // the screen's brightness on its way to its target
  int hour_ = 0, minute_ = 0;
  Device cur_;
  std::vector<Row> rows_;
  std::vector<Mode> modes_;

  // The timer runs in the dial itself, so it goes on without Home Assistant.
  struct { enum State : uint8_t { off, running, paused, done } state = off; int minutes = 10; uint32_t total = 0, left = 0, at = 0; } timer_;
  bool lost_ = false, onTimer_ = false;  // the home is gone, and the dial rested on the timer
  uint32_t doneAt_ = 0;
  std::string leftSeen_;
  float leftDrawn_ = 0;

  Spring skip_{0, 0, 0, 1, 90};
  Spring value_{0, 0, 0, .6f, 800}, turn_{0, 0, 0, .6f, 800}, slide_{0, 0, 0, .8f, 380}, pop_{1, 0, 1, .6f, 800}, open_{1, 0, 1, .8f, 380}, pos_{0, 0, 0, 1, 60};
  int knob_ = 0, direction_ = 0;
  float pace_ = 300;
  uint32_t lastClick_ = 0, lastInput_ = 0, armedAt_ = 0, startedAt_ = 0, arrivedAt_ = 0;
  bool clicked_ = false, onlyWoke_ = false, arrived_ = false, tapped_ = false, pushed_ = false;
  uint32_t tappedAt_ = 0, pushedAt_ = 0;
  int arrivedShade_ = -1;

  struct { bool down = false, used = false, tapped = false; uint32_t at = 0; } push_;
  struct { bool down = false, used = false, woke = false, dragging = false; uint32_t at = 0; float x0 = 0, y0 = 0, x = 0, y = 0; int rows = 0; } touch_;

  // reading
  const Room* here() const { return room_ < (int)home_.rooms.size() ? &home_.rooms[room_] : nullptr; }
  bool iconRow();
  bool counting() const { return timer_.state == timer_.running || timer_.state == timer_.paused; }
  float flash() const;
  bool ringing() const { return timer_.state == timer_.done; }
  bool resting() const { return screen_ == Screen::idle || ringing(); }  // the next touch only wakes it
  float timerValue() const;
  Device timerFace() const;
  void turnTimer(int clicks, int fast);
  void runTimer(uint32_t ms);
  void skip(int direction);
  int pages() const { return here() ? (int)here()->pages.size() : 0; }
  Device resolve(const Page&) const;
  std::vector<int> members() const;
  std::vector<int> members(const Page&) const;
  bool isList() const { return screen_ == Screen::rooms || screen_ == Screen::here || screen_ == Screen::settings; }
  bool isSetting() const { return screen_ >= Screen::look; }
  bool isPicker() const { return isSetting() && screen_ != Screen::look && screen_ != Screen::bright && screen_ != Screen::link; }
  bool rolls() { return isList() || isPicker() || (screen_ == Screen::device && (control() == Control::mode || control() == Control::scene)); }
  int choices(Screen) const;
  Theme theme(int option) const;
  bool offersHavelo() const { return hasColors_ || set_.color == kHavelo; }
  int colorAt(int row) const;
  int rowOfChoice(Screen) const;
  int modeRow() const;
  void refresh();
  void buildRows();

  // moving around
  void show(Screen, int row = 0, int pick = -1);
  void openPage(int page);
  void arrive(int page, int direction);
  void wakeUp();
  void stir() { lastInput_ = now_; used_ = true; left_.clear(); }
  void nudge(int direction) { slide_.v = direction * 520; }
  void settleValue() { refresh(); value_.jump(value()); pos_.jump(cur_.pos); }
  void openModes();
  int speed(int clicks, bool single);
  void turnDevice(int clicks, int fast);

  // changing things
  void hold(int device, uint16_t fields);
  void change(const std::vector<Command>&, uint32_t settle);  // 0: keep sending while turning, else once you stop
  void flush();
  void sendNow(std::vector<Command>);
  void merge(int device);
  void expire();
};

}  // namespace dial
