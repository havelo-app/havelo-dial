// dial-test home.json ...            checks every page of these homes, then the hard cases
// dial-test --mash seconds [--seed n] home.json presses everything at random
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <map>
#include <memory>
#include <random>
#include <set>
#include "../sim/runner.h"
#include "arrange.h"
#include "weather.h"
using namespace dial;
using S = Dial::Screen;

static long checks = 0, bad = 0;
static std::map<std::string, std::vector<std::string>> failures;
static void ok(const std::string& what, bool yes, const std::string& where = "") { checks++; if (!yes) { bad++; failures[what].push_back(where); } }

struct Test : Runner {
  using Runner::Runner;
  std::string tag;
  std::vector<Canvas::Placed> texts;
  std::string at() { const Home& h = dial.home(); return tag + " " + (h.rooms.empty() ? "" : h.rooms[dial.room()].name) + " › " + dial.current().name; }
  void click(int n = 1) { dial.turn(n > 0 ? 1 : -1, true); wait(300); }
  void look(int n) { Settings s = dial.settings(); s.look = n; s.rest = 4; dial.setSettings(s); }
  static std::string tell(const Device& d, const char* who) { return std::string(who) + "(level " + std::to_string(d.level) + " pos " + std::to_string(d.pos) + " moving " + std::to_string(d.moving) + " on " + std::to_string(d.on) + ")"; }
  bool same(const Device& a, const Device& b) {
    return a.on == b.on && std::fabs(a.level - b.level) < 1.01f && std::fabs(a.warm - b.warm) < 1 && std::fabs(a.color - b.color) < 1 && std::fabs(a.rich - b.rich) < 1 && std::fabs(a.tilt - b.tilt) < 1 && a.moving == b.moving &&
           std::fabs(a.temp - b.temp) < .01f && std::fabs(a.low - b.low) < .01f && std::fabs(a.high - b.high) < .01f && a.mode == b.mode && a.playing == b.playing;
  }
  // What the dial shows is what the house really does.
  void honest(const std::string& when) {
    for (size_t i = 0; i < house.devices.size(); i++) ok("the dial shows the truth " + when, house.devices[i].offline || same(house.devices[i], dial.home().devices[i]), at() + " / " + house.devices[i].name + tell(house.devices[i], " house") + tell(dial.home().devices[i], " dial") + tell(dial.reported(i), " reported"));
  }
  void layout() {
    texts.clear(); screen.canvas.placed = &texts; dial.draw(screen.canvas); screen.canvas.placed = nullptr; screen.canvas.finish();
    const bool ring = dial.settings().look == 0 && dial.screen() == S::device && dial.control() != Control::mode && dial.control() != Control::scene;
    for (auto& t : texts) {
      if (t.clip >= 0 && t.size <= 17 && dial.settings().look == 1 && dial.current().on && !dial.current().offline) ok("the fill never cuts through small letters", t.clip <= t.y - t.size * .72f + 1 || t.clip >= t.y - .5f, at() + ": \"" + t.text + "\" at " + std::to_string((int)t.y) + ", edge " + std::to_string((int)t.clip));
      const float r = ring ? 92 : 118, far = std::max(std::fabs(t.y - t.size * .71f - 120), std::fabs(t.y - 120)), half = std::sqrt(std::max(0.f, r * r - far * far));
      if (dial.screen() != S::device && std::fabs(t.y - t.size * .36f - 120) > 70) continue;
      ok(ring ? "text is clear of the ring" : "text is inside the circle", t.x0 >= 120 - half - (ring ? 0 : 3) && t.x1 <= 120 + half + (ring ? 0 : 3), at() + ": \"" + t.text + "\" " + std::to_string((int)t.x0) + " to " + std::to_string((int)t.x1) + " of " + std::to_string((int)(120 - half)) + " to " + std::to_string((int)(120 + half)));
      ok("no broken numbers", t.text.find("nan") == std::string::npos && t.text.find("inf") == std::string::npos, at());
    }
  }
  void open(int room, int page) {
    while (dial.screen() != S::rooms) { dial.hold(); wait(60); }
    while (dial.row() != room) dial.turn(dial.row() < room ? 1 : -1, true);
    dial.press(); wait(60);
    dial.tapTop(); wait(60);
    if (dial.screen() != S::here) return;
    while (dial.row() != page) dial.turn(dial.row() < page ? 1 : -1, true);
    dial.press(); wait(450);
  }
};

static HomeFile one(std::vector<Device> devices, bool groups = false) {
  HomeFile f;
  f.home.rooms.push_back({"Study", false, {}, {}, 0});
  if (groups) { f.home.rooms[0].pages.push_back({Page::lights, 0}); f.home.rooms[0].pages.push_back({Page::shades, 0}); }
  for (auto& d : devices) { d.id = d.name; d.room = "Study"; f.home.rooms[0].pages.push_back({Page::device, (int)f.home.devices.size()}); f.home.devices.push_back(d); }
  return f;
}
static Device make(Type t, const std::string& name) {
  Device d;
  d.type = t; d.name = name;
  if (t == Type::shade) d.level = d.pos = 40;
  if (t == Type::light) { d.level = 50; d.hasWarm = d.hasColor = true; }
  if (t == Type::fan) { d.step = 100 / 3.f; d.level = 33; }
  if (t == Type::speaker) { d.level = 30; d.playing = true; d.title = "Song"; d.next = d.previous = true; }
  if (t == Type::climate) { d.temp = 70; d.now = 67; }
  return d;
}
static long count(const House& h, Command::Kind k) { return std::count_if(h.log.begin(), h.log.end(), [&](const Command& c) { return c.kind == k; }); }

static void everyPage(const std::string& path) {
  const HomeFile file = loadHome(path);
  const std::string name = path.substr(path.find_last_of('/') + 1);
  int pages = 0;
  for (int look : {0, 1, 2}) {
    Test t(file);
    t.tag = name + "/" + std::to_string(look);
    t.look(look);
    t.wait(300);
    for (int r = 0; r < (int)file.home.rooms.size(); r++) {
      const int n = file.home.rooms[r].pages.size();
      t.open(r, 0);
      ok("the room opens", t.dial.room() == r && t.dial.screen() == S::device, t.at());
      std::vector<bool> seen(n);
      for (int k = 0; k <= n; k++) { seen[t.dial.page()] = true; t.dial.swipe(1); t.wait(60); }
      for (int i = 0; i < n; i++) {
        t.open(r, i);
        pages++;
        ok("the list opens the device", t.dial.page() == i && t.dial.screen() == S::device, t.at());
        ok("swiping reaches everything that is online", seen[i] || t.dial.current().offline, t.at());
        t.layout();
        const size_t sent = t.house.log.size();
        for (int how = 0; how < 7; how++) {  // whatever dismisses the clock changes nothing
          t.dial.sleep(); t.wait(200); t.layout();
          if (how == 0) { t.dial.knobDown(); t.wait(80); t.dial.knobUp(); }
          if (how == 1) t.dial.turn(1);
          if (how == 2) t.dial.swipe(1);
          if (how == 3) { t.dial.touchDown(120, 120); t.wait(80); t.dial.touchUp(); }
          if (how == 4) { t.dial.knobDown(); t.wait(900); t.dial.knobUp(); }
          if (how == 5) for (int q = 0; q < 9; q++) { t.dial.turn(1); t.wait(40); }
          if (how == 6) { t.dial.touchDown(180, 200); t.wait(30); t.dial.touchMove(60, 200); t.wait(30); t.dial.touchUp(); }
          t.wait(300);
          ok("dismissing the clock only wakes the dial", t.dial.screen() == S::device && t.dial.page() == i && t.dial.pick() < 0 && !t.dial.started() && t.house.log.size() == sent, t.at() + " way " + std::to_string(how));
        }
        const Device d = t.dial.current();
        if (d.offline) {
          t.click(); t.dial.press(); t.wait(300); t.dial.tapLow(); t.wait(300);
          ok("an offline device gets no commands", t.house.log.size() == sent, t.at());
          continue;
        }
        if (d.type == Type::climate) {
          t.dial.press(); t.wait(300); t.layout();
          ok("a press on a thermostat only opens the modes", t.dial.control() == Control::mode && t.house.log.size() == sent, t.at());
          t.dial.press(); t.wait(600);
          ok("a second press by accident changes nothing", t.house.log.size() == sent, t.at());
          t.dial.press(); t.wait(300);
          for (int q = 0; q < 4; q++) t.click(-1);
          t.dial.press(); t.wait(900); t.layout();
          ok("a mode can be chosen", t.dial.current().on, t.at());
          if (t.dial.control() == Control::temp) {
            for (int q = 0; q < 90; q++) { t.dial.turn(1); t.wait(20); }
            t.wait(1500); t.layout();
            ok("a thermostat stops at its highest", t.dial.current().temp == d.max, t.at());
            for (int q = 0; q < 120; q++) { t.dial.turn(-1); t.wait(20); }
            t.wait(1500); t.layout();
            ok("a thermostat stops at its lowest", t.dial.current().temp == d.min, t.at());
          }
        } else if (d.type == Type::scenes) {
          t.click(); t.layout(); t.dial.press(); t.wait(300);
          ok("a scene starts", t.dial.started() && t.house.log.size() == sent + 1, t.at());
          t.wait(9000);
        } else {
          if (d.type == Type::speaker && !d.on) { t.dial.press(); t.wait(600); ok("a speaker turns on", t.dial.current().on, t.at()); }
          for (int q = 0; q < 60; q++) { t.dial.turn(1); t.wait(24); }
          t.wait(9000); t.layout();
          ok("a spin reaches 100%", std::fabs(t.dial.current().level - 100) < 1, t.at() + " " + std::to_string(t.dial.current().level));
          t.honest("after a spin");
          t.dial.press(); t.wait(600); t.layout();
          if (d.type == Type::light || d.type == Type::fan) { ok("a press turns it off", !t.dial.current().on, t.at()); t.dial.press(); t.wait(600); ok("a press turns it on", t.dial.current().on, t.at()); }
          if (d.type == Type::shade) {
            ok("a press closes it", t.dial.current().moving < 0, t.at());
            t.wait(1500); t.dial.press(); t.wait(600);
            ok("a press stops it", !t.dial.current().moving && t.dial.current().pos > 50 && t.dial.current().pos < 95, t.at() + " " + std::to_string(t.dial.current().pos));
          }
          const Controls c = controlsOf(t.dial.current());
          for (int q = 1; q < c.count; q++) {
            t.dial.tapLow(); t.wait(400); t.layout();
            const float before = t.dial.value();
            t.click(before > c.count * 1000 ? -1 : 1); t.wait(900);
            ok("every control works", t.dial.value() != before || before >= 100, t.at() + " " + c.list[q].label);
          }
        }
        t.wait(1200);
        t.honest("on every page");
      }
      t.dial.hold(); t.wait(300);
      ok("a hold shows all rooms", t.dial.screen() == S::rooms, t.at());
      t.layout();
    }
  }
  std::cout << name << ": " << pages / 3 << " pages in 3 looks\n";
}

