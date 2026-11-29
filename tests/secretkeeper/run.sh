#!/usr/bin/env bash
# Secret Keeper's rules (test_insider.cpp, from CrossPlay's Insider, unchanged apart
# from its include) and PocketPlay's save.
set -euo pipefail
cd "$(dirname "$0")"
. ../flags.sh
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
SRC=../../src/games/secretkeeper
"${CXX:-c++}" -std=c++17 $FLAGS -O2 -I"$SRC" test_insider.cpp "$SRC/secretkeeper_rules.cpp" -o "$OUT/test_insider"
"$OUT/test_insider"
"${CXX:-c++}" -std=c++17 $FLAGS -O1 -I"$SRC" test_secretkeeper_save.cpp "$SRC/secretkeeper_save.cpp" \
  "$SRC/secretkeeper_rules.cpp" -o "$OUT/test_secretkeeper_save"
"$OUT/test_secretkeeper_save"
