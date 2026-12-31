// Checks how a list of devices becomes rooms.   arrange-test            the checks
//                                               arrange-test list.txt   prints the rooms of a list
#include <fstream>
#include <iostream>
#include <sstream>
#include "arrange.h"
#include "view.h"
using namespace dial;

static int passed = 0, failed = 0;
static void ok(const char* what, bool good, const std::string& detail = "") {
  (good ? passed : failed)++;
  if (!good) std::cout << "FAIL " << what << "\n" << detail << "\n";
}
static void is(const char* what, const std::string& rows, const std::string& want, const Home& before = {}, const Picks* picks = nullptr) {
  const std::string got = describe(arrange(readRows(rows), before, readRoom(rows), picks));
  ok(what, got == want, "--- got\n" + got + "--- wanted\n" + want);
}

static std::string with(Icon i) { return " (icon " + std::to_string((int)i) + ")"; }

int main(int argc, char** argv) {
  if (argc > 1) {
    std::ifstream in(argv[1]);
    std::stringstream s; s << in.rdbuf();
    std::cout << describe(arrange(readRows(s.str())));
    return 0;
  }
  is("room names are dropped", "light.a\tKitchen Shelf\tKitchen\t\t\nlight.b\tkitchen Kitchen island lamp\tKitchen\t\t\nclimate.n\tBedroom Radiator\tMain Bedroom\t\t\nclimate.o\tOffice\tOffice\t\t",
     "# Kitchen\nall lights\nlight.b = Island lamp\nlight.a = Shelf\n# Main Bedroom\nclimate.n = Radiator\n# Office\nclimate.o = Thermostat\n");
  is("numbers sort like numbers, accents like letters", "light.a\tLamp 10\tDen\nlight.b\tLamp 2\tDen\nlight.c\t\u00C9clair\tDen\nlight.d\tFlood\tDen", "# Den\nall lights\nlight.c = \u00C9clair\nlight.d = Flood\nlight.b = Lamp 2\nlight.a = Lamp 10\n");
  is("devices without a room come last, players without one are left out", "light.a\tAlley\t\t\t\nmedia_player.x\tTV\t\ttv\tv\nlight.z\tLamp\tZen Den", "# Zen Den\nlight.z = Lamp\n# Other\nlight.a = Alley\n");
  is("a home without rooms is one room", "light.a\tAlley\nmedia_player.x\tTV\t\ttv\tv", "# Home\nmedia_player.x = TV\nlight.a = Alley\n");
  is("groups, segments, gates and extra fans are left out",
     "light.g\tDen Lights\tDen\t\tg\nlight.all\tAll Lamps\tDen\nlight.s\tStrip\tDen\nlight.s1\tStrip Segment 1\tDen\ncover.g\tGate\tDen\tgate\ncover.b\tBlind\tDen\tblind\nclimate.t\tHeat\tDen\nfan.t\tHeat\tDen\nmedia_player.c\tDoor Camera\tDen\tspeaker\tv\nmedia_player.n\tBox\tDen",
     "# Den\nclimate.t = Heat\nlight.s = Strip\ncover.b = Blind\n");
  is("a favorite is never left out", "light.s1\tStrip Segment 1\tDen\t\tf\nlight.s2\tStrip Segment 2\tDen\ncover.g\tGate\tDen\tgate\tf", "# Favorites\nlight.s1 = Strip Segment 1\ncover.g = Gate\n# Den\nlight.s1 = Strip Segment 1\ncover.g = Gate\n");
  is("a device listed twice shows once", "media_player.a\tPod\tDen\tspeaker\nmedia_player.b\tPod\tDen\tspeaker\tv", "# Den\nmedia_player.b = Pod\n");
  is("two names that end up the same stay apart", "light.a\tDen Lamp\tDen\nfan.a\tLamp\tDen", "# Den\nfan.a = Lamp\nlight.a = Den Lamp\n");
  is("scenes lose the words they share", "scene.a\tDen Movie Night Bright\tDen\nscene.b\tDen Movie Night Dark\tDen", "# Den\nscenes\nscene.a = Bright" + with(Icon::sun) + "\nscene.b = Dark" + with(Icon::moon) + "\n");
  is("favorites come first", "light.a\tLamp\tDen\t\tf\nlight.b\tSpot\tDen\nscene.a\tMovie\tDen\t\tf", std::string("# Favorites\nlight.a = Lamp\nscenes\nscene.a = Movie") + with(Icon::movie) + "\n# Den\nall lights\nlight.a = Lamp\nlight.b = Spot\nscenes\nscene.a = Movie" + with(Icon::movie) + "\n");
  const std::string on = "media_player.a\tPod\tDen\tspeaker\tv\nlight.a\tLamp\tAttic", off = "media_player.a\tPod\tDen\tspeaker\tuv\nlight.a\tLamp\tAttic\t\tu", want = "# Attic\nlight.a = Lamp\n# Den\nmedia_player.a = Pod\n";
  is("offline things are left out at first", off, "");
  is("but don't disappear once they were there", off, want, arrange(readRows(on)));
  is("nothing at all is fine", "", "");
  const std::string lamp = "light.a\tLamp\tDen\n", den = "# Den\nlight.a = Lamp\n";
  is("the weather goes on the clock, not in a room", lamp + "weather.b\tAirport\nweather.a\tHome\tDen", den + "# Clock\nweather.a\n");
  is("weather that works comes first", lamp + "weather.a\tHome\t\t\tu\nweather.b\tAirport", den + "# Clock\nweather.b\n");
  is("a favorite weather wins, and isn't in Favorites", lamp + "weather.a\tHome\nweather.b\tAirport\t\t\tuf", den + "# Clock\nweather.b\n");
  Home had; had.weather = "weather.b";
  is("it keeps the weather it shows", lamp + "weather.a\tHome\nweather.b\tAirport", den + "# Clock\nweather.b\n", had);
  is("until that stops working", lamp + "weather.a\tHome\nweather.b\tAirport\t\t\tu", den + "# Clock\nweather.a\n", had);
  const std::string two = "light.a\tLamp\tAttic\nlight.b\tDesk\tDen\n", both = "# Attic\nlight.a = Lamp\n# Den\nlight.b = Desk\n";
  is("the dial knows its own room", two + "here\tDen", both + "# This room\nDen\n");
  is("or doesn't have one", two + "here\t", both);
  is("or it has nothing to show there", two + "here\tGarage", both);
  ok("a dial with a room starts there", arrange(readRows(two), {}, "Den").start == 1 && arrange(readRows(two)).start == 0);
  const std::string liked = "light.a\tLamp\tAttic\t\tf\nlight.b\tDesk\tDen\n";
  ok("but in Favorites if there are any", arrange(readRows(liked), {}, "Den").start == 0 && arrange(readRows(liked), {}, "Den").near == 2);
  auto icon = [](const char* row) { return arrange(readRows(row)).scenes[0].icon; };
  ok("a scene has its icon from Home Assistant", icon("scene.a\tEvening\tDen\tmdi:movie-open") == Icon::movie && icon("scene.a\tMovie\tDen\tmdi:weather-sunny") == Icon::sun);
  ok("or one that fits its name", icon("scene.a\tMOVIE night\tDen") == Icon::movie && icon("scene.a\tGood-Night\tDen\tmdi:flower") == Icon::moon && icon("scene.a\tAll off\tDen") == Icon::power);
  ok("or the usual one", icon("scene.a\tScenery\tDen") == Icon::color && icon("scene.a\t\u00C9t\u00E9\tDen\tmdi:") == Icon::color && icon("scene.a\tMovies2night\tDen") != Icon::color);
  ok("shortened names keep theirs", icon("scene.a\tMovie Night 1\tDen\nscene.b\tMovie Night 2\tDen") == Icon::movie);
  is("broken lines are ignored", "\n\t\t\nhello\nlight.\n\xff\xfe\tx\nswitch.a\tPlug\tDen\n", "# Home\nlight. = light.\n");
  const Home h = arrange(readRows("light.a\tLamp\tDen\t\tf\nlight.b\tSpot\tDen\nlight.c\tDesk\tAttic\nlight.d\tWall\tAttic"));
  bool right = true;
  for (size_t r = 0; r < h.rooms.size(); r++) for (auto& p : h.rooms[r].pages) right &= p.kind == Page::device ? p.index < (int)h.devices.size() : p.index == (int)r;
  ok("whole-room pages know their room", right && h.rooms.size() == 3);

  // A list someone made for this dial
  const std::string home = "light.a\tLamp\tDen\t\tf\nlight.b\tSpot\tDen\nlight.c\tDesk\tAttic\ncover.s\tBlind\tAttic\ncover.g\tGate\tAttic\tgate\nscene.m\tMorning\tDen\nscene.n\tNoon\tAttic\nweather.w\tAirport\t\t\tf\narea\tden_1\tDen\narea\tattic\tAttic\narea\thall\tHall\n";
  auto mine = [&](std::vector<std::string> list, bool rooms = true) { return Picks{std::move(list), rooms, readAreas(home)}; };
  const std::string morning = "scene.m = Morning" + with(sceneIcon("", "Morning")) + "\n";
  const std::string rest = "# Attic\nlight.c = Desk\ncover.s = Blind\nscenes\nscene.n = Noon\n# Den\nall lights\nlight.a = Lamp\nlight.b = Spot\nscenes\n" + morning + "# Clock\nweather.w\n";
  auto own = [&](const char* what, const Picks& p, const std::string& favorites, const std::string& after = "") {
    const std::string got = describe(arrange(readRows(home), {}, "", &p)), want = favorites + rest + after;
    ok(what, got == want, "--- got\n" + got + "--- wanted\n" + want);
  };
  own("a list decides the order, not the labels", mine({"light.c", "light.b"}), "# Favorites\nlight.c = Desk\nlight.b = Spot\n");
  own("scenes share a page, where the first one is", mine({"scene.n", "light.b", "scene.m"}), "# Favorites\nscenes\nlight.b = Spot\nscene.n = Noon\n" + morning);
  own("a whole room can be in it, or the only light there", mine({"lights.den_1", "lights.attic", "shades.attic", "lights.hall", "lights.none"}), "# Favorites\nall lights\nlight.c = Desk\ncover.s = Blind\n");
  own("nothing shows twice, and what's gone is left out", mine({"light.b", "light.b", "light.gone"}), "# Favorites\nlight.b = Spot\n");
  own("without other rooms", mine({"lights.den_1"}, false), "# Favorites\nall lights\n", "# Only Favorites\n");
  own("an empty list has no Favorites, but every room", mine({}, false), "");
  own("and so does one with nothing left", mine({"light.gone"}, false), "");
  { const Picks p = mine({"cover.g"}); const Home g = arrange(readRows(home), {}, "", &p); ok("a list can bring back a gate", describe(g).find("# Favorites\ncover.g = Gate\n# Attic\n") == 0, describe(g)); }
  { const Picks p = mine({"scene.n", "lights.den_1", "light.c", "scene.m"}); const Home g = arrange(readRows(home), {}, "", &p);
    ok("every entry has its page", favoritePage(g, "scene.m", p) == 0 && favoritePage(g, "scene.n", p) == 0 && favoritePage(g, "lights.den_1", p) == 1 && favoritePage(g, "light.c", p) == 2 && favoritePage(g, "light.a", p) == -1 && favoritePage(g, "lights.attic", p) == -1);
    bool fits = true; for (size_t r = 1; r < g.rooms.size(); r++) for (auto& x : g.rooms[r].pages) fits &= x.kind == Page::device || x.index == (int)r;
    ok("a whole room in Favorites knows its room", fits && g.rooms[g.rooms[0].pages[1].index].name == "Den"); }
  ok("labels make a list too", favoritesOf(arrange(readRows(home))) == std::vector<std::string>{"light.a"} && favoritesOf(arrange(readRows("light.a\tLamp\tDen"))).empty());
  using L = std::vector<std::string>;
  ok("it knows what was added", newest({"a", "b"}, {"a", "c", "b"}) == "c" && newest({}, {"a"}) == "a" && newest({"a"}, {"a", "b"}) == "b");
  ok("and what was moved", newest(L{"a", "b", "c", "d"}, {"a", "d", "b", "c"}) == "d" && newest(L{"a", "b", "c", "d"}, {"b", "c", "a", "d"}) == "a" && newest(L{"a", "b"}, {"b", "a"}) == "b");
  ok("but not when it's something else", newest({"a", "b"}, {"a"}).empty() && newest({"a"}, {"a"}).empty() && newest({}, {"a", "b"}).empty() && newest(L{"a", "b", "c"}, {"c", "b", "a"}).empty() && newest(L{"a", "b"}, {"c", "d"}).empty());
  ok("a list can be wrong", wrongWith({"light.a", "lights.den", "scene.x_2"}).empty() && wrongWith({"switch.a"}) == "A dial can't show switch.a" && !wrongWith({"lamp"}).empty() && !wrongWith({"light."}).empty() && !wrongWith({"light.a b"}).empty() && !wrongWith({"light.a\n"}).empty() && !wrongWith({""}).empty() && !wrongWith(L(200, "light.something_long")).empty());
  std::cout << passed << " of " << passed + failed << " passed\n";
  return failed > 0;
}
