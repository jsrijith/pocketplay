#!/usr/bin/env bash
# Hashi: every bank puzzle has one solution reached by its level's reasoning, the rules, taps,
# flow and save packing, checked on the PC without a panel.
set -euo pipefail
cd "$(dirname "$0")"
. ../flags.sh
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
SRC=../../src/games/hashi
"${CXX:-c++}" -std=c++17 -O1 $FLAGS -I"$SRC" test_hashi.cpp "$SRC/hashi_save.cpp" -o "$OUT/test_hashi"
"$OUT/test_hashi"