static void settings(const HomeFile& file) {
  Test t(file);
  t.look(0);
  while (t.dial.screen() != S::rooms) { t.dial.hold(); t.wait(100); }
  while (t.dial.row() < (int)file.home.rooms.size() + 1) t.click();
  t.dial.press(); t.wait(400);
  ok("settings open", t.dial.screen() == S::settings);
  for (int i = 0; i < 9; i++) {
    while (t.dial.row() < i) t.click();
    t.dial.press(); t.wait(400); t.layout();
    ok("a setting opens", (int)t.dial.screen() == (int)S::look + i);
    const int saves = t.house.saves;
    if (i == 6) { t.click(); t.dial.press(); t.wait(300); ok("the clock switches to 24 hours", t.dial.settings().clock == 1); }
    else if (i == 7) { t.click(); t.dial.press(); t.wait(300); ok("the clock can be off at night", t.dial.settings().night == 1); }
    else if (i == 0) { t.click(); t.dial.press(); t.wait(300); ok("the look changes", t.dial.settings().look == 1); }
    else if (i == 1) { t.click(); t.dial.press(); t.wait(500); ok("the color changes", t.dial.settings().color == kMulticolor); }
    else if (i == 2) { t.click(-1); t.dial.press(); t.wait(300); ok("the brightness changes", t.dial.backlight() == 95); }
    else { t.dial.press(); t.wait(300); }
    ok("a setting is saved", t.house.saves == saves + (i < 8) && t.dial.screen() == S::settings && t.dial.row() == i);
  }
  ok("and only Restart comes after them", t.dial.rows().size() == 10 && t.dial.rows().back().title == "Restart");
  t.dial.hold(); t.wait(300); ok("a hold goes one step back", t.dial.screen() == S::rooms);
  t.dial.hold(); t.wait(300); ok("and back to the device", t.dial.screen() == S::device);
}

