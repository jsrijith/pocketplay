#!/usr/bin/env bash
# Sensei Duel: the cards, a fair deal, turns, UNDO, the save and the turned layout, checked on the
# PC without a panel.
set -euo pipefail
cd "$(dirname "$0")"
. ../flags.sh
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
SRC=../../src/games/senseiduel
"${CXX:-c++}" -std=c++17 $FLAGS -O1 -I"$SRC" test_senseiduel.cpp "$SRC/senseiduel_save.cpp" -o "$OUT/test_senseiduel"
"$OUT/test_senseiduel"
