#!/usr/bin/env bash
# Knight's Tour: placing the knight, jumps, the hint, full tours on both sizes, a dead end and
# UNDO, the cells under a tap and save packing, checked on the PC without a panel.
set -euo pipefail
cd "$(dirname "$0")"
. ../flags.sh
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
SRC=../../src/games/knightstour
"${CXX:-c++}" -std=c++17 -O1 $FLAGS -I"$SRC" test_knightstour.cpp "$SRC/knightstour_save.cpp" -o "$OUT/test_knightstour"
"$OUT/test_knightstour"
