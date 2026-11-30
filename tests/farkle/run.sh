#!/usr/bin/env bash
# Farkle: scoring, the turn, the race to 10,000 and save packing, checked on the PC without a panel.
set -euo pipefail
cd "$(dirname "$0")"
. ../flags.sh
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
SRC=../../src/games/farkle
"${CXX:-c++}" -std=c++17 $FLAGS -O1 -I"$SRC" test_farkle.cpp "$SRC/farkle_save.cpp" -o "$OUT/test_farkle"
"$OUT/test_farkle"
