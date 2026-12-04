#!/usr/bin/env bash
# Akari: every board has one solution, played through the rules and saved, as the source's test
# does; then taps, UNDO, the sizes, the cells under a tap and save packing, on the PC without a
# panel.
set -euo pipefail
cd "$(dirname "$0")"
. ../flags.sh
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
SRC=../../src/games/akari
"${CXX:-c++}" -std=c++17 -O1 $FLAGS -I"$SRC" test_akari.cpp "$SRC/akari_rules.cpp" "$SRC/akari_save.cpp" -o "$OUT/test_akari"
"$OUT/test_akari"
