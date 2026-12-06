#!/usr/bin/env bash
# Settler Dice: rolls, the build table, gold trades and save packing, checked on the PC
# without a panel.
set -euo pipefail
cd "$(dirname "$0")"
. ../flags.sh
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
SRC=../../src/games/settlerdice
"${CXX:-c++}" -std=c++17 $FLAGS -I"$SRC" test_settlerdice.cpp -o "$OUT/test_settlerdice"
"$OUT/test_settlerdice"
"${CXX:-c++}" -std=c++17 $FLAGS -I"$SRC" test_settlerdice_save.cpp "$SRC/settlerdice_save.cpp" -o "$OUT/test_settlerdice_save"
"$OUT/test_settlerdice_save"
