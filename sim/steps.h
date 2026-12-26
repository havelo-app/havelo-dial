// Plays written steps from a file in real time.
#pragma once
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>
#include "../core/steps.h"

using namespace dial;

// "1500 turn 3": the step starts 1.5 seconds after the one before it. Lines added to the file later are played too.
class LiveSteps {
 public:
  void open(const std::string& path) { path_ = path; }
  void look() {
    std::ifstream in(path_);
    if (!in) return;
    in.seekg(read_);
    for (std::string l; std::getline(in, l) && !in.eof();) { read_ = in.tellg(); if (!l.empty() && l[0] != '#') lines_.push_back(l); }
  }
  // Returns what "state" steps print, "end" after the last one, or a step it doesn't know.
  std::string play(uint32_t now, Dial& d) {
    if (!started_) { started_ = true; last_ = now; }
    if (next_ >= lines_.size()) { if (now - looked_ > 200) { looked_ = now; look(); } last_ = std::max(last_, next_ ? last_ : now); if (next_ >= lines_.size()) return ""; }
    const std::string& line = lines_[next_];
    const size_t space = line.find(' ');
    if (now - last_ < (uint32_t)std::atoi(line.c_str())) return "";
    last_ = now; next_++;
    return space == std::string::npos ? "" : step(line.substr(space + 1), d);
  }

 private:
  std::vector<std::string> lines_;
  size_t next_ = 0;
  uint32_t last_ = 0, looked_ = 0;
  std::string path_;
  std::streamoff read_ = 0;
  bool started_ = false;
};
