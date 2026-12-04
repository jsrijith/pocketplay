#!/usr/bin/env bash
# Shikaku: every board has one solution, played through the rules and saved, as the source's test
# does; then taps, swipes, UNDO, the sizes, the cells under a tap and save packing, on the PC
# without a panel.
set -euo pipefail
cd "$(dirname "$0")"
. ../flags.sh
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
SRC=../../src/games/shikaku
"${CXX:-c++}" -std=c++17 -O1 $FLAGS -I"$SRC" test_shikaku.cpp "$SRC/shikaku_rules.cpp" "$SRC/shikaku_save.cpp" -o "$OUT/test_shikaku"
"$OUT/test_shikaku"
