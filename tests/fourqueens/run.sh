#!/usr/bin/env bash
# Four Queens' rules and its saves, checked on the PC without a panel.
set -euo pipefail
cd "$(dirname "$0")"
. ../flags.sh
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
SRC=../../src/games/fourqueens
"${CXX:-c++}" -std=c++17 $FLAGS -I"$SRC" test_fourqueens.cpp -o "$OUT/test_fourqueens"
"$OUT/test_fourqueens"
"${CXX:-c++}" -std=c++17 $FLAGS -I"$SRC" test_fourqueens_save.cpp "$SRC/fourqueens_save.cpp" -o "$OUT/test_fourqueens_save"
"$OUT/test_fourqueens_save"
