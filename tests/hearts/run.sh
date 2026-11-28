#!/usr/bin/env bash
# Hearts' rules and opponents (CrossPlay's test_hearts.cpp and test_brain.cpp,
# unchanged apart from their includes), then the table's flow and the save packing.
set -euo pipefail
cd "$(dirname "$0")"
. ../flags.sh
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
SRC=../../src/games/hearts
"${CXX:-c++}" -std=c++17 $FLAGS -I"$SRC" -I../../src test_hearts.cpp "$SRC/hearts_rules.cpp" -o "$OUT/test_hearts"
"$OUT/test_hearts"
"${CXX:-c++}" -std=c++17 $FLAGS -I"$SRC" -I../../src test_brain.cpp "$SRC/hearts_rules.cpp" "$SRC/hearts_brain.cpp" \
  -o "$OUT/test_brain"
"$OUT/test_brain"
# The table test measures the status row with the real fonts, so it links core/text
# and core/graphics against the preview tool's stand-ins for Arduino and the panel.
# The font headers leave optional fields unset, as tools/preview does.
STUB=../../tools/preview/stub
CORE=../../src/core
"${CXX:-c++}" -std=c++17 $FLAGS -Wno-missing-field-initializers -I"$SRC" -I../../src -I"$STUB" test_hearts_table.cpp "$SRC/hearts_rules.cpp" \
  "$SRC/hearts_brain.cpp" "$SRC/hearts_table.cpp" "$CORE/text.cpp" "$CORE/graphics.cpp" -o "$OUT/test_hearts_table"
"$OUT/test_hearts_table"
"${CXX:-c++}" -std=c++17 $FLAGS -I"$SRC" -I../../src test_hearts_save.cpp "$SRC/hearts_rules.cpp" "$SRC/hearts_brain.cpp" \
  "$SRC/hearts_table.cpp" "$SRC/hearts_save.cpp" -o "$OUT/test_hearts_save"
"$OUT/test_hearts_save"
