#!/usr/bin/env bash
# Patchwork Doodle: the shapes, the table, the die and save packing, checked on the PC without a panel.
set -euo pipefail
cd "$(dirname "$0")"
. ../flags.sh
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
SRC=../../src/games/patchworkdoodle
"${CXX:-c++}" -std=c++17 $FLAGS -I"$SRC" test_patchworkdoodle.cpp "$SRC/patchworkdoodle_save.cpp" -o "$OUT/test_patchworkdoodle"
"$OUT/test_patchworkdoodle"
