#!/usr/bin/env bash
# 2048: rules and save packing, checked on the PC without a panel.
set -euo pipefail
cd "$(dirname "$0")"
. ../flags.sh
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
SRC=../../src/games/game2048
"${CXX:-c++}" -std=c++17 $FLAGS -I"$SRC" test_game2048.cpp "$SRC/game2048_save.cpp" -o "$OUT/test_game2048"
"$OUT/test_game2048"
