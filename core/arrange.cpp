#include "arrange.h"
#include "view.h"
#include <algorithm>
#include <map>
#include <set>

namespace dial {

static bool space(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }
static bool digit(char c) { return c >= '0' && c <= '9'; }

// Lower case without accents, to compare and sort names: "Émile" is "emile".
static std::string fold(const std::string& s) {
  static const char* const plain = "aaaaaaaceeeeiiiidnooooo*ouuuuypsaaaaaaaceeeeiiiidnooooo/ouuuuypy"  // U+00C0 to U+00FF
                                   "aaaaaaccccccccddddeeeeeeeeeegggggggghhhhiiiiiiiiiiiijjkkklllllllllinnnnnnnnnoooooooorrrrrrssssssssttttttuuuuuuuuuuuuwwyyyzzzzzzs";
  std::string out;
  for (size_t i = 0; i < s.size(); i++) {
    const unsigned char c = s[i];
    if (c >= 'A' && c <= 'Z') out += (char)(c + 32);
    else if (c >= 0xC3 && c <= 0xC5 && i + 1 < s.size()) out += plain[((c & 31) << 6 | (s[++i] & 63)) - 0xC0];
    else out += (char)c;
  }
  return out;
}

static std::vector<std::string> split(const std::string& s) {
  std::vector<std::string> out;
  for (size_t i = 0; i < s.size();) {
    while (i < s.size() && space(s[i])) i++;
    size_t j = i;
    while (j < s.size() && !space(s[j])) j++;
    if (j > i) out.push_back(s.substr(i, j - i));
    i = j;
  }
  return out;
}
static std::string join(const std::vector<std::string>& w, size_t from = 0) {
  std::string s;
  for (size_t i = from; i < w.size(); i++) s += (i > from ? " " : "") + w[i];
  return s;
}
static bool starts(const std::string& s, const char* with) { return s.rfind(with, 0) == 0; }

// "Lamp 2" comes before "Lamp 10".
static bool before(const std::string& x, const std::string& y) {
  const std::string a = fold(x), b = fold(y);
  size_t i = 0, j = 0;
  while (i < a.size() && j < b.size()) {
    if (digit(a[i]) && digit(b[j])) {
      size_t m = i, n = j;
      while (m < a.size() && digit(a[m])) m++;
      while (n < b.size() && digit(b[n])) n++;
      while (i < m - 1 && a[i] == '0') i++;
      while (j < n - 1 && b[j] == '0') j++;
      if (m - i != n - j) return m - i < n - j;
      for (; i < m; i++, j++) if (a[i] != b[j]) return a[i] < b[j];
      continue;
    }
    if (a[i] != b[j]) return (unsigned char)a[i] < (unsigned char)b[j];
    i++; j++;
  }
  return a.size() - i < b.size() - j;
}

static bool hasWord(const std::string& name, const char* word) {
  for (auto& w : split(fold(name))) if (w == word) return true;
  return false;
}

static const struct { const char* domain; Type type; const char* name; } kKinds[] = {
  {"light.", Type::light, "Light"}, {"cover.", Type::shade, "Shades"}, {"climate.", Type::climate, "Thermostat"},
  {"fan.", Type::fan, "Fan"}, {"media_player.", Type::speaker, "Speaker"}, {"scene.", Type::scenes, "Scene"}};

// "Kitchen Kitchen Shelf Lights" in Kitchen is "Shelf Lights", "Bedroom Radiator" in Main Bedroom is "Radiator".
std::string shortName(const std::string& name, const std::string& room, Type type) {
  if (room.empty()) return name;
  auto w = split(name);
  const auto r = split(fold(room));
  for (bool again = true; again;) {
    again = false;
    for (size_t i = 0; i < r.size(); i++) {
      const size_t n = r.size() - i;
      size_t k = 0;
      while (k < n && k < w.size() && fold(w[k]) == r[i + k]) k++;
      if (k < n) continue;
      w.erase(w.begin(), w.begin() + n);
      again = !w.empty();
      break;
    }
  }
  std::string s = join(w);
  for (const char* sign : {"-", "\u2013", ":", "\u00B7"}) if (starts(s, sign)) { s.erase(0, std::string(sign).size()); while (!s.empty() && space(s[0])) s.erase(0, 1); break; }
  if (s.empty()) {
    for (auto& k : kKinds) if (k.type == type && type != Type::scenes) return k.name;
    return name;
  }
  if (std::all_of(s.begin(), s.end(), [](char c) { return digit(c) || space(c) || c == '-'; })) return name;
  if (s[0] >= 'a' && s[0] <= 'z') s[0] -= 32;
  else if (s[0] == '\xC3' && s.size() > 1 && (unsigned char)s[1] >= 0xA0 && (unsigned char)s[1] != 0xB7 && (unsigned char)s[1] != 0xBF) s[1] -= 32;
  return s;
}

std::vector<Listed> readRows(const std::string& text) {
  std::vector<Listed> rows;
  for (size_t i = 0; i < text.size();) {
    size_t end = text.find('\n', i);
    if (end == std::string::npos) end = text.size();
    std::string part[5];
    int n = 0;
    for (size_t k = i; k < end; k++) {
      if (text[k] == '\t') { if (++n == 5) break; }
      else part[n] += text[k];
    }
    i = end + 1;
    if (part[0].find('.') == std::string::npos) continue;
    const auto flag = [&](char c) { return part[4].find(c) != std::string::npos; };
    rows.push_back({part[0], join(split(part[1])), join(split(part[2])), part[3], flag('u'), flag('g'), flag('v'), flag('f')});
    if (rows.back().name.empty()) rows.back().name = part[0];
  }
  return rows;
}

std::string readRoom(const std::string& text) {
  for (size_t i = 0; i < text.size();) {
    const size_t end = std::min(text.find('\n', i), text.size());
    if (text.compare(i, 5, "here\t") == 0) return join(split(text.substr(i + 5, end - i - 5)));
    i = end + 1;
  }
  return "";
}

std::map<std::string, std::string> readAreas(const std::string& text) {
  std::map<std::string, std::string> areas;
  for (size_t i = 0; i < text.size();) {
    const size_t end = std::min(text.find('\n', i), text.size()), tab = text.find('\t', i + 5);
    if (text.compare(i, 5, "area\t") == 0 && tab < end) areas[text.substr(i + 5, tab - i - 5)] = join(split(text.substr(tab + 1, end - tab - 1)));
    i = end + 1;
  }
  return areas;
}

// "lights.den" is every light in the room with the ID "den".
static const struct { const char* start; Page::Kind kind; Type type; } kWholeRooms[] = {{"lights.", Page::lights, Type::light}, {"shades.", Page::shades, Type::shade}};

static std::string areaOf(const std::string& entry, const char* start, const Picks& picks) {
  const auto at = picks.areas.find(entry.substr(std::string(start).size()));
  return at == picks.areas.end() ? "" : at->second;
}

// "Shelf Segment 3" is one piece of a light strip.
static bool isSegment(const std::string& name) {
  const auto w = split(fold(name));
  return w.size() > 2 && w[w.size() - 2] == "segment" && std::all_of(w.back().begin(), w.back().end(), digit);
}

Home arrange(const std::vector<Listed>& rows, const Home& old, const std::string& here, const Picks* mine) {
  const std::set<std::string> chosen = mine ? std::set<std::string>(mine->list.begin(), mine->list.end()) : std::set<std::string>();
  const auto liked = [&](const Listed& r) { return mine ? chosen.count(r.entity) > 0 : r.favorite; };
  struct Entry { const Listed* row; Type type; std::string name; bool offline; };
  std::set<std::string> known, thermostats;
  for (auto& d : old.devices) known.insert(d.id);
  std::vector<Entry> all;
  bool areas = false;
  for (auto& r : rows) for (auto& k : kKinds) if (starts(r.entity, k.domain)) {
    all.push_back({&r, k.type, "", r.offline && !known.count(r.entity)});
    areas |= !r.area.empty();
    if (k.type == Type::climate) thermostats.insert(r.area + "|" + r.name);
  }
  // Leave out what the dial makes itself, what isn't a lamp, shade, fan or speaker to people, and doubles.
  std::vector<Entry> keep;
  std::map<std::string, size_t> seen;
  for (auto& e : all) {
    const Listed& r = *e.row;
    if (liked(r)) { keep.push_back(e); continue; }  // someone asked for it by name
    if (e.type == Type::light && isSegment(r.name)) continue;
    if ((e.type == Type::light || e.type == Type::shade) && (r.group || starts(r.name, "All "))) continue;
    if (e.type == Type::shade && (r.kind == "door" || r.kind == "garage" || r.kind == "gate")) continue;
    if (e.type == Type::speaker) {
      if (e.offline || (r.area.empty() && areas)) continue;
      if (hasWord(r.name, "camera") || hasWord(r.name, "doorbell") || starts(r.name, "Home Assistant Voice")) continue;
      if (!r.volume && r.kind != "speaker" && r.kind != "tv" && r.kind != "receiver") continue;
    }
    if (e.type == Type::fan && thermostats.count(r.area + "|" + r.name)) continue;
    if (e.type == Type::fan && e.offline && fold(r.name).find("humidifier") != std::string::npos) continue;
    const auto [at, fresh] = seen.try_emplace(std::to_string((int)e.type) + "|" + r.area + "|" + fold(r.name), keep.size());
    if (fresh) { keep.push_back(e); continue; }
    const auto score = [](const Listed& x) { return !x.offline * 4 + x.volume * 2; };
    if (score(r) > score(*keep[at->second].row)) keep[at->second] = e;
  }

  std::vector<std::pair<std::string, std::vector<Entry>>> rooms;
  for (auto& e : keep) {
    const std::string room = !e.row->area.empty() ? e.row->area : areas ? "Other" : "Home";
    auto at = std::find_if(rooms.begin(), rooms.end(), [&](auto& r) { return r.first == room; });
    if (at == rooms.end()) at = rooms.insert(rooms.end(), {room, {}});
    at->second.push_back(e);
  }
  std::stable_sort(rooms.begin(), rooms.end(), [](auto& a, auto& b) { return (a.first == "Other") != (b.first == "Other") ? b.first == "Other" : before(a.first, b.first); });

  Home home;
  // The weather someone asked for, or else the one it already shows, or else the first by name that works.
  const Listed* sky = nullptr;
  const auto rank = [&](const Listed& r) { return r.favorite * 4 + !r.offline * 2 + (r.entity == old.weather); };
  for (auto& r : rows) if (starts(r.entity, "weather.") && (!sky || rank(r) > rank(*sky) || (rank(r) == rank(*sky) && r.entity < sky->entity))) sky = &r;
  if (sky) home.weather = sky->entity;
  std::map<std::string, Page> pageOf;
  std::map<std::string, int> sceneOf;
  for (auto& [name, list] : rooms) {
    if (std::all_of(list.begin(), list.end(), [](auto& e) { return e.offline; })) continue;
    std::map<std::string, int> times;
    for (auto& e : list) { e.name = shortName(e.row->name, e.row->area, e.type); times[fold(e.name)]++; }
    std::stable_sort(list.begin(), list.end(), [](auto& a, auto& b) { return before(a.name, b.name); });
    Room room;
    room.name = name;
    const int at = home.rooms.size();
    const auto live = [&](Type t) { return std::count_if(list.begin(), list.end(), [&](auto& e) { return e.type == t && !e.offline; }); };
    if (name != "Other" && live(Type::light) > 1) room.pages.push_back({Page::lights, at});
    if (name != "Other" && live(Type::shade) > 1) room.pages.push_back({Page::shades, at});
    // single devices of a kind first, then the long lists
    for (Type t : {Type::climate, Type::speaker, Type::fan, Type::light, Type::shade}) for (auto& e : list) {
      if (e.type != t) continue;
      Device d;
      d.id = e.row->entity;
      d.type = t;
      d.room = name;
      d.name = times[fold(e.name)] > 1 ? e.row->name : e.name;
      d.tv = e.row->kind == "tv";
      d.offline = e.row->offline;
      pageOf[d.id] = {Page::device, (int)home.devices.size()};
      room.pages.push_back(pageOf[d.id]);
      home.devices.push_back(d);
    }
    // "Movie Night Bright" and "Movie Night Dark" become "Bright" and "Dark"
    std::vector<std::vector<std::string>> scenes;
    std::vector<const Listed*> from;
    for (auto& e : list) if (e.type == Type::scenes) { scenes.push_back(split(e.name)); from.push_back(e.row); }
    size_t same = 0;
    if (scenes.size() > 1) while (std::all_of(scenes.begin(), scenes.end(), [&](auto& w) { return w.size() > same + 1 && w[same] == scenes[0][same]; })) same++;
    if (same < 2) same = 0;
    for (size_t i = 0; i < scenes.size(); i++) {
      room.scenes.push_back(home.scenes.size());
      sceneOf[from[i]->entity] = home.scenes.size();
      const std::string name = join(scenes[i], same);
      Icon icon = sceneIcon(from[i]->kind, name);
      if (icon == Icon::color) icon = sceneIcon("", from[i]->name);  // "Movie 1" and "Movie 2" are only "1" and "2" by now
      home.scenes.push_back({from[i]->entity, name, icon});
    }
    if (!scenes.empty()) room.pages.push_back({Page::scenes, at});
    home.rooms.push_back(std::move(room));
  }

  // Favorites come first: in the order someone chose, or else in the order of the rooms.
  Room picks;
  picks.name = "Favorites"; picks.favorites = true;
  if (mine) {
    std::set<std::string> done;
    for (auto& entry : mine->list) {
      if (!done.insert(entry).second) continue;
      if (const auto s = sceneOf.find(entry); s != sceneOf.end()) {
        if (picks.scenes.empty()) picks.pages.push_back({Page::scenes, 0});  // they share a page, where the first one is
        picks.scenes.push_back(s->second);
      } else if (const auto d = pageOf.find(entry); d != pageOf.end()) picks.pages.push_back(d->second);
      for (auto& w : kWholeRooms) if (starts(entry, w.start)) {
        const std::string room = areaOf(entry, w.start, *mine);
        for (int r = 0; r < (int)home.rooms.size(); r++) if (!room.empty() && home.rooms[r].name == room) {
          const auto& pages = home.rooms[r].pages;
          auto page = std::find_if(pages.begin(), pages.end(), [&](auto& p) { return p.kind == w.kind; });
          if (page != pages.end()) { picks.pages.push_back({w.kind, r + 1}); continue; }
          page = std::find_if(pages.begin(), pages.end(), [&](auto& p) { return p.kind == Page::device && home.devices[p.index].type == w.type; });
          if (page != pages.end() && !chosen.count(home.devices[page->index].id)) picks.pages.push_back(*page);  // the only one there
        }
      }
    }
  } else {
    std::set<std::string> favorite;
    for (auto& r : rows) if (r.favorite) favorite.insert(r.entity);
    for (size_t i = 0; i < home.devices.size(); i++) if (favorite.count(home.devices[i].id)) picks.pages.push_back({Page::device, (int)i});
    for (size_t i = 0; i < home.scenes.size(); i++) if (favorite.count(home.scenes[i].id)) picks.scenes.push_back(i);
    if (!picks.scenes.empty()) picks.pages.push_back({Page::scenes, 0});
  }
  if (!picks.pages.empty()) {
    for (auto& r : home.rooms) for (auto& p : r.pages) if (p.kind != Page::device) p.index++;
    home.rooms.insert(home.rooms.begin(), std::move(picks));
    home.alone = mine && !mine->rooms;
  }
  for (size_t i = 0; i < home.rooms.size(); i++) if (!here.empty() && !home.rooms[i].favorites && home.rooms[i].name == here) home.near = i;
  if (home.near > 0 && !home.rooms[0].favorites) home.start = home.near;
  return home;
}

std::vector<std::string> favoritesOf(const Home& h) {
  std::vector<std::string> list;
  if (h.rooms.empty() || !h.rooms[0].favorites) return list;
  for (auto& p : h.rooms[0].pages) {
    if (p.kind == Page::device) list.push_back(h.devices[p.index].id);
    if (p.kind == Page::scenes) for (int i : h.rooms[0].scenes) list.push_back(h.scenes[i].id);
  }
  return list;
}

int favoritePage(const Home& h, const std::string& entry, const Picks& picks) {
  if (h.rooms.empty() || !h.rooms[0].favorites) return -1;
  const Room& room = h.rooms[0];
  for (size_t i = 0; i < room.pages.size(); i++) {
    const Page& p = room.pages[i];
    if (p.kind == Page::device && h.devices[p.index].id == entry) return i;
    if (p.kind == Page::scenes && std::any_of(room.scenes.begin(), room.scenes.end(), [&](int s) { return h.scenes[s].id == entry; })) return i;
    for (auto& w : kWholeRooms) if (p.kind == w.kind && starts(entry, w.start) && h.rooms[p.index].name == areaOf(entry, w.start, picks)) return i;
  }
  return -1;
}

std::string newest(const std::vector<std::string>& before, const std::vector<std::string>& after) {
  size_t from = 0, x = before.size(), y = after.size();
  while (from < x && from < y && before[from] == after[from]) from++;
  while (x > from && y > from && before[x - 1] == after[y - 1]) x--, y--;
  if (x == from && y == from + 1) return after[from];  // one more
  if (x != y || x < from + 2) return "";
  const auto same = [&](size_t a, size_t b) { return std::equal(before.begin() + a, before.begin() + a + (x - from - 1), after.begin() + b); };
  if (after[from] == before[x - 1] && same(from, from + 1)) return after[from];      // moved up
  if (after[y - 1] == before[from] && same(from + 1, from)) return after[y - 1];     // moved down
  return "";
}

std::string wrongWith(const std::vector<std::string>& list) {
  size_t all = 0;
  for (auto& entry : list) {
    all += entry.size() + 1;
    const size_t dot = entry.find('.');
    const bool plain = std::all_of(entry.begin(), entry.end(), [](char c) { return (c >= 'a' && c <= 'z') || digit(c) || c == '_' || c == '.' || c == '-'; });
    if (!plain || dot == std::string::npos || dot == 0 || dot + 1 == entry.size() || entry.find('.', dot + 1) != std::string::npos) return "\"" + entry + "\" isn't an entity ID";
    const bool fits = std::any_of(std::begin(kKinds), std::end(kKinds), [&](auto& k) { return starts(entry, k.domain); }) || std::any_of(std::begin(kWholeRooms), std::end(kWholeRooms), [&](auto& w) { return starts(entry, w.start); });
    if (!fits) return "A dial can't show " + entry;
  }
  return all > kMostLetters ? "This list is too long" : "";
}

std::string describe(const Home& h) {
  std::string s;
  for (auto& r : h.rooms) {
    s += "# " + r.name + "\n";
    for (auto& p : r.pages) {
      if (p.kind == Page::device) s += h.devices[p.index].id + " = " + h.devices[p.index].name + "\n";
      else s += p.kind == Page::lights ? "all lights\n" : p.kind == Page::shades ? "all shades\n" : "scenes\n";
    }
    for (int i : r.scenes) s += h.scenes[i].id + " = " + h.scenes[i].name + (h.scenes[i].icon == Icon::color ? "" : " (icon " + std::to_string((int)h.scenes[i].icon) + ")") + "\n";
  }
  if (!h.weather.empty()) s += "# Clock\n" + h.weather + "\n";
  if (h.near >= 0) s += "# This room\n" + h.rooms[h.near].name + "\n";
  if (h.alone) s += "# Only Favorites\n";
  return s;
}

}  // namespace dial
