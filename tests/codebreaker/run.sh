#!/usr/bin/env bash
# Code Breaker: the source's test of the scoring (repeats included) and whole games, then save
# packing, the record, and the slots, shapes and buttons under a tap, on the PC without a panel.
set -euo pipefail
cd "$(dirname "$0")"
. ../flags.sh
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
SRC=../../src/games/codebreaker
"${CXX:-c++}" -std=c++17 -O1 $FLAGS -I"$SRC" test_codebreaker_rules.cpp "$SRC/codebreaker_rules.cpp" -o "$OUT/test_codebreaker_rules"
"$OUT/test_codebreaker_rules"
"${CXX:-c++}" -std=c++17 -O1 $FLAGS -I"$SRC" test_codebreaker.cpp "$SRC/codebreaker_rules.cpp" "$SRC/codebreaker_save.cpp" -o "$OUT/test_codebreaker"
"$OUT/test_codebreaker"
