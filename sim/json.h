// Just enough JSON to read a home file.
#pragma once
#include <cstdlib>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

struct Json {
  enum Kind { null, boolean, number, string, array, object } kind = null;
  double num = 0;
  std::string str;
  std::vector<Json> list;
  std::vector<std::pair<std::string, Json>> items;  // keeps the order of the file

  const Json* find(const std::string& key) const { for (auto& [k, v] : items) if (k == key) return &v; return nullptr; }
  bool has(const std::string& key) const { auto j = find(key); return j && j->kind != null; }
  double get(const std::string& key, double other) const { auto j = find(key); return j && (j->kind == number || j->kind == boolean) ? j->num : other; }
  std::string get(const std::string& key, const std::string& other) const { auto j = find(key); return j && j->kind == string ? j->str : other; }

  static Json parse(const std::string& text) { size_t i = 0; Json j = read(text, i); space(text, i); if (i != text.size()) fail(i); return j; }

 private:
#ifdef __wasm__  // no exceptions there
  [[noreturn]] static void fail(size_t) { std::abort(); }
#else
  [[noreturn]] static void fail(size_t i) { throw std::runtime_error("The home file is not valid JSON near character " + std::to_string(i)); }
#endif
  static void space(const std::string& t, size_t& i) { while (i < t.size() && (t[i] == ' ' || t[i] == '\n' || t[i] == '\r' || t[i] == '\t')) i++; }
  static void utf8(std::string& s, unsigned c) {
    if (c < 0x80) s += (char)c;
    else if (c < 0x800) { s += (char)(0xC0 | c >> 6); s += (char)(0x80 | (c & 63)); }
    else if (c < 0x10000) { s += (char)(0xE0 | c >> 12); s += (char)(0x80 | (c >> 6 & 63)); s += (char)(0x80 | (c & 63)); }
    else { s += (char)(0xF0 | c >> 18); s += (char)(0x80 | (c >> 12 & 63)); s += (char)(0x80 | (c >> 6 & 63)); s += (char)(0x80 | (c & 63)); }
  }
  static std::string text(const std::string& t, size_t& i) {
    std::string s;
    for (i++; i < t.size() && t[i] != '"'; i++) {
      if (t[i] != '\\') { s += t[i]; continue; }
      if (++i >= t.size()) fail(i);
      switch (t[i]) {
        case 'n': s += '\n'; break;
        case 't': s += '\t'; break;
        case 'r': case 'b': case 'f': break;
        case 'u': {
          auto hex = [&] { if (i + 4 >= t.size()) fail(i); unsigned v = std::stoul(t.substr(i + 1, 4), nullptr, 16); i += 4; return v; };
          unsigned c = hex();
          if (c >= 0xD800 && c < 0xDC00 && i + 2 < t.size() && t[i + 1] == '\\' && t[i + 2] == 'u') { i += 2; c = 0x10000 + ((c - 0xD800) << 10) + (hex() - 0xDC00); }
          utf8(s, c);
          break;
        }
        default: s += t[i];
      }
    }
    if (i >= t.size()) fail(i);
    i++;
    return s;
  }
  static Json read(const std::string& t, size_t& i) {
    space(t, i);
    if (i >= t.size()) fail(i);
    Json j;
    auto word = [&](const char* w, Kind k, double n) { std::string s = w; if (t.compare(i, s.size(), s)) fail(i); i += s.size(); j.kind = k; j.num = n; };
    switch (t[i]) {
      case '{':
        j.kind = object; i++;
        for (space(t, i); i < t.size() && t[i] != '}'; space(t, i)) {
          if (t[i] == ',') { i++; continue; }
          if (t[i] != '"') fail(i);
          std::string key = text(t, i);
          space(t, i);
          if (i >= t.size() || t[i++] != ':') fail(i);
          Json value = read(t, i);
          j.items.emplace_back(std::move(key), std::move(value));
        }
        if (i++ >= t.size()) fail(i);
        break;
      case '[':
        j.kind = array; i++;
        for (space(t, i); i < t.size() && t[i] != ']'; space(t, i)) { if (t[i] == ',') { i++; continue; } j.list.push_back(read(t, i)); }
        if (i++ >= t.size()) fail(i);
        break;
      case '"': j.kind = string; j.str = text(t, i); break;
      case 't': word("true", boolean, 1); break;
      case 'f': word("false", boolean, 0); break;
      case 'n': word("null", null, 0); break;
      default: { const char* b = t.c_str() + i; char* e; j.num = std::strtod(b, &e); if (e == b) fail(i); j.kind = number; i += e - b; }
    }
    return j;
  }
};
