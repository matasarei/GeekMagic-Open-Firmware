#!/bin/sh
# Builds clock.wasm from the clock's own drawing code. Needs zig, for example: pip install ziglang, then ZIG="python3 -m ziglang" docs/build.sh
set -e
cd "$(dirname "$0")"
C=../lib/ClockFace
# shellcheck disable=SC2086
${ZIG:-zig} c++ -target wasm32-wasi -mexec-model=reactor -O2 -std=c++17 -fno-exceptions -fno-rtti -fvisibility=hidden \
  $C/scene.cpp $C/planet.cpp $C/unpack.cpp $C/galaxy.cpp $C/lava.cpp wasm.cpp -o clock.wasm -Wl,--export-dynamic -Wl,--strip-all
