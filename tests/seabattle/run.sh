#!/usr/bin/env bash
# Sea Battle's rules, its gunner, its saves and its play between two devices, checked on the PC without a panel.
set -euo pipefail
cd "$(dirname "$0")"
. ../flags.sh
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
SRC=../../src/games/seabattle
"${CXX:-c++}" -std=c++17 -O1 $FLAGS -I"$SRC" test_seabattle.cpp "$SRC/seabattle_rules.cpp" -o "$OUT/test_seabattle"
"$OUT/test_seabattle"
"${CXX:-c++}" -std=c++17 $FLAGS -I"$SRC" test_seabattle_save.cpp "$SRC/seabattle_save.cpp" "$SRC/seabattle_rules.cpp" -o "$OUT/test_seabattle_save"
"$OUT/test_seabattle_save"

# Nearby: whole matches between two devices over tests/link/FakeLink.h, with the link's
# real code and the stand-in radio from tests/link.
LINK=../../src/core/link
"${CXX:-c++}" -std=c++17 $FLAGS -O1 -I"$SRC" -I../../src -I../link test_seabattle_link.cpp "$SRC/seabattle_rules.cpp" \
  $LINK/protocol.cpp $LINK/session.cpp $LINK/play.cpp $LINK/match.cpp ../link/radio_stub.cpp -o "$OUT/test_seabattle_link"
"$OUT/test_seabattle_link"
