#!/usr/bin/env bash
# Mine Sudoku: rules, puzzle numbering and save packing, checked on the PC without a panel.
set -euo pipefail
cd "$(dirname "$0")"
. ../flags.sh
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
SRC=../../src/games/minesudoku
"${CXX:-c++}" -std=c++17 $FLAGS -O1 -I"$SRC" test_minesudoku.cpp "$SRC/minesudoku_save.cpp" -o "$OUT/test_minesudoku"
"$OUT/test_minesudoku"
