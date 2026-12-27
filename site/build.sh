#!/bin/sh
# Makes dial.wasm, the working dial on the page. It needs Zig, or "pip install ziglang".
cd "$(dirname "$0")/.." || exit 1
zig=${ZIG:-$(command -v zig || echo "python3 -m ziglang")}
$zig c++ -target wasm32-wasi -mexec-model=reactor -std=c++20 -Oz -flto -fno-exceptions -fno-rtti -DHAVELO_SHARP=2 -Icore -Isim \
  site/dial.cpp core/canvas.cpp core/view.cpp core/dial.cpp core/weather.cpp core/assets.gen.cpp sim/house.cpp -Wl,--strip-all -o site/dial.wasm
