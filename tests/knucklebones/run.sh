#!/usr/bin/env bash
# Knucklebones' rules, opponent and flow (CrossPlay's test_knucklebones.cpp,
# unchanged apart from its includes), the save packing, and play between two devices.
set -euo pipefail
cd "$(dirname "$0")"
. ../flags.sh
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
SRC=../../src/games/knucklebones
"${CXX:-c++}" -std=c++17 $FLAGS -O2 -I"$SRC" test_knucklebones.cpp -o "$OUT/test_knucklebones"
"$OUT/test_knucklebones"
"${CXX:-c++}" -std=c++17 $FLAGS -I"$SRC" test_knucklebones_save.cpp "$SRC/knucklebones_save.cpp" -o "$OUT/test_knucklebones_save"
"$OUT/test_knucklebones_save"

# Nearby: whole matches between two devices over tests/link/FakeLink.h, with the link's
# real code and the stand-in radio from tests/link.
LINK=../../src/core/link
"${CXX:-c++}" -std=c++17 $FLAGS -O1 -I"$SRC" -I../../src -I../link test_knucklebones_link.cpp \
  $LINK/protocol.cpp $LINK/session.cpp $LINK/play.cpp $LINK/match.cpp ../link/radio_stub.cpp -o "$OUT/test_knucklebones_link"
"$OUT/test_knucklebones_link"
