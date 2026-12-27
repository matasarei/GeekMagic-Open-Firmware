#!/bin/sh
# Tests the parts that need no clock. Usage: run.sh GOOD.bin... [-- OTHER_MODEL.bin...]
# The weather and settings tests need ArduinoJson, which the first `pio run` downloads.
set -e
root=$(cd "$(dirname "$0")/../.." && pwd); out=$(mktemp -d); trap 'rm -rf "$out"' EXIT
build() { name=$1; shift; c++ -std=c++17 -O2 -Wall -Wextra -fsanitize=address,undefined -I"$root/include" -isystem "$root/.pio/libdeps/esp12e/ArduinoJson/src" "$@" -o "$out/$name"; }
build data "$root/src/clock/ClockData.cpp" "$root/test/native/clock_data_test.cpp"
build feed -DSCREEN_FEED_TEST -I"$root/test/native/mock" -I"$root/lib/ClockFace" "$root/src/display/ScreenFeed.cpp" "$root/test/native/screen_feed_test.cpp"
build check "$root/test/native/firmware_check_test.cpp"
"$out/data"
"$out/feed"
"$out/check" "$@"
