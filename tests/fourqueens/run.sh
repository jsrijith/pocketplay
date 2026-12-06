#!/usr/bin/env bash
# Four Queens' rules, its saves and its play between two devices, checked on the PC without a panel.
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

# Nearby: whole matches between two devices over tests/link/FakeLink.h, with the link's
# real code and the stand-in radio from tests/link.
LINK=../../src/core/link
"${CXX:-c++}" -std=c++17 $FLAGS -O1 -I"$SRC" -I../../src -I../link test_fourqueens_link.cpp \
  $LINK/protocol.cpp $LINK/session.cpp $LINK/play.cpp $LINK/match.cpp ../link/radio_stub.cpp -o "$OUT/test_fourqueens_link"
"$OUT/test_fourqueens_link"
