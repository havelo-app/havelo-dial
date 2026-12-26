// Saves a picture as PNG.
#pragma once
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
#include <zlib.h>

inline bool savePng(const std::string& path, int w, int h, const std::vector<uint8_t>& rgb) {
  std::vector<uint8_t> raw;
  for (int y = 0; y < h; y++) { raw.push_back(0); raw.insert(raw.end(), rgb.begin() + y * w * 3, rgb.begin() + (y + 1) * w * 3); }
  uLongf size = compressBound(raw.size());
  std::vector<uint8_t> data(size);
  if (compress2(data.data(), &size, raw.data(), raw.size(), 6) != Z_OK) return false;
  FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) return false;
  auto word = [](std::vector<uint8_t>& v, uint32_t x) { for (int s = 24; s >= 0; s -= 8) v.push_back(x >> s); };
  auto chunk = [&](const char* name, const uint8_t* p, size_t n) {
    std::vector<uint8_t> b;
    word(b, n);
    b.insert(b.end(), name, name + 4);
    b.insert(b.end(), p, p + n);
    word(b, crc32(0, b.data() + 4, n + 4));
    std::fwrite(b.data(), 1, b.size(), f);
  };
  std::fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
  std::vector<uint8_t> head;
  word(head, w); word(head, h);
  for (uint8_t b : {8, 2, 0, 0, 0}) head.push_back(b);
  chunk("IHDR", head.data(), head.size());
  chunk("IDAT", data.data(), size);
  chunk("IEND", nullptr, 0);
  return std::fclose(f) == 0;
}