static void hardCases() {
  {  // a device that never answers
    for (Type type : {Type::light, Type::shade, Type::fan, Type::speaker, Type::climate}) {
      Test t(one({make(type, "Thing")}));
      t.house.silent.insert(0);
      const Device before = t.dial.current();
      for (int q = 0; q < 8; q++) { t.dial.turn(1, true); t.wait(60); }
      ok("a change shows at once", t.dial.value() != (type == Type::climate ? before.temp : before.level), t.at());
      t.wait(5600);
      ok("a silent device says No response", t.dial.failed(), t.at());
      ok("and goes back to the truth", t.same(t.dial.current(), before), t.at());
      t.layout();
      t.wait(3500);
      ok("the message goes away", !t.dial.failed(), t.at());
    }
  }
  {  // slow answers never pull the number back while turning
    for (uint32_t delay : {30, 400, 1500}) for (int page : {0, 2}) {
      Test t(one({make(Type::light, "A"), make(Type::light, "B")}, true));
      if (page) t.open(0, page);
      t.house.delay = delay;
      float last = t.dial.value();
      bool steady = true;
      for (int q = 0; q < 40; q++) { t.dial.turn(1); for (int k = 0; k < 4; k++) { t.wait(16); steady &= t.dial.value() >= last - .01f; last = t.dial.value(); } }
      for (int q = 0; q < 200; q++) { t.wait(16); steady &= t.dial.value() >= last - .5f; }
      ok("the number never jumps back", steady, "answers after " + std::to_string(delay) + " ms");
      t.wait(3000); t.honest("after slow answers");
    }
  }
  {  // how much is sent
    Test t(one({make(Type::light, "Lamp"), make(Type::shade, "Shade"), make(Type::climate, "Heat"), make(Type::fan, "Fan")}));
    for (int q = 0; q < 80; q++) { t.dial.turn(q / 10 % 2 ? -1 : 1); t.wait(25); }
    t.wait(500);
    ok("a turned light gets at most 8 messages a second", count(t.house, Command::level) <= 17 && count(t.house, Command::level) >= 8, std::to_string(count(t.house, Command::level)));
    t.house.log.clear(); t.dial.swipe(1); t.wait(300);
    for (int q = 0; q < 20; q++) { t.dial.turn(1); t.wait(60); }
    t.wait(8000);
    ok("a shade is told once, when you stop", t.house.log.size() == 1, std::to_string(t.house.log.size()));
    t.house.log.clear(); t.dial.swipe(1); t.wait(300);
    for (int q = 0; q < 5; q++) { t.dial.turn(1); t.wait(200); }
    ok("a thermostat waits while you turn", t.house.log.empty());
    t.wait(1000);
    ok("and is told once", t.house.log.size() == 1 && t.house.devices[2].temp == 75, std::to_string(t.house.devices[2].temp));
    t.dial.turn(1); t.wait(30); t.dial.swipe(1); t.wait(400);
    ok("leaving a page still sends the last change", t.house.devices[2].temp == 76);
  }
  {  // shades
    Test t(one({make(Type::shade, "Shade")}));
    t.house.livePosition = false;
    t.dial.press(); t.wait(1000);
    ok("a shade that stays quiet while moving still shows Closing", t.dial.current().moving == -1);
    t.wait(4500);
    ok("and ends up closed", t.dial.current().moving == 0 && t.dial.current().level == 0 && !t.dial.failed());
    t.dial.press(); t.wait(2000); t.dial.press(); t.wait(800);
    ok("stop works without a live position", !t.dial.current().moving && t.house.devices[0].moving == 0 && !t.dial.failed(), std::to_string(t.house.devices[0].pos));
    Test u(one({make(Type::shade, "Shade")}));
    u.dial.press();
    while (u.dial.current().moving) u.wait(16);
    const size_t n = u.house.log.size();
    u.wait(200); u.dial.press(); u.wait(400);
    ok("stop pressed just after it arrives does nothing", u.house.log.size() == n);
    u.wait(1000); u.dial.press(); u.wait(400);
    ok("later it opens again", u.dial.current().moving == 1);
    u.dial.turn(-1); u.wait(200); u.dial.turn(-1); u.wait(9000);
    u.honest("after changing a shade's mind");
    Test v(one({make(Type::shade, "Shade")}));
    v.click(1); v.click(-1); v.wait(5000);
    ok("a shade turned away and back gets nothing", v.house.log.empty() && !v.dial.failed() && v.dial.current().level == 40);
  }
  {  // someone else changes things
    Test t(one({make(Type::light, "Lamp"), make(Type::shade, "Shade")}));
    t.house.change(0, [](Device& d) { d.level = 80; }); t.wait(500);
    ok("a change from elsewhere shows up", t.dial.current().level == 80);
    t.dial.swipe(1); t.wait(300);
    t.house.change(1, [](Device& d) { d.moving = 1; d.pos = 50; }); t.wait(300);
    ok("a shade moved from elsewhere shows it", t.dial.current().moving == 1 && t.dial.current().level == 50);
    t.layout();
  }
  {  // Home Assistant takes a color but keeps reporting the old one
    Test t(one({make(Type::light, "Strip")}));
    t.dial.tapLow(); t.dial.tapLow(); t.wait(300);
    const float old = t.dial.current().color;
    t.house.silent.insert(0); t.click(10); t.wait(100); t.dial.accepted(0);
    const float mine = t.dial.current().color;
    bool failed = false;
    for (int i = 0; i < 60; i++) { t.wait(100); failed |= t.dial.failed(); }
    ok("an accepted color stays", mine != old && t.dial.current().color == mine && t.dial.current().colored && !failed);
    Device d = t.house.devices[0];
    d.level = 80; t.dial.update(0, d); t.wait(60);
    ok("news about the brightness doesn't undo it", t.dial.current().color == mine && t.dial.current().level == 80);
    d.color = 200; d.colored = true; t.dial.update(0, d); t.wait(60);
    ok("news about the color wins", t.dial.current().color == 200);
    t.click(5); t.wait(100); t.dial.accepted(0); t.wait(5000); t.dial.connected(false, "Reconnecting"); t.dial.connected(true, ""); t.wait(60);
    ok("a new connection starts from what the home says", t.dial.current().color == 200);
    t.dial.press(); t.wait(100); t.dial.accepted(0); t.wait(4500);
    ok("an accepted press that changes nothing still says so", t.dial.failed() && t.dial.current().on);
  }
  {  // a pale color looks pale, and turning makes a full one
    Device pale = make(Type::light, "Strip"); pale.colored = true; pale.color = 30; pale.rich = 31;
    Test t(one({pale}));
    const auto least = [](Rgb c) { return std::min({c >> 16 & 255, c >> 8 & 255, c & 255}); };
    ok("a pale color glows pale", least(t.dial.glow().color) > 190 && least(hue(30)) < 120 && hue(30, 0) == 0xffffff);
    t.dial.tapLow(); t.dial.tapLow(); t.wait(300); t.click(); t.wait(1000);
    ok("turning gives a full color", t.dial.current().rich == 100 && t.house.devices[0].rich == 100 && least(t.dial.glow().color) < 130);
  }
  {  // a thermostat that both heats and cools around one target
    Device one_ = make(Type::climate, "Auto"); one_.mode = Mode::both; one_.single = true;
    Test t(one({one_}));
    ok("it has one target", t.dial.control() == Control::temp);
    t.dial.turn(1); t.wait(2000);
    ok("and it changes", t.house.devices[0].temp == 71 && t.dial.current().temp == 71 && !t.dial.failed());
    t.house.silent.insert(0); t.dial.turn(1); t.wait(900); t.dial.accepted(0); t.wait(9000);
    ok("a thermostat that accepted a change gets time", !t.dial.failed() && t.dial.current().temp == 72);
    t.wait(6500);
    ok("but not forever, either", t.dial.failed() && t.dial.current().temp == 71);
  }
  {  // a slow shade
    Test t(one({make(Type::shade, "Shade")}));
    t.house.silent.insert(0); t.dial.turn(10); t.wait(600); t.dial.accepted(0); t.wait(15000);
    ok("a shade that accepted a move gets time to start", !t.dial.failed() && t.dial.current().level == 50 && t.dial.current().moving == 1);
    t.wait(16500);
    ok("but not forever", t.dial.failed() && t.dial.current().level == 40 && !t.dial.current().moving);
    t.wait(4000); t.dial.turn(10); t.wait(5000);
    ok("without an answer it says so sooner", t.dial.failed());
  }
  for (int look = 0; look < 3; look++) {  // the messages while there is nothing to show
    Test t(one({make(Type::light, "Lamp")}));
    t.look(look);
    for (const char* text : {"Connecting", "Allow actions\nin Home Assistant", "No devices yet\nAdd some to a room"}) {
      t.dial.connected(false, text); t.wait(300); t.layout();
    }
  }
  {  // Home Assistant says no
    Test t(one({make(Type::light, "Lamp")}));
    t.house.silent.insert(0); t.click(4); t.wait(100); t.dial.refused(0); t.wait(60);
    ok("a refused change says so at once", t.dial.failed() && t.dial.current().level == 50);
  }
  {  // the connection
    Test t(one({make(Type::light, "Lamp")}));
    t.click(); t.house.lose(); t.wait(300);
    ok("a lost connection shows Reconnecting", t.dial.screen() == S::wait);
    const size_t n = t.house.log.size();
    t.dial.turn(3); t.dial.press(); t.dial.hold(); t.dial.swipe(1); t.dial.tapTop(); t.dial.tapLow(); t.wait(600);
    ok("nothing works or queues up meanwhile", t.dial.screen() == S::wait && t.house.log.size() == n);
    t.house.devices[0].level = 12; t.house.find(); t.wait(600);
    ok("afterwards it shows the truth", t.dial.screen() == S::device && t.dial.current().level == 12);
    t.dial.sleep(); t.wait(200); t.house.lose(); t.wait(200); t.house.find(); t.wait(200);
    ok("losing it at rest is fine too", t.dial.screen() == S::device);
  }
  {  // knob and touch
    Test t(one({make(Type::light, "Lamp"), make(Type::light, "Desk")}));
    t.dial.knobDown(); t.wait(60); t.dial.turn(1); t.wait(60); t.dial.knobUp(); t.wait(300);
    ok("a small turn while pressing is ignored", !t.dial.current().on && count(t.house, Command::level) == 0);
    t.dial.knobDown(); t.wait(700);
    ok("holding the knob shows the rooms", t.dial.screen() == S::rooms);
    t.dial.knobUp(); t.wait(200);
    ok("letting go does nothing more", t.dial.screen() == S::rooms);
    t.dial.press(); t.wait(300);
    t.dial.touchDown(180, 120); t.wait(20); t.dial.touchMove(120, 122); t.wait(20); t.dial.touchUp(); t.wait(400);
    ok("a swipe goes to the next device", t.dial.page() == 1);
    t.dial.touchDown(60, 120); t.wait(20); t.dial.touchMove(120, 122); t.wait(20); t.dial.touchUp(); t.wait(400);
    ok("and back", t.dial.page() == 0);
    t.dial.touchDown(120, 40); t.wait(50); t.dial.touchUp(); t.wait(400);
    ok("a tap on the name lists the room", t.dial.screen() == S::here);
    t.dial.touchDown(120, 150); t.wait(20); t.dial.touchMove(120, 110); t.wait(20); t.dial.touchUp(); t.wait(400);
    ok("a list can be dragged", t.dial.screen() == S::here && t.dial.row() == 1);
    t.dial.touchDown(120, 120); t.wait(50); t.dial.touchUp(); t.wait(400);
    ok("a tap opens the row", t.dial.screen() == S::device && t.dial.page() == 1);
    t.dial.touchDown(120, 200); t.wait(50); t.dial.touchUp(); t.wait(400);
    ok("a tap on an icon picks it", t.dial.control() == Control::warm);
    t.dial.touchDown(121, 121); t.wait(50); t.dial.touchMove(124, 118); t.wait(20); t.dial.touchUp(); t.wait(400);
    ok("a wobbly finger still taps", !t.dial.current().on);
  }
  {  // the icons at the bottom: each is picked by a touch near it, and never turns anything off
    Device shade = make(Type::shade, "Blinds"), heat = make(Type::climate, "Heat"); shade.hasTilt = true;
    for (const Device& d : {make(Type::light, "Lamp"), shade, heat}) {
      const int n = d.type == Type::light ? 3 : 2;
      for (int from = 0; from < n; from++) for (int to = 0; to < n; to++) for (int dx : {-10, 0, 10}) for (int y : {163, 178, 199, 218, 232}) {
        if (d.type == Type::climate && from == 1) continue;  // its modes fill the screen
        Test t(one({d})); t.wait(300);
        t.tag = d.name + " " + std::to_string(from) + " to " + std::to_string(to) + " at " + std::to_string(dx) + ", " + std::to_string(y);
        for (int i = 0; i < from; i++) { t.dial.tapLow(); t.wait(200); }
        const Control::Id want = controlsOf(t.dial.current()).list[to].id;
        t.dial.touchDown(iconX(to, n) + dx, y); t.wait(50); t.dial.touchUp(); t.wait(300);
        ok("a touch near an icon picks it", t.dial.control() == want && t.house.log.empty(), t.at());
      }
    }
    Test t(one({make(Type::light, "Lamp")})); t.wait(300);
    auto tap = [&](float x, float y) { t.dial.touchDown(x, y); t.wait(50); t.dial.touchUp(); t.wait(300); return t.dial.control(); };
    ok("the glass out to the edge counts too", tap(205, 180) == Control::color && tap(40, 190) == Control::level);
    ok("the space next to the icon in use belongs to its neighbor", tap(98, 199) == Control::warm && tap(110, 199) == Control::warm && tap(98, 199) == Control::level && tap(142, 199) == Control::color && tap(134, 199) == Control::warm);
    tap(120, 150); ok("the middle still turns it off", !t.dial.current().on);
    tap(120, 168); ok("and on again just below, without icons there", t.dial.current().on);
  }
  auto openTimer = [](Test& t) {
    while (t.dial.screen() != S::rooms) { t.dial.hold(); t.wait(100); }
    while (t.dial.row() < (int)t.dial.home().rooms.size()) t.click();
    t.dial.press(); t.wait(400);
  };
  auto tapAt = [](Test& t, float x, float y) { t.dial.touchDown(x, y); t.wait(50); t.dial.touchUp(); t.wait(300); };
  for (int look : {0, 1, 2}) {  // the timer
    Test t(one({make(Type::light, "Lamp"), make(Type::shade, "Shade")}));
    t.tag = "timer " + std::to_string(look);
    Settings s; s.look = look; t.dial.setSettings(s);
    auto is = [&](const char* state, const std::string& left) { return t.dial.timer() == std::string(state) && (left.empty() || t.dial.timeLeft() == left); };
    t.wait(300); openTimer(t); t.layout();
    ok("the timer opens and doesn't run", t.dial.screen() == S::timer && is("Off", ""), t.at());
    t.dial.hold(); t.wait(300); ok("a hold goes back to its row", t.dial.screen() == S::rooms && t.dial.rows()[t.dial.row()].title == "Timer");
    t.dial.press(); t.wait(300);
    for (int i = 0; i < 20; i++) t.click(-1);
    t.dial.press(); t.wait(20); ok("the shortest is a minute", is("Running", "1:00"), t.dial.timeLeft());
    t.layout(); t.wait(20000); ok("it counts down", is("Running", "0:40"), t.dial.timeLeft());
    t.click(-1); ok("turning never ends it", is("Running", "0:40") || is("Running", "0:39"), t.dial.timeLeft());
    t.click(); ok("turning adds a minute", is("Running", "1:39") || is("Running", "1:40"), t.dial.timeLeft());
    t.dial.press(); t.wait(100); const std::string held = t.dial.timeLeft();
    t.layout(); t.wait(5000); ok("a press pauses it", is("Paused", held));
    tapAt(t, 200, 185); ok("the right button goes on", is("Running", ""));
    tapAt(t, 60, 200); ok("while it runs there is only one button", is("Paused", ""));
    tapAt(t, 60, 200); ok("the left button cancels", is("Off", "") && t.dial.screen() == S::timer);
    t.layout(); t.wait(31000); ok("then it rests like always", t.dial.screen() == S::idle); t.layout();
    t.dial.press(); t.wait(300); ok("and wakes to the device", t.dial.screen() == S::device && t.house.log.empty());

    openTimer(t); for (int i = 0; i < 3; i++) t.click();
    t.dial.press(); t.wait(31000); ok("the resting dial shows the timer", t.dial.screen() == S::idle && is("Running", "3:29"), t.dial.timeLeft());
    t.texts.clear(); t.layout(); ok("in large numbers, with the time below", t.texts.size() == 2 && t.texts[0].text == "3:29" && t.texts[1].text == "9:30");
    int n = 0; for (int i = 0; i < 625; i++) { t.now += 16; t.house.tick(t.now); n += t.dial.tick(t.now); }
    ok("which takes few pictures", n >= 10 && n <= 60, std::to_string(n));
    t.dial.press(); t.wait(300); ok("it wakes to the timer it rested on, and that press does nothing else", t.dial.screen() == S::timer && is("Running", ""));
    t.dial.hold(); t.wait(300); ok("the list shows what is left", t.dial.rows()[t.dial.row()].under == t.dial.timeLeft());
    t.dial.hold(); t.wait(300); t.dial.press(); t.wait(300); ok("devices work meanwhile", t.house.log.size() == 1 && is("Running", ""));
    t.wait(31000); t.dial.press(); t.wait(300); ok("and are back after a rest", t.dial.screen() == S::device && t.house.log.size() == 1);
    const Home h = t.dial.home(); openTimer(t); t.dial.setHome(h); ok("a new list of devices leaves it open", t.dial.screen() == S::timer);
    t.dial.hold(); t.dial.hold(); t.wait(100);
    while (!is("Done", "")) t.wait(16);
    ok("at the end it takes the screen", t.dial.screen() == S::timer && t.dial.glow().color == 0xa8c7fa);
    float least = 9, most = 0; for (int i = 0; i < 200; i++) { t.wait(16); least = std::min(least, t.dial.glow().strength); most = std::max(most, t.dial.glow().strength); if (i % 20 == 0) t.layout(); }
    ok("and the lights beat", least < .1f && most > .5f);
    t.wait(200000); ok("it stays until someone sees it", t.dial.screen() == S::timer && is("Done", "") && !t.dial.inUse() && t.dial.glow().strength == 0);
    n = 0; for (int i = 0; i < 100; i++) { t.now += 16; t.house.tick(t.now); n += t.dial.tick(t.now); }
    ok("but calms down", n == 0, std::to_string(n));
    const size_t log = t.house.log.size();
    if (look == 0) t.dial.press(); else if (look == 1) tapAt(t, 120, 120); else { t.dial.turn(1); t.wait(20); t.dial.turn(1); }
    t.wait(300); ok("any touch ends it, and does nothing else", t.dial.screen() == S::device && is("Off", "") && t.house.log.size() == log, t.at());
  }
  {  // the timer and everything else
    Test t(one({make(Type::light, "Lamp")}));
    auto start = [&](int minutes) { openTimer(t); while (t.dial.value() > 1.2f) t.click(-1); for (int i = 1; i < minutes; i++) t.click(); t.dial.press(); t.wait(100); };
    auto ends = [&] { while (std::string(t.dial.timer()) != "Done") t.wait(16); };
    start(1); t.dial.hold(); t.dial.hold(); t.wait(57000);
    while (std::string(t.dial.timer()) != "Done") { t.dial.turn(1, true); t.wait(50); }
    const size_t before = t.house.log.size(); for (int i = 0; i < 20; i++) { t.dial.turn(1, true); t.wait(50); }
    ok("the turn you are in the middle of doesn't stop it", std::string(t.dial.timer()) == "Done" && t.house.log.size() == before);
    t.wait(1000); t.dial.press(); t.wait(300); ok("a press does", std::string(t.dial.timer()) == "Off" && t.house.log.size() == before);
    start(1); t.dial.hold(); t.dial.hold(); t.wait(59000); t.dial.touchDown(120, 120); ends(); t.wait(100); t.dial.touchUp(); t.wait(300);
    ok("nor does a finger that is already there", std::string(t.dial.timer()) == "Done" && t.house.log.size() == before);
    t.wait(1000); t.dial.knobDown(); t.wait(100); t.dial.knobUp(); t.wait(300); ok("then a push does", std::string(t.dial.timer()) == "Off" && t.house.log.size() == before && t.dial.screen() == S::device);

    start(2); t.house.lose(); t.wait(1000); ok("it goes on without the home", t.dial.screen() == S::timer && std::string(t.dial.timer()) == "Running");
    t.dial.hold(); t.wait(300); ok("where a hold says what is wrong", t.dial.screen() == S::wait);
    t.wait(32000); ok("and the resting dial shows it", t.dial.screen() == S::idle);
    t.dial.press(); t.wait(300); ok("as it does after waking", t.dial.screen() == S::timer);
    ends(); t.wait(1000); t.dial.press(); t.wait(300); ok("after it there is still no home", t.dial.screen() == S::wait);
    t.house.find(); t.wait(300); ok("until it is back", t.dial.screen() == S::device);
    start(1); t.dial.progress("Updating", 10); t.wait(61000); ok("an update hides it", t.dial.screen() == S::wait);
    t.house.find(); t.wait(300); ok("and it goes off right after", std::string(t.dial.timer()) == "Done"); t.wait(1000); t.dial.press(); t.wait(300);

    Settings s = t.dial.settings(); s.night = 1; t.dial.setSettings(s); t.dial.setDark(true);
    start(2); t.wait(40000); ok("a timer keeps the clock readable at night", t.dial.screen() == S::idle && t.dial.backlight() == 18, std::to_string(t.dial.backlight()));
    ends(); t.wait(500); ok("and is bright when it goes off", t.dial.backlight() == 100); t.wait(1000); t.dial.press();
    s.glow = 0; s.rest = 4; t.dial.setSettings(s); start(1); ok("without a glow the lights stay off", t.dial.glow().strength == 0); ends(); t.wait(400); ok("also at the end", t.dial.glow().strength == 0);
    t.wait(1000); t.dial.press(); t.wait(300); s.glow = 2; t.dial.setSettings(s); start(5);
    ok("all lights are on at first", t.dial.glow().lit > 4.8f, std::to_string(t.dial.glow().lit)); t.wait(150000); ok("half of them halfway", std::fabs(t.dial.glow().lit - 2.5f) < .1f, std::to_string(t.dial.glow().lit));
    for (int i = 0; i < 200; i++) t.click(); ok("three hours is the most", t.dial.timeLeft().substr(0, 4) == "2:59" || t.dial.timeLeft() == "3:00:00", t.dial.timeLeft()); t.layout();
  }
  {  // colors
    Test t(one({make(Type::shade, "Shade"), make(Type::light, "Lamp")}));
    auto openColors = [&] { t.dial.hold(); t.wait(300); while (t.dial.screen() != S::rooms) { t.dial.hold(); t.wait(300); } t.dial.turn(99, true); t.wait(300); t.dial.press(); t.wait(300); t.click(); t.dial.press(); t.wait(400); };
    auto names = [&] { std::vector<std::string> n; for (auto& r : t.dial.rows()) n.push_back(r.title); return n; };
    auto on = [&](const char* name) { for (int i = 0; i < 20 && t.dial.rows()[t.dial.pick()].title != name; i++) t.click(); return t.dial.rows()[t.dial.pick()].title == name; };
    const Theme green = themeOf(kPresets[4]);
    openColors(); ok("the colors open", t.dial.screen() == S::color, t.at());
    ok("without the app there is no Havelo", names().size() == 14 && names()[0] == "Standard" && names()[1] == "Multicolor" && names()[2] == "Red" && names()[13] == "Rose");
    ok("the list starts at the one in use", t.dial.pick() == 0 && t.dial.shownTheme() == kStandard);
    for (int i = 0; i < 14; i++) { t.layout(); t.click(); }
    for (int i = 0; i < 20; i++) t.click(-1);
    ok("Green is there", on("Green")); t.wait(400); ok("the dial shows it before it is chosen", t.dial.shownTheme() == green && t.dial.settings().color == 0);
    ok("also with its lights", t.dial.glow().color == green.glow && t.dial.glow().strength > 0);
    t.dial.hold(); t.wait(600); ok("leaving changes nothing", t.dial.settings().color == 0 && t.dial.shownTheme() == kStandard);
    openColors(); on("Green"); t.dial.press(); t.wait(600); ok("a press chooses it", t.dial.settings().color == 6 && t.dial.shownTheme() == green && std::string(kColors[6]) == "Green");
    ok("the settings say so", t.dial.screen() == S::settings && t.dial.rows()[1].title == "Color" && t.dial.rows()[1].under == "Green");
    t.dial.press(); t.wait(400); ok("and the list starts there", t.dial.rows()[t.dial.pick()].title == "Green");
    const Colors app = {0xddb9f8, 0x402357, 0x4e4256}, later = {0x83d5c6, 0x003731, 0x334b47};
    t.dial.setColors(app); t.wait(400);
    ok("the app's colors are offered at once, and the list stays where it was", names().size() == 15 && names()[1] == "Havelo" && names()[2] == "Multicolor" && t.dial.rows()[t.dial.pick()].title == "Green" && t.dial.shownTheme() == green);
    for (int i = 0; i < 20; i++) t.click(-1);
    ok("Havelo is there", on("Havelo")); t.dial.press(); t.wait(600); ok("Havelo has the app's colors", t.dial.settings().color == kHavelo && t.dial.shownTheme() == themeOf(app));
    t.dial.setColors(later); t.wait(60); ok("new ones fade in", t.dial.shownTheme() != themeOf(app) && t.dial.shownTheme() != themeOf(later)); t.wait(400); ok("and stay", t.dial.shownTheme() == themeOf(later) && t.dial.settings().color == kHavelo);
    t.dial.setColors({0xa8c7fa, 0x041e49, 0x3e4759}); t.wait(400); ok("the app's own blue is the dial's standard", t.dial.shownTheme() == kStandard);
    t.dial.choose(S::color, 13); t.wait(400); ok("Home Assistant can choose too", t.dial.shownTheme() == themeOf(kPresets[11]));
    t.dial.setColors(app); t.wait(400); ok("another color ignores the app's", t.dial.shownTheme() == themeOf(kPresets[11]));
    t.dial.choose(S::color, 15); ok("there are no others", t.dial.settings().color == 13);
    Device lamp = make(Type::light, "Lamp"); lamp.on = true; lamp.level = 80; Device heat = make(Type::climate, "Heat"); heat.on = true; heat.mode = Mode::heat; heat.temp = 80; heat.now = 60;
    ok("lights and thermostats keep their colors", glowOf(lamp, green).color == glowOf(lamp).color && glowOf(heat, green).color == glowOf(heat).color);
    Test early(one({make(Type::shade, "Shade")})); early.dial.choose(S::color, kHavelo); early.wait(400);
    ok("Havelo before the app has sent any is the standard", early.dial.shownTheme() == kStandard && early.dial.settings().color == kHavelo);
    ok("the glow is as before without a color", vivid(0x808080) == 0x808080 && vivid(0) == 0 && vivid(0xffffff) == 0xffffff);
    auto light = [](Rgb c) { float sum = 0; const float part[] = {.0722f, .7152f, .2126f}; for (int i = 0; i < 3; i++) { const float v = (c >> 8 * i & 255) / 255.f; sum += part[i] * (v <= .04045f ? v / 12.92f : std::pow((v + .055f) / 1.055f, 2.4f)); } return sum; };
    auto contrast = [&](Rgb a, Rgb b) { const float x = light(a), y = light(b); return (std::max(x, y) + .05f) / (std::min(x, y) + .05f); };
    for (int i = 0; i < (int)std::size(kPresets); i++) {
      const Pal p = themeOf(kPresets[i]).prim; const std::string n = kColors[i + 2];
      ok("text is readable in every color", contrast(p.hi, p.on) > 4.5f && contrast(p.box, p.hi) > 4.5f && contrast(p.hi, 0) > 7, n + " " + std::to_string(contrast(p.hi, p.on)) + " " + std::to_string(contrast(p.box, p.hi)));
      ok("the ring stands out from its track", contrast(p.hi, p.rail) > 4.5f && contrast(p.rail, 0) > 1.2f, n + " " + std::to_string(contrast(p.hi, p.rail)) + " " + std::to_string(contrast(p.rail, 0)));
    }
  }
  {  // the logo's colors
    ok("saved colors keep their meaning", std::string(kColors[2]) == "Red" && std::string(kColors[13]) == "Rose" && std::string(kColors[kMulticolor]) == "Multicolor");
    ok("colors fade into the logo's and out again", mix(0x102030, multi(255), 0) == 0x102030 && mix(0x102030, multi(255), .5f) == multi(128, 0x102030) && mix(0x102030, multi(255), 1) >> 24 == 255 && mix(multi(255), 0x102030, 1) == 0x102030 && mix(multi(52, 0x27252c), multi(52, 0x27252c), .3f) == multi(52, 0x27252c));
    auto light = [](const uint8_t* p) { float sum = 0; const float part[] = {.2126f, .7152f, .0722f}; for (int i = 0; i < 3; i++) { const float v = p[i] / 255.f; sum += part[i] * (v <= .04045f ? v / 12.92f : std::pow((v + .055f) / 1.055f, 2.4f)); } return sum; };
    auto lightOfRgb = [&](Rgb c) { const uint8_t p[] = {(uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c}; return light(p); };
    auto worst = [&](Rgb back, Rgb text) {  // over two minutes of movement
      Canvas canvas; auto brush = std::make_unique<Brush>(); float least = 99; const float ink = lightOfRgb(text);
      for (int k = 0; k < 40; k++) {
        canvas.begin(); canvas.field = {false, k * 3.1f, k % 2 ? 110.f : 120.f, k % 2 ? 1.75f : 2.3f}; canvas.dot(120, 120, 120, back); canvas.finish();
        for (int b = 0; b < kBands; b += 3) { canvas.paint(b, *brush); for (int x = 0; x < kWide; x += 7) { if (std::hypot((x + .5f) / kSharp - 120, (b + .5f) * kBand - 120) > 114) continue; const float l = light(brush->rgb[kTall / 2][x]); least = std::min(least, (std::max(l, ink) + .05f) / (std::min(l, ink) + .05f)); } }
      }
      return least;
    };
    const Pal p = kLogoPal;
    const float full = worst(p.hi, p.on), dim = worst(p.box, p.ink), screen = worst(p.hi, 0);
    ok("text is readable while they move", full > 4.5f && dim > 4.5f && screen > 5, std::to_string(full) + " " + std::to_string(dim) + " " + std::to_string(screen));
    {
      Canvas canvas;
      auto frame = [&](float time, bool button) { canvas.begin(); canvas.field = {true, time}; canvas.ring(-138, 60, 95, 115, 10, 3, multi(255)); if (button) canvas.box(86, 178, 68, 42, 21, multi(255)); return canvas.finish(); };
      frame(1, false); ok("the ring is not drawn again when the others move", frame(2, false) == 0);
      frame(2, true); const uint64_t moved = frame(3, true); ok("only what moves is", moved && !(moved & ((1ull << 170 / kBand) - 1)));
      auto at = [&](float angle) { auto brush = std::make_unique<Brush>(); const float x = 120 + 105 * std::sin(angle * kRad), y = 120 - 105 * std::cos(angle * kRad); canvas.paint((int)y / kBand, *brush); const uint8_t* q = brush->rgb[(int)(y * kSharp) % kTall][(int)(x * kSharp)]; return Rgb(q[0] << 16 | q[1] << 8 | q[2]); };
      auto near = [](Rgb a, Rgb b) { int most = 0; for (int i = 0; i < 24; i += 8) most = std::max(most, std::abs((int)(a >> i & 255) - (int)(b >> i & 255))); return most < 14; };
      ok("the ring goes from teal over violet to pink", near(at(-134), 0x43c5b2) && near(at(-27.6f), 0xb286e7) && near(at(27.6f), 0xf7b4d7), std::to_string(at(-134)) + " " + std::to_string(at(-27.6f)) + " " + std::to_string(at(27.6f)));
    }
    const Glow g = {kLogoTheme.glow, 1};
    std::set<Rgb> lights; for (int i = 0; i < 5; i++) lights.insert(lightOf(g, i));
    ok("each built-in light has its own color", lights.size() == 5 && lightOf({0x123456, 1}, 0) == 0x123456 && lightOf({0x123456, 1}, 4) == 0x123456);
    auto pictures = [](Test& t, int ms) { int n = 0; for (int i = 0; i < ms / 16; i++) { t.now += 16; t.house.tick(t.now); n += t.dial.tick(t.now); } return n; };
    for (int look : {0, 1, 2}) for (auto& d : {make(Type::shade, "Shade"), make(Type::fan, "Fan"), make(Type::speaker, "Speaker"), make(Type::light, "Lamp"), make(Type::climate, "Heat")}) {
      Test t(one({d})); t.look(look); t.dial.choose(S::color, kMulticolor); t.wait(500); t.layout();
      const std::string n = d.name + " " + std::to_string(look);
      const bool own = d.type == Type::light || d.type == Type::climate;
      t.click(); t.wait(400); const int moves = pictures(t, 480);
      ok("they move while the dial is in use, with at most 30 pictures a second", moves >= 13 && moves <= 16, n + " " + std::to_string(moves));
      t.wait(6000); const int after = pictures(t, 3000);
      ok("and rest after", after == 0, n + " " + std::to_string(after));
      ok("lights and thermostats keep their own", own == !(t.dial.glow().color >> 24) || d.type == Type::shade, n);
    }
    for (int look : {0, 1, 2}) for (int color : {0, 2, kMulticolor}) {  // the Look setting shows the color that is chosen
      Test t(one({make(Type::light, "Lamp")})); t.look(look); t.dial.choose(S::color, color); t.wait(500);
      const Rgb amber = 0xffe082, hi = color == kMulticolor ? 0 : (color ? themeOf(kPresets[color - 2]) : kStandard).blue.hi;
      auto count = [&](Rgb c) { t.screen.canvas.redrawAll(); t.screen.draw(t.dial); long n = 0; const auto& p = t.screen.color; for (size_t i = 0; i < p.size(); i += 3) n += p[i] == (c >> 16) && p[i + 1] == (c >> 8 & 255) && p[i + 2] == (c & 255); return n / (kSharp * kSharp); };
      const std::string n = "look " + std::to_string(look) + " color " + std::to_string(color);
      ok("a lamp is amber", count(amber) > 1000, n);
      while (t.dial.screen() != S::rooms) { t.dial.hold(); t.wait(60); }
      for (int i = 0; i < 9; i++) t.dial.turn(1, true);
      t.dial.press(); t.wait(300); for (int i = 0; i < 9; i++) t.dial.turn(-1, true);
      t.dial.press(); t.wait(600);
      ok("the preview of a look has the chosen color", t.dial.screen() == S::look && count(amber) == 0 && (!hi || count(hi) > 1000), n + " " + std::to_string(count(amber)) + " " + std::to_string(count(hi)));
      t.layout();
      auto stands = [&] { t.screen.canvas.redrawAll(); t.screen.draw(t.dial); int most = 0; for (int i = 0; i < 3; i++) { auto at = [&](int x) { return (int)t.screen.color[(199 * kSharp * kWide + x * kSharp) * 3 + i]; }; most = std::max(most, std::abs(at(92) - at(80))); } return most > 80; };
      ok("its button stands out", stands(), n);
      t.dial.press(); t.wait(500); t.dial.turn(1, true); t.dial.turn(1, true); t.dial.press(); t.wait(600);
      ok("and so does the one of the brightness", t.dial.screen() == S::bright && stands(), n);
    }
    for (float step : {1.f, 100 / 3.f}) {
      Device fan = make(Type::fan, "Fan"); fan.step = step; Test t(one({fan})); t.look(0); t.wait(500); t.layout();
      ok("a fan shows its speeds only if they are few", t.screen.canvas.shapes() < 40, std::to_string(t.screen.canvas.shapes()));
    }
    Test t(one({make(Type::shade, "Shade")})); t.dial.choose(S::color, kMulticolor); t.wait(500);
    t.dial.connected(false, "Connecting"); t.wait(3000);
    ok("the waiting screen keeps moving", pictures(t, 992) >= 28); t.layout();
  }
  {  // a dial without lights
    Test t(one({make(Type::light, "Lamp")}));
    t.dial.setLights(false); t.wait(500);
    ok("nothing glows", t.dial.glow().strength == 0 && t.dial.backlight() == 100);
    t.dial.hold(); t.dial.turn(9); t.wait(300); t.dial.press(); t.wait(300); t.layout();
    std::vector<std::string> names; for (auto& r : t.dial.rows()) names.push_back(r.title);
    ok("its settings have no glow", names == std::vector<std::string>{"Look", "Color", "Brightness", "Rest after", "Wake to", "Clock", "Night clock", "Connection", "Restart"});
    const S to[] = {S::look, S::color, S::bright, S::rest, S::wake, S::clock, S::night, S::link};
    for (int by : {0, 1}) for (int i = 0; i < 8; i++) {
      while (t.dial.row() > i) { t.dial.turn(-1, true); t.wait(20); }
      while (t.dial.row() < i) { t.dial.turn(1, true); t.wait(20); }
      t.dial.press(); t.wait(300); ok("each opens", t.dial.screen() == to[i], t.at());
      if (by) t.dial.hold(); else t.dial.press();
      t.wait(300); ok("and goes back to its place", t.dial.screen() == S::settings && t.dial.row() == i, t.at());
    }
    t.dial.hold(); t.wait(300);
    t.dial.hold(); t.wait(300); openTimer(t); ok("the timer opens", t.dial.screen() == S::timer, t.at());
    for (int i = 0; i < 90 && t.dial.value() > 1.2f; i++) t.click(-1);
    t.dial.press(); t.wait(30000);
    ok("the screen is steady while a timer runs", t.dial.backlight() == 100 && t.dial.glow().strength == 0);
    for (int i = 0; i < 4000 && std::string(t.dial.timer()) != "Done"; i++) t.wait(16);
    int least = 999, most = 0; for (int i = 0; i < 200; i++) { t.wait(16); least = std::min(least, t.dial.backlight()); most = std::max(most, t.dial.backlight()); }
    ok("and beats at the end", least >= 10 && least < 25 && most > 95, std::to_string(least) + " " + std::to_string(most));
    t.wait(200000); ok("until it calms down", std::string(t.dial.timer()) == "Done" && t.dial.backlight() == 100, std::to_string(t.dial.backlight()));
    t.dial.press(); t.wait(300); ok("a press ends it", std::string(t.dial.timer()) == "Off" && t.dial.backlight() == 100);
  }
  for (int look : {0, 1, 2}) {  // another song
    Device one1 = make(Type::speaker, "Speaker"), only = one1, none = one1;
    only.previous = false; none.next = none.previous = false;
    for (auto* d : {&one1, &only, &none}) {
      Test t(one({*d, make(Type::light, "Lamp")})); t.look(look); t.wait(300); t.layout();
      const std::string was = t.dial.current().title;
      tapAt(t, 200, 180);
      const bool can = d->next;
      ok("the right side is the next song", count(t.house, Command::skip) == can && count(t.house, Command::play) == !can, t.at());
      if (!can) continue;
      ok("and only that", t.house.log.size() == 1 && t.house.log[0].value == 1 && t.dial.page() == 0);
      t.layout(); t.wait(500); ok("its name shows", t.dial.current().title != was && t.dial.current().playing);
      tapAt(t, 45, 190);
      ok("the left side is the one before, or play and pause", d->previous ? count(t.house, Command::skip) == 2 && t.house.log[1].value == -1 : count(t.house, Command::play) == 1);
      t.wait(500); tapAt(t, d->previous ? 120 : 102, 199); ok("the middle still pauses", t.house.log.back().kind == Command::play); t.wait(500); t.layout();
      t.house.change(0, [](Device& x) { x.idle = true; x.playing = false; }); t.wait(2500);
      ok("an idle speaker has no songs", keysOf(t.dial.current()).count == 1);
      t.house.change(0, [](Device& x) { x.idle = false; x.playing = true; }); t.house.silent.insert(0); t.wait(300);
      tapAt(t, 200, 180); t.wait(5000); ok("a speaker that doesn't answer says so", t.dial.failed());
      t.wait(4000); tapAt(t, 200, 180); t.dial.accepted(0); t.wait(5000); ok("but one that accepts it is fine", !t.dial.failed());
    }
  }
  {  // the clock at night
    Test t(one({make(Type::light, "Lamp")}));
    auto set = [&](int night, int bright) { Settings s = t.dial.settings(); s.night = night; s.bright = bright; t.dial.setSettings(s); };
    t.wait(500); ok("it starts at full brightness", t.dial.backlight() == 100);
    t.dial.setDark(true); t.wait(3000); ok("a dial in use doesn't dim", t.dial.backlight() == 100);
    t.dial.sleep(); t.wait(200); ok("the clock dims slowly", t.dial.backlight() > 40 && t.dial.backlight() < 100, std::to_string(t.dial.backlight()));
    t.wait(5000); ok("down to a fifth or so", t.dial.backlight() == 18, std::to_string(t.dial.backlight()));
    t.dial.setDark(false); t.wait(1000); ok("morning brings it back", t.dial.backlight() == 100);
    t.dial.setDark(true); set(0, 10); t.wait(5000); ok("it can still be read when it was dim already", t.dial.backlight() == 5);
    set(2, 60); t.wait(5000); ok("or it stays the same", t.dial.backlight() == 60);
    set(1, 100); t.dial.setWeather({Sky::rainy, true, true, 54}); t.wait(6000); ok("or goes dark", t.dial.backlight() == 0);
    int n = 0; for (int i = 0; i < 100; i++) { t.now += 16; t.house.tick(t.now); n += t.dial.tick(t.now); }
    ok("and then the weather stops moving", n == 0, std::to_string(n));
    t.dial.press(); t.wait(400); ok("the first touch lights it up, and does nothing else", t.dial.backlight() == 100 && t.dial.screen() == S::device && t.house.log.empty(), std::to_string(t.dial.backlight()));
    set(0, 100); t.house.lose(); t.wait(1000); ok("a dial that waits for the home is bright", t.dial.backlight() == 100);
    t.wait(70000); ok("and dims after a minute", t.dial.backlight() == 18, std::to_string(t.dial.backlight()));
  }
  {  // waking to the room it is in
    HomeFile f = one({make(Type::light, "Lamp"), make(Type::light, "Desk")});
    f.home.rooms = {{"Attic", false, {{Page::device, 0}}, {}}, {"Den", false, {{Page::device, 1}, {Page::device, 0}}, {}}};
    for (int near : {-1, 0, 1, 7}) {
      f.home.near = near;
      Test t(f); t.wait(300);
      Settings s = t.dial.settings(); s.wake = 2; t.dial.setSettings(s);
      if (near == 1) { t.dial.sleep(); t.wait(300); t.dial.press(); t.wait(300); t.dial.swipe(1); t.wait(300); t.dial.hold(); t.wait(300); t.click(-1); t.dial.press(); t.wait(300); ok("other rooms still work", t.dial.room() == 0, t.at()); }
      t.dial.sleep(); t.wait(300); t.dial.press(); t.wait(300);
      ok("it wakes to its own room, if it has one", t.dial.room() == (near == 1 ? 1 : 0) && t.dial.page() == 0, t.at() + " " + std::to_string(near));
    }
  }
  {  // every value in the Fill look, where the edge passes every label
    for (Type type : {Type::light, Type::shade, Type::fan, Type::speaker, Type::climate}) {
      Device d = make(type, "Window");
      if (type == Type::fan) d.step = 1;
      Test t(one({d}));
      t.look(1);
      const float lo = type == Type::climate ? d.min : 1, hi = type == Type::climate ? d.max : 100;
      for (float v = lo; v <= hi; v++) { t.house.change(0, [&](Device& x) { x.level = x.pos = x.temp = v; }); t.wait(700); t.layout(); }
    }
  }
  {  // devices that can do less
    Device plug = make(Type::light, "Plug"), pump = make(Type::fan, "Pump"), heater = make(Type::climate, "Heater"), awning = make(Type::shade, "Awning");
    plug.levels = plug.hasWarm = plug.hasColor = false; plug.level = 100; plug.on = false;
    pump.step = 100; pump.levels = false; pump.on = false; pump.level = 100;
    heater.modes = 1 | 8; heater.step = .5f; heater.min = 7; heater.max = 30; heater.temp = 19; heater.now = 18;
    awning.levels = false; awning.level = awning.pos = 0;
    Test t(one({plug, pump, heater, awning}));
    t.click(); t.wait(600); ok("an on and off light turns on with a turn", t.dial.current().on); t.layout();
    t.click(-1); t.wait(600); ok("and off again", !t.dial.current().on);
    t.dial.swipe(1); t.wait(400); t.click(); t.wait(900); ok("an on and off fan too", t.dial.current().on); t.click(-1); t.wait(900); ok("and off", !t.dial.current().on);
    t.dial.swipe(1); t.wait(400); t.click(); t.wait(1500); ok("half degrees work", t.dial.current().temp == 19.5f); t.layout();
    t.dial.press(); t.wait(300); ok("only modes it has are offered", t.dial.rows().size() == 2);
    t.click(); t.dial.press(); t.wait(600); ok("it can be turned off on purpose", !t.dial.current().on);
    t.click(); ok("an off thermostat ignores turning", t.dial.current().temp == 19.5f);
    t.dial.press(); t.wait(5600); ok("the modes close by themselves", t.dial.control() == Control::temp && !t.dial.current().on);
    t.dial.swipe(1); t.wait(400); t.click(); t.wait(9000); ok("a shade without positions opens all the way", t.dial.current().pos == 100);
    t.honest("on simple devices");
  }
  {  // whole rooms
    Device a = make(Type::light, "A"), b = make(Type::light, "B"), c = make(Type::light, "C"), x = make(Type::shade, "X"), y = make(Type::shade, "Y");
    a.level = 100; b.level = 50; c.on = false; y.offline = true;
    Test t(one({a, b, c, x, y}, true));
    ok("a room shows the average of the lights that are on", t.dial.current().level == 75 && t.dial.current().active == 2);
    for (int q = 0; q < 25; q++) { t.dial.turn(-1); t.wait(200); }
    t.wait(1500);
    const auto& d = t.house.devices;
    ok("dimming keeps the balance", std::fabs(t.dial.current().level - 50) < 1 && std::fabs(d[0].level / d[1].level - 2) < .1 && !d[2].on, std::to_string(d[0].level) + " " + std::to_string(d[1].level));
    t.dial.press(); t.wait(600); ok("a press turns the room off", !d[0].on && !d[1].on);
    t.dial.press(); t.wait(600); ok("and all of it on", d[0].on && d[1].on && d[2].on);
    t.house.silent = {0}; t.click(-1); t.wait(5000);
    ok("one silent light doesn't fail the room", !t.dial.failed());
  }
  {  // nothing to show yet
    Test t(HomeFile{});
    t.wait(300); t.click(); t.dial.press(); t.dial.swipe(1); t.dial.tapTop(); t.dial.tapLow(); t.wait(300); t.layout();
    t.dial.hold(); t.wait(300); t.layout(); ok("an empty home still reaches the settings", t.dial.screen() == S::rooms);
    t.click(); t.dial.press(); t.wait(300); ok("and opens them", t.dial.screen() == S::settings);
    t.dial.sleep(); t.wait(300); t.dial.press(); t.wait(300);
    t.dial.setHome(one({make(Type::light, "Lamp")}).home); t.house.devices = t.dial.home().devices; t.wait(300);
    ok("devices that arrive later appear", t.dial.current().name == "Lamp");
  }
  {  // while it is being set up
    Test t(one({make(Type::light, "Lamp")}));
    const auto small = [&](const std::string& what, float r) {
      for (auto& x : t.texts) {
        const float far = std::max(std::fabs(x.y - x.size * .71f - 120), std::fabs(x.y - 120)), half = std::sqrt(std::max(0.f, r * r - far * far));
        ok(what, x.x0 >= 120 - half && x.x1 <= 120 + half, "\"" + x.text + "\" " + std::to_string((int)x.x0) + " to " + std::to_string((int)x.x1) + " in " + std::to_string((int)half));
      }
    };
    for (const char* say : {"Set up Wi-Fi\nJoin \u201CHavelo dial\u201D", "No Wi-Fi\nJoin \u201CHavelo dial\u201D", "Connecting\nto Wi-Fi", "Add this dial\nin Home Assistant", "Allow actions\nin Home Assistant", "No devices yet\nAdd some to a room", "Connecting", "Reconnecting"}) {
      t.dial.connected(false, say); t.wait(400); t.layout();
      ok("a message is on screen", t.dial.screen() == S::wait && !t.texts.empty(), say);
      small("messages fit", 116);
    }
    for (int p : {0, 1, 9, 42, 99, 100}) {
      t.dial.progress("Installing", p); t.wait(200); t.layout();
      ok("progress is on screen", t.dial.screen() == S::wait && t.texts.size() == 2 && t.texts[1].text == std::to_string(p) + "%", std::to_string(p));
      small("progress is clear of its ring", 98);
    }
    t.dial.connected(false, "Connecting"); t.wait(100); t.layout(); ok("a message replaces progress", t.texts.size() == 1 && t.texts[0].text == "Connecting");
    t.dial.connected(true); t.wait(400); ok("and then the home is back", t.dial.screen() == S::device);
    for (const char* hyphen : {"Wi\u2011Fi lamp", "Wi\u2010Fi lamp"}) ok("special hyphens look like the usual one", Canvas::width(hyphen, 17) == Canvas::width("Wi-Fi lamp", 17));
  }
  {  // whether someone is using it
    Test t(one({make(Type::light, "Lamp"), make(Type::shade, "Shade")}));
    t.wait(500); ok("nobody has touched it yet", !t.dial.inUse());
    t.click(); t.wait(100); ok("a click means someone is using it", t.dial.inUse());
    t.wait(28000); ok("and still does shortly after", t.dial.inUse());
    t.wait(3000); ok("until it rests", !t.dial.inUse() && t.dial.screen() == S::idle);
    t.house.change(1, [](Device& d) { d.moving = 1; }); t.wait(2000);
    ok("a shade moving by itself doesn't count", !t.dial.inUse());
    t.dial.touchDown(120, 120); t.wait(50); t.dial.touchUp(); t.wait(100); ok("the touch that wakes it counts", t.dial.inUse());
    t.house.change(1, [](Device& d) { d.moving = 0; }); t.wait(32000);
    t.house.lose(); t.wait(300); t.house.find(); t.wait(300); ok("connecting again doesn't", !t.dial.inUse());
    Settings s = t.dial.settings(); s.rest = 4; t.dial.setSettings(s);
    t.click(); t.wait(50000); ok("without rest it lasts a minute", t.dial.inUse());
    t.wait(12000); ok("and then ends", !t.dial.inUse() && t.dial.screen() == S::device);
    t.house.change(1, [](Device& d) { d.moving = 1; }); t.wait(2000); ok("also when something else moves", !t.dial.inUse());
  }
  // Pushing the knob pushes on the glass, so one push is also a touch. The touch starts and ends a little before or after.
  for (int before : {-150, -40, -8, 0, 8, 40, 100}) for (int after : {-90, -30, 0, 8, 60, 150, 700}) for (int y : {40, 120, 200}) for (int how = 0; how < 4; how++) {
    // how: 0 a press, 1 a hold, 2 waking it, 3 a press while the finger slides
    const int push = how == 1 ? 800 : 110;
    if (before >= push + after) continue;
    Test t(one({make(Type::light, "Lamp")}));
    t.tag = "push " + std::to_string(before) + " " + std::to_string(after) + " " + std::to_string(y) + " " + std::to_string(how);
    t.wait(500);
    if (how == 2) { t.dial.sleep(); t.wait(300); }
    const bool was = t.house.devices[0].on;
    for (int ms = -200; ms <= push + 900; ms += 2) {
      if (ms == 0) t.dial.knobDown();
      if (ms == push) t.dial.knobUp();
      if (ms == before) t.dial.touchDown(120, y);
      if (how == 3 && ms == before + 30 && ms < push + after) t.dial.touchMove(134, y);
      if (ms == push + after) t.dial.touchUp();
      t.wait(2);
    }
    t.wait(600);
    const bool changed = t.house.devices[0].on != was;
    if (how == 1) ok("holding the knob opens the rooms once", t.dial.screen() == S::rooms && t.house.log.empty(), t.at());
    else if (how == 2) ok("pushing the resting dial only wakes it", t.dial.screen() == S::device && t.house.log.empty() && !t.dial.started(), t.at());
    else ok("one push is one press", changed && t.house.log.size() == 1 && t.dial.screen() == S::device && t.dial.control() == Control::level, t.at());
    t.dial.touchDown(120, 120); t.wait(60); t.dial.touchUp(); t.wait(300);
    if (how == 0) ok("and the next tap works", t.house.devices[0].on == was && t.house.log.size() == 2, t.at());
  }
  for (int gap : {20, 80, 150}) for (bool first : {false, true}) for (bool asleep : {false, true}) {  // the touch is over before the knob gives way, or comes late
    Test t(one({make(Type::light, "Lamp")}));
    t.tag = "gap " + std::to_string(gap) + (first ? " touch first" : " touch last") + (asleep ? " asleep" : ""); t.wait(500);
    if (asleep) { t.dial.sleep(); t.wait(300); }
    for (bool touch : {first, !first}) {
      if (touch) { t.dial.touchDown(120, 120); t.wait(60); t.dial.touchUp(); } else { t.dial.knobDown(); t.wait(100); t.dial.knobUp(); }
      if (touch == first) t.wait(gap);
    }
    t.wait(600);
    if (asleep) ok("pushing the resting dial only wakes it", t.dial.screen() == S::device && t.house.log.empty(), t.at());
    else ok("one push is one press", !t.house.devices[0].on && t.house.log.size() == 1, t.at());
    t.dial.knobDown(); t.wait(100); t.dial.knobUp(); t.wait(600);
    ok("and the next press works", t.house.devices[0].on == !asleep && t.house.log.size() == (asleep ? 1 : 2), t.at());
  }
  for (int y : {40, 120, 200}) for (bool asleep : {false, true}) {  // a finger on the glass while turning
    Test t(one({make(Type::light, "Lamp")}));
    t.tag = "turn " + std::to_string(y) + (asleep ? " asleep" : ""); t.wait(500);
    if (asleep) { t.dial.sleep(); t.wait(300); }
    t.dial.touchDown(120, y); t.wait(60);
    for (int i = 0; i < 4; i++) { t.dial.turn(1); t.wait(60); }
    t.dial.touchUp(); t.wait(900);
    if (asleep) ok("turning the resting dial only wakes it, finger or not", t.dial.screen() == S::device && t.house.log.empty(), t.at());
    else ok("a finger on the glass while turning isn't a tap", t.house.devices[0].on && t.house.devices[0].level > 50 && t.dial.screen() == S::device && t.dial.control() == Control::level && count(t.house, Command::power) == 0, t.at());
  }
  // While turning, the home still reports the values from a moment ago. The number never goes back because of them.
  for (int what = 0; what < 7; what++) for (int pace : {60, 110, 180, 260, 400}) for (uint32_t delay : {40, 150, 330, 700}) for (uint32_t echo : {0, 250, 900}) for (int way : {1, -1}) {
    Device d = make(what < 3 ? Type::light : what == 3 ? Type::speaker : what == 4 ? Type::fan : what == 5 ? Type::shade : Type::climate, "Thing");
    if (what == 4) { d.step = 1; d.level = 40; }
    if (what == 5) { d.hasTilt = true; d.tilt = 40; }
    if (what == 1) { d.warm = 4000; d.colored = false; }
    if (what == 2) { d.color = 180; d.colored = true; }
    Test t(one({d}));
    t.house.delay = delay; t.house.echo = echo;
    t.wait(500);
    for (int i = 0; i < (what == 1 || what == 5 ? 1 : what == 2 ? 2 : 0); i++) { t.dial.tapLow(); t.wait(400); }
    const char* const names[] = {"brightness", "warmth", "color", "volume", "fan speed", "tilt", "target"};
    t.tag = std::string(names[what]) + (way > 0 ? " up" : " down") + ", a click every " + std::to_string(pace) + " ms, answers after " + std::to_string(delay) + (echo ? " and again after " + std::to_string(echo) : "");
    float last = t.dial.value(), worst = 0;
    const float first = last;
    auto watch = [&](int ms) { for (int i = 0; i < ms; i += 4) { t.wait(4); const float v = t.dial.value(); worst = std::max(worst, (last - v) * way); last = v; } };
    for (int i = 0; i < 12; i++) { t.dial.turn(way); watch(pace); }
    const float want = t.dial.value();
    watch(6000);
    ok("the number never goes back while turning", worst < .5f && (last - first) * way > 0, t.at() + ", back by " + std::to_string(worst));
    ok("and ends where it was turned to", std::fabs(last - want) < 1 && std::fabs(t.house.devices[0].level - t.dial.home().devices[0].level) < 1.01f, t.at() + ": " + std::to_string(last) + " instead of " + std::to_string(want));
    t.honest("after turning");
  }
  for (int speeds : {2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 16, 24, 31, 50, 100, 255}) for (bool nearest : {false, true}) {  // every speed of a fan, one click at a time
    Device d = make(Type::fan, "Fan");
    d.step = 100.f / speeds; d.level = std::max(1.f, std::floor(d.step)); d.on = true;
    Test t(one({d}));
    t.house.nearest = nearest; t.wait(500);
    const int clicks = std::min(speeds, 100) - 1;
    int jumps = 0;
    for (int way : {1, -1}) for (int i = 1; i <= clicks; i++) {
      const float before = t.house.devices[0].level;
      bool failed = false;
      t.dial.turn(way);
      float shown = t.dial.current().level;
      for (int w = 0; w < 5500; w += 50) { t.wait(50); failed |= t.dial.failed(); if (const float v = t.dial.current().level; v != shown) { jumps++; shown = v; } }
      const int at = way > 0 ? 1 + i : 1 + clicks - i;
      t.tag = std::to_string(speeds) + " speeds, " + (way > 0 ? "up" : "down") + " to " + std::to_string(at) + (nearest ? ", to the nearest percent" : "");
      const float now = t.house.devices[0].level;
      ok("one click is one speed", std::fabs(now - at * 100.f / (clicks + 1)) < 1.01f && (now - before) * way > 0, t.at() + " from " + std::to_string(before) + " to " + std::to_string(now));
      ok("and the fan's answer counts", !failed && std::fabs(t.dial.current().level - now) < .01f, t.at() + " shows " + std::to_string(t.dial.current().level) + ", is " + std::to_string(now) + (failed ? ", no response" : ""));
    }
    if (speeds <= 100) ok("the number stays, once the dial knows how the fan rounds", jumps <= nearest, t.at() + ": " + std::to_string(jumps) + " jumps");
  }
  for (Type type : {Type::light, Type::speaker, Type::fan}) for (int after : {200, 900, 1500}) {  // someone else changes it right after you did
    Test t(one({make(type, "Thing")})); t.wait(500);
    t.tag = "after " + std::to_string(after);
    for (int i = 0; i < 3; i++) { t.dial.turn(1); t.wait(150); }
    t.wait(300 + after);
    t.house.change(0, [](Device& d) { d.level = 7; });
    t.wait(2300 - after);
    ok("a change from elsewhere shows within two seconds or so", std::fabs(t.dial.current().level - 7) < .6f, t.at() + " " + std::to_string(t.dial.current().level));
  }
  for (int n : {2, 3, 4}) for (uint32_t delay : {40, 150, 700}) for (uint32_t echo : {0, 250, 900}) {  // the same for pressing it several times in a row
    Test t(one({make(Type::light, "Lamp")}));
    t.house.delay = delay; t.house.echo = echo; t.wait(500);
    t.tag = std::to_string(n) + " presses, answers after " + std::to_string(delay) + " and " + std::to_string(echo);
    for (int i = 0; i < n; i++) { t.dial.press(); t.wait(130); }
    const bool want = t.dial.current().on; bool steady = true;
    for (int i = 0; i < 1500; i++) { t.wait(4); steady &= t.dial.current().on == want; }
    ok("quick presses don't flicker", steady && want == (n % 2 == 0) && t.house.devices[0].on == want, t.at());
  }
  {  // the weather on the clock
    for (const char* word : {"clear-night", "cloudy", "exceptional", "fog", "hail", "lightning", "lightning-rainy", "partlycloudy", "pouring", "rainy", "snowy", "snowy-rainy", "sunny", "windy", "windy-variant"})
      ok("every word Home Assistant has is known", skyOf(word) != Sky::none, word);
    ok("and others show no icon", skyOf("unknown") == Sky::none && skyOf("") == Sky::none);
    Test t(one({make(Type::light, "Lamp")}, false));
    auto pictures = [&](int ms) { int n = 0; for (int i = 0; i < ms; i += 8) { t.now += 8; t.house.tick(t.now); if (t.dial.tick(t.now)) { n++; t.screen.draw(t.dial); } } return n; };
    t.dial.sleep(); pictures(1500);
    ok("the clock alone stands still", pictures(1000) == 0);
    for (int clock : {0, 1}) for (int sky = 0; sky <= (int)Sky::alert; sky++) for (bool dark : {false, true}) for (float temp : {-40.f, -.3f, 7.f, 104.f, 999.f}) {
      Settings s = t.dial.settings(); s.clock = clock; t.dial.setSettings(s); t.dial.setClock(22, 58);
      t.tag = "sky " + std::to_string(sky) + " " + std::to_string((int)temp);
      t.dial.setWeather({(Sky)sky, dark, true, temp}); t.wait(40); t.layout();
    }
    std::vector<Canvas::Placed> texts;
    t.dial.setWeather({Sky::snowy, false, true, -.3f}); t.screen.canvas.placed = &texts; t.dial.draw(t.screen.canvas); t.screen.canvas.placed = nullptr;
    ok("just below zero is zero", texts.size() == 2 && texts[1].text == "0\u00B0", texts.empty() ? "" : texts.back().text);
    t.dial.setWeather({Sky::rainy, false, true, 54}); pictures(200);
    const long bands = t.screen.bands; const int n = pictures(2000);
    ok("rain falls at about 30 pictures a second", n >= 45 && n <= 62, std::to_string(n));
    ok("and only its part is drawn again", t.screen.bands - bands <= n * 11 * kBands / 15, std::to_string((t.screen.bands - bands) / (float)n));
    {  // all kinds, for long enough to see every part of them. What moves stays away from the arc around it.
      size_t shapes = 0, points = 0; bool clear = true; std::string where;
      std::vector<int> edge;
      for (int y = 0; y < kWide; y++) for (int x = 0; x < kWide; x++) if (std::hypot(x + .5f - kWide / 2.f, y + .5f - kWide / 2.f) / kSharp > 110) edge.push_back(y * kWide + x);
      t.house.change(0, [](Device& d) { d.on = false; }); t.wait(500);  // no arc
      for (int sky = 1; sky <= (int)Sky::alert; sky++) for (bool dark : {false, true}) {
        t.dial.setWeather({(Sky)sky, dark, true, 54}); t.wait(40);
        for (int i = 0; i < 200; i++) {
          t.wait(51); t.screen.draw(t.dial); shapes = std::max(shapes, t.screen.canvas.shapes()); points = std::max(points, t.screen.canvas.points());
          for (int e : edge) { const uint8_t* p = &t.screen.color[e * 3]; if (p[0] + p[1] + p[2] > 60) { clear = false; if (where.size() < 200) where += " sky " + std::to_string(sky) + " at " + std::to_string(e % kWide) + ", " + std::to_string(e / kWide); } }
        }
      }
      ok("nothing in the sky touches the edge", clear, where);
      ok("and the dial has room for all of it", shapes < 160 && points < 8000, std::to_string(shapes) + " " + std::to_string(points));
    }
    t.dial.setWeather({Sky::rainy, false, true, 54}); t.wait(500);
    Home other = t.dial.home(); other.rooms[0].name = "Den"; t.dial.setHome(other); t.wait(100);
    ok("a change in the home leaves the clock on", t.dial.screen() == S::idle, t.at());
    t.dial.setWeather({Sky::rainy, false, true, 54}); t.dial.press(); pictures(1500);
    ok("and neither does the weather once it wakes", t.dial.screen() == S::device && pictures(1000) == 0 && t.house.log.empty());
  }
  {  // rest, and a clock that has run for 49 days
    Test t(one({make(Type::light, "Lamp"), make(Type::shade, "Shade")}), UINT32_MAX - 5000);
    t.click(); t.wait(2000); ok("it works right before the counter starts over", std::fabs(t.house.devices[0].level - 51) < 1);
    t.wait(4000); t.click(); t.wait(2000); ok("and right after", std::fabs(t.house.devices[0].level - 52) < 1);
    t.wait(29000); ok("it rests after 30 seconds", t.dial.screen() == S::idle);
    t.dial.press(); t.wait(300); t.dial.swipe(1); t.wait(300);
    t.house.change(1, [](Device& d) { d.moving = 1; }); t.wait(40000);
    ok("but not while a shade is moving", t.dial.screen() == S::device);
  }
}

// Someone changes this dial's own favorites while it is on.
// Only what changed is painted, and that is always enough.
static void onlyChanges(const HomeFile& file) {
  std::mt19937 dice(7); auto roll = [&](int n) { return (int)(dice() % n); };
  long strips = 0, pictures = 0;
  for (int look : {0, 1, 2}) for (int color : {0, 6, kMulticolor}) {
    Test t(file); t.look(look); t.dial.choose(S::color, color);
    Screen part, whole; long wrong = 0;
    for (int i = 0; i < 260; i++) {
      const int what = roll(12);
      if (what < 6) t.dial.turn(roll(2) ? 1 : -1, true); else if (what == 6) t.dial.swipe(roll(2) ? 1 : -1); else if (what == 7) t.dial.press(); else if (what == 8 && !roll(3)) t.dial.hold(); else if (what == 9 && !roll(6)) t.dial.sleep(); else if (what == 10 && !roll(6)) t.dial.connected(roll(3), "Connecting");
      for (int k = roll(4); k >= 0; k--) {
        t.now += 16; t.house.tick(t.now); if (!t.dial.tick(t.now)) continue;
        whole.canvas.redrawAll(); const long was = part.bands; part.draw(t.dial); whole.draw(t.dial);
        strips += part.bands - was; pictures++;
        if (part.color != whole.color) wrong++;
      }
    }
    ok("a picture with only its changed strips painted is right", !wrong, "look " + std::to_string(look) + " color " + std::to_string(color) + ": " + std::to_string(wrong));
  }
  std::cout << "strips painted: " << strips / pictures << " of " << kBands << "\n";
}
static void ownFavorites() {
  const char* const rows = "light.a\tLamp\tDen\nlight.b\tSpot\tDen\nlight.c\tDesk\tAttic\ncover.s\tBlind\tAttic\nscene.m\tMorning\tDen\narea\tden\tDen\n";
  Picks picks{{"light.c", "light.a", "cover.s"}, true, readAreas(rows)};
  const auto home = [&] { return arrange(readRows(rows), {}, "", &picks); };
  HomeFile file; file.home = home();
  Test t(file);
  const auto change = [&](std::vector<std::string> list, bool rooms = true) {
    const std::string added = newest(picks.list, list);
    picks.list = std::move(list); picks.rooms = rooms;
    t.dial.setHome(home());
    if (!added.empty()) t.dial.showFavorite(favoritePage(t.dial.home(), added, picks));
    t.wait(500);
  };
  const auto on = [&](int room, const char* name) { return t.dial.screen() == S::device && t.dial.room() == room && t.dial.current().name == name; };
  t.wait(300); ok("it starts with the first favorite", on(0, "Desk"), t.at());
  change({"light.c", "light.a", "cover.s", "light.b"}); ok("a new favorite shows right away", on(0, "Spot"), t.at());
  change({"light.b", "light.c", "light.a", "cover.s"}); ok("and so does one that moved", on(0, "Spot") && t.dial.page() == 0, t.at());
  change({"light.c", "light.b", "light.a", "cover.s", "scene.m", "lights.den"}); ok("with several changes the same thing stays on", on(0, "Spot") && t.dial.page() == 1, t.at());
  change({"light.c", "light.a", "cover.s", "scene.m", "lights.den"}); ok("without it the dial shows another", t.dial.screen() == S::device && t.dial.room() == 0, t.at());
  t.open(1, 1); ok("(another room is open)", t.dial.room() == 1, t.at()); const std::string was = t.dial.current().name;
  change({"light.c", "cover.s", "scene.m", "lights.den"}); ok("removing one leaves the dial where it is", on(1, was.c_str()), t.at());
  change({"light.c", "light.b", "cover.s", "scene.m", "lights.den"}); ok("adding one goes to Favorites", on(0, "Spot"), t.at());
  t.dial.sleep(); t.wait(300); change({"light.a", "light.c", "light.b", "cover.s", "scene.m", "lights.den"}); ok("it doesn't wake the dial", t.dial.screen() == S::idle, t.at());
  t.dial.press(); t.wait(300);
  t.dial.hold(); t.wait(300); ok("every room is in the list", t.dial.rows().size() == 5, std::to_string(t.dial.rows().size())); t.dial.hold(); t.wait(300);
  t.open(2, 0); change({"lights.den", "scene.m"}, false); ok("without other rooms it goes back to Favorites", t.dial.room() == 0 && t.dial.screen() == S::device, t.at());
  t.dial.hold(); t.wait(300); const auto rows3 = t.dial.rows(); ok("and lists only those", rows3.size() == 3 && rows3[0].title == "Favorites" && rows3[1].title == "Timer" && rows3[2].title == "Settings", std::to_string(rows3.size()));
  t.dial.turn(1, true); t.dial.press(); t.wait(300); ok("the timer still opens", t.dial.screen() == S::timer); t.dial.hold(); t.wait(300); ok("and closes to its row", t.dial.screen() == S::rooms && t.dial.row() == 1);
  t.dial.turn(1, true); t.dial.press(); t.wait(300); ok("so do the settings", t.dial.screen() == S::settings); t.dial.hold(); t.wait(300); ok("and back", t.dial.screen() == S::rooms && t.dial.row() == 2);
  t.dial.turn(-2, true); t.dial.turn(-1, true); t.dial.press(); t.wait(400); ok("Favorites opens", t.dial.room() == 0 && t.dial.screen() == S::device, t.at());
  while (!t.dial.current().group) { t.dial.swipe(1); t.wait(300); }
  t.house.log.clear(); t.dial.press(); t.wait(600); ok("a whole room in Favorites controls every light there", count(t.house, Command::power) == 2, std::to_string(t.house.log.size()));
  Settings s = t.dial.settings(); s.wake = 2; t.dial.setSettings(s); t.dial.sleep(); t.wait(300); t.dial.press(); t.wait(300); ok("it can't wake to a room that isn't shown", t.dial.room() == 0, t.at());
  s.wake = 0; t.dial.setSettings(s);
  change({"light.c", "light.b", "light.a"}); t.open(0, 1); ok("(the second favorite is open)", on(0, "Spot"), t.at());
  change({}); ok("without favorites it goes to a room", t.dial.screen() == S::device && !t.dial.home().rooms[t.dial.room()].favorites, t.at());
  change({"light.a", "light.c", "light.b"}); ok("when they come back, so does the dial", on(0, "Spot") && t.dial.page() == 2, t.at());
  change({}); change({"light.a", "light.c"}); ok("also when that one isn't among them", on(0, "Lamp"), t.at());
  change({}); t.dial.swipe(1); t.wait(400); const int used = t.dial.room();
  change({"light.a", "light.c"}); ok("but not away from someone who used it since", t.dial.room() == used + 1, t.at());
  t.open(0, 0); change({}); t.dial.sleep(); t.wait(300); change({"light.a", "light.c"}); ok("a resting dial keeps resting", t.dial.screen() == S::idle, t.at());
  t.dial.press(); t.wait(300); ok("and wakes to Favorites", on(0, "Lamp"), t.at());
  t.layout();
}

static void mash(const std::string& path, int seconds, unsigned seed) {
  std::mt19937 rnd(seed);
  auto pick = [&](int n) { return (int)(rnd() % n); };
  const HomeFile file = loadHome(path);
  long gestures = 0;
  const auto start = std::chrono::steady_clock::now();
  while (std::chrono::steady_clock::now() - start < std::chrono::seconds(seconds)) {
    Test t(file);
    t.tag = path.substr(path.find_last_of('/') + 1);
    Settings s; s.look = pick(3); s.rest = pick(5); s.wake = pick(3); s.night = pick(3); s.color = pick(kColorCount);
    t.dial.setDark(pick(2));
    t.dial.setSettings(s);
    if (!pick(3)) { t.wait(100); t.dial.hold(); t.dial.turn(99, true); t.dial.turn(-1, true); t.dial.press(); for (int i = 0; i < 30; i++) t.dial.turn(-1, true); t.dial.press(); if (pick(2)) { t.dial.hold(); t.dial.hold(); } }  // a minute on the timer
    t.house.delay = pick(1500); t.house.livePosition = pick(2);
    for (int i = 0; i < 400; i++, gestures++) {
      switch (pick(16)) {
        case 0: case 1: case 2: { int n = pick(2) ? 1 : -1; for (int q = pick(20); q >= 0; q--) { t.dial.turn(n * (1 + pick(2))); t.wait(10 + pick(120)); } break; }
        case 3: t.dial.knobDown(); t.wait(pick(700)); t.dial.knobUp(); break;
        case 4: t.dial.swipe(pick(2) ? 1 : -1); break;
        case 5: t.dial.tapTop(); break;
        case 6: t.dial.tapLow(); break;
        case 7: t.dial.touchDown(pick(240), pick(240)); t.wait(pick(200)); t.dial.touchMove(pick(240), pick(240)); t.wait(pick(200)); t.dial.touchUp(); break;
        case 8: t.dial.press(); break;
        case 9: if (!pick(6)) { t.house.lose(); t.wait(pick(2000)); t.house.find(); } break;
        case 10: if (!t.house.devices.empty()) t.house.change(pick(t.house.devices.size()), [&](Device& d) { if (d.type != Type::shade) { d.on = pick(2); d.offline = !pick(5); } }); break;
        case 11: if (!pick(20)) t.house.restart(); break;
        case 12: { Home h = t.dial.home(); h.devices = t.house.devices; t.dial.setHome(h); break; }  // Home Assistant sends the list again
        case 13: if (!pick(4)) t.dial.setColors({(Rgb)pick(1 << 24), (Rgb)pick(1 << 24), (Rgb)pick(1 << 24)}); t.dial.setWeather({(Sky)pick(16), pick(2) == 0, pick(4) > 0, (float)pick(150) - 40}); break;
        case 14: {  // a push with a finger on the glass
          t.dial.touchDown(pick(240), pick(240)); t.wait(pick(150)); t.dial.knobDown(); t.wait(pick(300));
          const bool first = pick(2);
          if (first) t.dial.touchUp(); else t.dial.knobUp();
          t.wait(pick(150));
          if (first) t.dial.knobUp(); else t.dial.touchUp();
          break;
        }
        default: t.wait(pick(3000));
      }
      t.wait(pick(200));
      if (!pick(4)) t.screen.draw(t.dial);
    }
    for (int i = 0; i < 4; i++) t.house.tick(t.now += 1000);
    t.wait(25000);
    t.honest("after random presses");
    t.layout();
  }
  std::cout << path.substr(path.find_last_of('/') + 1) << ": " << gestures << " random gestures, seed " << seed << "\n";
}

int main(int argc, char** argv) {
  std::vector<std::string> homes;
  int seconds = 0;
  unsigned seed = std::random_device{}();
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--mash" && i + 1 < argc) seconds = std::atoi(argv[++i]); else if (std::string(argv[i]) == "--seed" && i + 1 < argc) seed = std::strtoul(argv[++i], nullptr, 10); else homes.push_back(argv[i]);
  if (seconds) for (auto& h : homes) mash(h, seconds, seed);
  else { for (auto& h : homes) { everyPage(h); settings(loadHome(h)); onlyChanges(loadHome(h)); } hardCases(); ownFavorites(); }
  for (auto& [what, where] : failures) { std::cout << "FAIL " << what << " x" << where.size() << ": "; for (size_t i = 0; i < std::min<size_t>(4, where.size()); i++) std::cout << (i ? "\n       " : "") << where[i]; std::cout << "\n"; }
  std::cout << checks - bad << " of " << checks << " passed\n";
  return bad ? 1 : 0;
}
