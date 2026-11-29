#!/usr/bin/env bash
# Dots and Boxes' rules and opponent (test_boxes.cpp, from davozola's CrossPlay fork,
# unchanged apart from its include), and PocketPlay's game, undo, saves and taps.
set -euo pipefail
cd "$(dirname "$0")"
. ../flags.sh
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
SRC=../../src/games/dotsandboxes
"${CXX:-c++}" -std=c++17 $FLAGS -O2 -I"$SRC" test_boxes.cpp -o "$OUT/test_boxes"
"$OUT/test_boxes"
"${CXX:-c++}" -std=c++17 $FLAGS -O2 -I"$SRC" test_dotsandboxes_game.cpp "$SRC/dotsandboxes_save.cpp" -o "$OUT/test_dotsandboxes_game"
"$OUT/test_dotsandboxes_game"
