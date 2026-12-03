#!/usr/bin/env bash
# Farkle: scoring, the turn, the race to 10,000 and save packing, checked on the PC without a panel,
# and play between two devices.
set -euo pipefail
cd "$(dirname "$0")"
. ../flags.sh
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
SRC=../../src/games/farkle
"${CXX:-c++}" -std=c++17 $FLAGS -O1 -I"$SRC" test_farkle.cpp "$SRC/farkle_save.cpp" -o "$OUT/test_farkle"
"$OUT/test_farkle"

# Nearby: whole matches between two devices over tests/link/FakeLink.h, with the link's real code
# and the stand-in radio from tests/link.
LINK=../../src/core/link
"${CXX:-c++}" -std=c++17 $FLAGS -O1 -I"$SRC" -I../../src -I../link test_farkle_link.cpp \
  $LINK/protocol.cpp $LINK/session.cpp $LINK/play.cpp $LINK/match.cpp ../link/radio_stub.cpp -o "$OUT/test_farkle_link"
"$OUT/test_farkle_link"
