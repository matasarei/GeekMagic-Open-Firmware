#!/bin/sh
# Tests everything that draws, on a computer. It checks thousands of pictures for wrong memory access, jumps and brightness.
# Needs a C++ compiler, Python with Pillow for the test photos (PYTHON=...), and the libraries that the first `pio run` downloads.
set -e
cd "$(dirname "$0")"
C=../../lib/ClockFace; GFX="../../.pio/libdeps/esp12e/GFX Library for Arduino/src"
out=$(mktemp -d); trap 'rm -rf "$out"' EXIT

run() {      # run NAME SOURCES...: build and start one test, its output and result go to files
  name=$1; shift
  if c++ -std=c++17 -O1 -g -Wall -fsanitize=address,undefined -fno-sanitize-recover=undefined -I"$GFX" "$@" "${name}_test.cpp" -o "$out/$name" > "$out/$name.txt" 2>&1; then
    # shellcheck disable=SC2086
    if "$out/$name" $args >> "$out/$name.txt" 2>&1; then echo ok > "$out/$name.result"; fi
  fi
}

args=
run scene $C/scene.cpp $C/planet.cpp $C/unpack.cpp &
run matrix $C/matrix.cpp $C/unpack.cpp &
run fire $C/fire.cpp &
run planet $C/planet.cpp &
run life $C/life.cpp &
run message $C/message.cpp &
run aurora $C/aurora.cpp &
run lava $C/lava.cpp &
run galaxy $C/galaxy.cpp &
args=$(${PYTHON:-python3} make_photos.py "$out/photos")
run photo $C/photo.cpp &
wait

failed=0
for name in scene matrix fire planet life message aurora lava galaxy photo; do
  if [ -f "$out/$name.result" ]; then echo "ok      $name"; else echo "FAILED  $name"; failed=1; fi
  sed 's/^/        /' "$out/$name.txt"
done
exit $failed
