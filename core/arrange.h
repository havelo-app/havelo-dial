// Turns Home Assistant's plain list of devices into rooms and pages.
// Every rule is general: nothing here knows about one particular home.
#pragma once
#include <string>
#include <vector>
#include "model.h"

namespace dial {

struct Listed {
  std::string entity, name, area, kind;  // kind is Home Assistant's device class, or a scene's icon
  bool offline = false, group = false, volume = false, favorite = false;
};

// One device per line, with tabs between: entity, name, area, kind, and letters for
// unavailable (u), a group (g), has a volume (v) and favorite (f).
std::vector<Listed> readRows(const std::string& text);
// The room the dial is in, from a line with "here", a tab and its name.
std::string readRoom(const std::string& text);

// Devices in "before" don't move or disappear only because they are offline right now.
Home arrange(const std::vector<Listed>& rows, const Home& before = {}, const std::string& here = "");

// The same text for two homes means the dial has nothing to change.
std::string describe(const Home&);

std::string shortName(const std::string& name, const std::string& room, Type type);

}  // namespace dial
