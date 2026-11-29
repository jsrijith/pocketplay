#!/usr/bin/env bash
# Reversi's rules and opponent (test_reversi.cpp, from davozola's CrossPlay fork,
# unchanged apart from its include), and PocketPlay's game, undo, saves and taps.
set -euo pipefail
cd "$(dirname "$0")"
. ../flags.sh
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
SRC=../../src/games/reversi
"${CXX:-c++}" -std=c++17 $FLAGS -O2 -I"$SRC" test_reversi.cpp -o "$OUT/test_reversi"
"$OUT/test_reversi"
"${CXX:-c++}" -std=c++17 $FLAGS -O2 -I"$SRC" test_reversi_game.cpp "$SRC/reversi_save.cpp" -o "$OUT/test_reversi_game"
"$OUT/test_reversi_game"
# Nearby: whole matches between two devices over tests/link/FakeLink.h, with the link's
# real code and the stand-in radio from tests/link.
LINK=../../src/core/link
"${CXX:-c++}" -std=c++17 $FLAGS -O1 -I"$SRC" -I../../src -I../link test_reversi_link.cpp \
  $LINK/protocol.cpp $LINK/session.cpp $LINK/play.cpp $LINK/match.cpp ../link/radio_stub.cpp -o "$OUT/test_reversi_link"
"$OUT/test_reversi_link"
