#!/usr/bin/env bash
# core/graphics: reading a pixel back gives what was drawn, in both orientations.
set -euo pipefail
cd "$(dirname "$0")"
. ../flags.sh
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
STUB=../../tools/preview/stub
CORE=../../src/core
"${CXX:-c++}" -std=c++17 $FLAGS -I../../src -I"$STUB" test_graphics.cpp "$CORE/graphics.cpp" -o "$OUT/test_graphics"
"$OUT/test_graphics"
