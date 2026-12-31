// The dial in a window on a Mac: knob, display, glow, mouse, trackpad and keys.
#pragma once
#include <SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>
#include "dial.h"
#include "image.h"
#include "screen.h"

namespace window {
using namespace dial;

constexpr int kWidth = 760, kHeight = 760;
constexpr float kCx = 380, kCy = 380, kKnob = 300, kHole = 256, kGlass = 250;  // same proportions as the design

struct Pictures { SDL_Texture *body, *ticks, *glow[5], *glass; };

inline SDL_Texture* paint(SDL_Renderer* r, int size, SDL_BlendMode mode, auto pixel) {
  std::vector<uint32_t> px(size * size);
  for (int y = 0; y < size; y++) for (int x = 0; x < size; x++) px[y * size + x] = pixel(x + .5f, y + .5f);
  SDL_Texture* t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, size, size);
  SDL_UpdateTexture(t, nullptr, px.data(), size * 4);
  SDL_SetTextureBlendMode(t, mode);
  return t;
}
inline uint32_t argb(float a, uint32_t rgb) { return (uint32_t)std::lround(clampf(a, 0, 1) * 255) << 24 | rgb; }

inline Pictures makePictures(SDL_Renderer* r, float scale) {
  const int knob = std::lround(kKnob * 2 * scale), wide = std::lround(kWidth * scale);
  Pictures p;
  // The knob with a hole for the display, so the picture under it gets round edges.
  p.body = paint(r, knob, SDL_BLENDMODE_BLEND, [&](float x, float y) {
    float d = std::hypot(x - knob / 2.f, y - knob / 2.f), out = clampf(kKnob * scale - d + .5f, 0, 1), rim = clampf(d - kHole * scale + .5f, 0, 1), glass = clampf(d - kGlass * scale + .5f, 0, 1);
    return argb(out * glass, mix(0x000000, 0x282a2c, rim));
  });
  p.ticks = paint(r, knob, SDL_BLENDMODE_BLEND, [&](float x, float y) {
    float dx = x - knob / 2.f, dy = y - knob / 2.f, d = std::hypot(dx, dy) / scale, a = std::atan2(dy, dx) / (2 * kPi) * 48;
    float off = std::fabs(a - std::round(a)) / 48 * 2 * kPi * d;
    return argb(std::min(clampf((1.5f - off) * scale + .5f, 0, 1), clampf((7 - std::fabs(d - 282)) * scale + .5f, 0, 1)), 0x5f6368);
  });
  for (int i = 0; i < 5; i++) p.glow[i] = paint(r, wide, SDL_BLENDMODE_ADD, [&](float x, float y) {  // each light reaches as far as the next ones
    float d = std::hypot(x - wide / 2.f, y - wide / 2.f) / scale, t = clampf((d - kKnob) / (kCx - kKnob), 0, 1);
    float away = std::fabs(std::remainder(std::atan2(x - wide / 2.f, wide / 2.f - y) / kRad - (36 + 72 * i), 360.f));
    return argb(.75f * std::pow(1 - t, 2.6f) * clampf(1 - away / 72, 0, 1), 0xffffff);
  });
  p.glass = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, kSize, kSize);
  SDL_SetTextureBlendMode(p.glass, SDL_BLENDMODE_BLEND);
  return p;
}

