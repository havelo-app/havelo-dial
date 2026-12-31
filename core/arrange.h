// Turns Home Assistant's plain list of devices into rooms and pages.
// Every rule is general: nothing here knows about one particular home.
#pragma once
#include <map>
#include <string>
#include <vector>
#include "model.h"

namespace dial {

constexpr size_t kMostLetters = 3000;  // in someone's own list, as the dial has to keep it

struct Listed {
  std::string entity, name, area, kind;  // kind is Home Assistant's device class, or a scene's icon
  bool offline = false, group = false, volume = false, favorite = false;
};

// One device per line, with tabs between: entity, name, area, kind, and letters for
// unavailable (u), a group (g), has a volume (v) and favorite (f).
std::vector<Listed> readRows(const std::string& text);
// The room the dial is in, from a line with "here", a tab and its name.
std::string readRoom(const std::string& text);

// What someone chose for this dial, in order. It replaces the favorite labels.
struct Picks {
  std::vector<std::string> list;             // entities, or "lights." and "shades." with a room's ID for all of them
  bool rooms = true;                         // also show every room
  std::map<std::string, std::string> areas;  // the name of each room, by its ID
};
// The rooms and their IDs, from lines with "area", its ID and its name.
std::map<std::string, std::string> readAreas(const std::string& text);

// Devices in "before" don't move or disappear only because they are offline right now.
Home arrange(const std::vector<Listed>& rows, const Home& before = {}, const std::string& here = "", const Picks* picks = nullptr);

// The devices and scenes in Favorites, in order.
std::vector<std::string> favoritesOf(const Home&);
// The page of Favorites with this entry of a list, or -1.
int favoritePage(const Home&, const std::string& entry, const Picks&);
// The entry that was just added or moved, or nothing when more than that changed.
std::string newest(const std::vector<std::string>& before, const std::vector<std::string>& after);
// What's wrong with a list, in words for people, or nothing.
std::string wrongWith(const std::vector<std::string>& list);

// The same text for two homes means the dial has nothing to change.
std::string describe(const Home&);

std::string shortName(const std::string& name, const std::string& room, Type type);

}  // namespace dial
