#!/bin/sh
# Tests the upload checks on a computer.
set -e
root=$(cd "$(dirname "$0")/../.." && pwd); out=$(mktemp -d); trap 'rm -rf "$out"' EXIT
c++ -std=c++17 -O2 -Wall -Wextra -fsanitize=address,undefined -I"$root/include" "$root/test/native/firmware_check_test.cpp" -o "$out/t"
"$out/t" "$@"