class Window {
 public:
  // An empty answer means it worked.
  std::string open(bool hidden = false, const char* title = "havelo-dial, pretend devices") {
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "best");
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
    if (SDL_Init(SDL_INIT_VIDEO)) return SDL_GetError();
    SDL_Window* w = SDL_CreateWindow((std::string(title) + "   scroll: turn   space: press   hold space: rooms").c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, kWidth, kHeight, SDL_WINDOW_ALLOW_HIGHDPI | (hidden ? SDL_WINDOW_HIDDEN : 0));
    r_ = w ? SDL_CreateRenderer(w, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC) : nullptr;
    if (!r_) return SDL_GetError();
    SDL_GetRendererOutputSize(r_, &pw_, &ph_);
    scale_ = pw_ / (float)kWidth;
    pic_ = makePictures(r_, scale_);
    return "";
  }

  // Passes the mouse and keys on. False when the window was closed.
  bool input(Dial& dial) {
    bool open = true;
    for (SDL_Event e; SDL_PollEvent(&e);) {
      if (e.type == SDL_QUIT) open = false;
      if (e.type == SDL_WINDOWEVENT) { stale_ = true; slow_ = false; }  // maybe it isn't covered anymore
      if (e.type == SDL_KEYDOWN) {
        const auto k = e.key.keysym.sym;
        if (k == SDLK_ESCAPE) open = false;
        if (k == SDLK_RIGHT || k == SDLK_UP) dial.turn(1);
        if (k == SDLK_LEFT || k == SDLK_DOWN) dial.turn(-1);
        if ((k == SDLK_SPACE || k == SDLK_RETURN) && !e.key.repeat) dial.knobDown();
      }
      if (e.type == SDL_KEYUP && (e.key.keysym.sym == SDLK_SPACE || e.key.keysym.sym == SDLK_RETURN)) dial.knobUp();
      if (e.type == SDL_MOUSEWHEEL) {
        wheel_ += (e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1 : 1) * (e.wheel.preciseY + e.wheel.preciseX);
        const int n = std::clamp((int)wheel_, -3, 3);
        if (n) { wheel_ -= (int)wheel_; dial.turn(n); }
      }
      if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
        const float d = std::hypot(e.button.x - kCx, e.button.y - kCy);
        if (d < kGlass) { grab_ = onGlass; dial.touchDown(toGlass(e.button.x, kCx), toGlass(e.button.y, kCy)); }
        else if (d < kKnob) { grab_ = onRim; rimMoved_ = false; rimLeft_ = 0; rimAngle_ = angle(e.button.x, e.button.y); }
      }
      if (e.type == SDL_MOUSEMOTION && grab_ == onGlass) dial.touchMove(toGlass(e.motion.x, kCx), toGlass(e.motion.y, kCy));
      if (e.type == SDL_MOUSEMOTION && grab_ == onRim) {
        const float a = angle(e.motion.x, e.motion.y);
        float by = a - rimAngle_;
        if (by > 180) by -= 360;
        if (by < -180) by += 360;
        rimAngle_ = a; rimLeft_ += by;
        const int n = (int)(rimLeft_ / 15);
        if (n) { rimLeft_ -= n * 15; rimMoved_ = true; dial.turn(n); }
      }
      if (e.type == SDL_MOUSEBUTTONUP) {
        if (grab_ == onGlass) dial.touchUp();
        if (grab_ == onRim && !rimMoved_) dial.press();
        grab_ = nothing;
      }
    }
    return open;
  }

  // Shows the display, or only the knob and glow when the display hasn't changed.
  void show(const Dial& dial, const Screen* changed) {
    if (changed) {
      std::vector<uint8_t> round(kSize * kSize * 4);  // the display is a circle
      for (int i = 0; i < kSize * kSize; i++) {
        std::copy_n(&changed->color[i * 3], 3, &round[i * 4]);
        round[i * 4 + 3] = std::hypot(i % kSize - 119.5f, i / kSize - 119.5f) < 121 ? 255 : 0;
      }
      SDL_UpdateTexture(pic_.glass, nullptr, round.data(), kSize * 4);
    }
    const Glow g = dial.glow();
    std::array<long, 22> look = {std::lround(dial.backlight() * 10), std::lround(dial.knobAngle() * 10)};
    for (int i = 0; i < 5; i++) {
      const Rgb c = lightOf(g, i);
      const float to[4] = {(float)(c >> 16 & 255), (float)(c >> 8 & 255), (float)(c & 255), g.strength * clampf(g.lit - i, 0, 1) * 255};
      for (int k = 0; k < 4; k++) { glow_[i][k] += (to[k] - glow_[i][k]) * .12f; look[2 + i * 4 + k] = std::lround(glow_[i][k]); }
    }
    stale_ = stale_ || changed || look != look_;
    look_ = look;
    SDL_SetRenderDrawColor(r_, 0x13, 0x13, 0x14, 255);
    SDL_RenderClear(r_);
    for (int i = 0; i < 5; i++) {
      SDL_SetTextureColorMod(pic_.glow[i], glow_[i][0], glow_[i][1], glow_[i][2]);
      SDL_SetTextureAlphaMod(pic_.glow[i], std::lround(glow_[i][3]));
      SDL_RenderCopy(r_, pic_.glow[i], nullptr, nullptr);
    }
    auto square = [&](float half) { return SDL_FRect{(kCx - half) * scale_, (kCy - half) * scale_, half * 2 * scale_, half * 2 * scale_}; };
    const SDL_FRect face = square(kGlass), knob = square(kKnob);
    SDL_SetTextureColorMod(pic_.glass, 255 * (20 + dial.backlight() * .8f) / 100, 255 * (20 + dial.backlight() * .8f) / 100, 255 * (20 + dial.backlight() * .8f) / 100);
    SDL_RenderCopyF(r_, pic_.glass, nullptr, &face);
    SDL_RenderCopyF(r_, pic_.body, nullptr, &knob);
    SDL_RenderCopyExF(r_, pic_.ticks, nullptr, &knob, dial.knobAngle(), nullptr, SDL_FLIP_NONE);
  }
  // A covered window can take a second to accept a picture. Only send new ones, and after a slow one
  // skip the rest of an animation, so the connection keeps going.
  void present() {
    const uint32_t start = SDL_GetTicks();
    if (!stale_ || (slow_ && start - shown_ < 3000)) return SDL_Delay(4);
    SDL_RenderPresent(r_);
    stale_ = false;
    shown_ = SDL_GetTicks();
    slow_ = shown_ - start > 300;
  }
  bool save(const std::string& path) {
    std::vector<uint8_t> px(pw_ * ph_ * 3);
    SDL_RenderReadPixels(r_, nullptr, SDL_PIXELFORMAT_RGB24, px.data(), pw_ * 3);
    return savePng(path, pw_, ph_, px);
  }

 private:
  SDL_Renderer* r_ = nullptr;
  Pictures pic_{};
  int pw_ = 0, ph_ = 0;
  float scale_ = 1, rimAngle_ = 0, rimLeft_ = 0, wheel_ = 0, glow_[5][4] = {};
  enum { nothing, onGlass, onRim } grab_ = nothing;
  bool rimMoved_ = false, stale_ = true, slow_ = false;
  uint32_t shown_ = 0;
  std::array<long, 22> look_{};
  static float angle(int x, int y) { return std::atan2(y - kCy, x - kCx) / kRad; }
  static float toGlass(int v, float c) { return (v - c) / (kGlass * 2) * kSize + kSize / 2.f; }
};

}  // namespace window
