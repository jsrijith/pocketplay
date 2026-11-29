#pragma once

// What PocketPlay adds to CrossPlay's Checkers for two devices and for saves: whether
// a position could come from play, whether a state from the other device is one
// legal move on from ours, and which seat this device takes in another game.
// Freestanding, so it's tested on the PC. The rules themselves are CrossPlay's,
// unchanged, in checkers_rules.h.

#include <cstdint>

#include "checkers_rules.h"

namespace checkers {

inline uint8_t otherSeat(uint8_t seat) { return seat == kLight ? kDarkSeat : kLight; }

// A square's byte is one the rules can make: empty, or a piece of either side, a
// man or a king, on a playable square, and never a man on the row it would have
// been crowned on.
inline bool validCell(uint8_t cell, int index) {
  if (cell == kEmpty) return true;
  if ((cell & ~(kPiece | kDark | kKing)) != 0 || (cell & kPiece) == 0) return false;
  const int file = index % kSize;
  const int rank = index / kSize;
  if (!playable(file, rank)) return false;
  if ((cell & kKing) != 0) return true;
  const bool dark = (cell & kDark) != 0;
  return dark ? rank != kSize - 1 : rank != 0;
}

// A board the rules could have made, as far as can be told without its history:
// real squares, at most twelve a side, a real turn, and a draw counter short of
// the limit. Says nothing of whose turn or whether it's over.
inline bool validBoard(const Game& game) {
  int light = 0;
  int dark = 0;
  for (int i = 0; i < kCells; ++i) {
    if (!validCell(game.cell[i], i)) return false;
    if ((game.cell[i] & kPiece) == 0) continue;
    if ((game.cell[i] & kDark) != 0) {
      ++dark;
    } else {
      ++light;
    }
  }
  return light <= kMen && dark <= kMen && game.turn <= kDarkSeat && game.idlePlies <= kIdleLimit && game.pad0 == 0;
}

// Whether `after` is `before` with one legal move added, by `mover`. A state from
// the other device is only used if it is, so a damaged or foreign packet can't put a
// board on screen the rules couldn't have made.
inline bool isNextMove(const Game& before, const Game& after, uint8_t mover) {
  if (over(before) || before.turn != mover) return false;
  Move list[kMaxMoves];
  const int count = moves(before, list);
  for (int i = 0; i < count; ++i) {
    Game next = before;
    if (!play(next, list[i])) continue;
    bool same = next.turn == after.turn && next.idlePlies == after.idlePlies && next.pad0 == after.pad0;
    for (int c = 0; same && c < kCells; ++c) same = next.cell[c] == after.cell[c];
    if (same) return true;
  }
  return false;
}

// This device's seat in a game between two devices. Light opens, so whoever moves
// first plays light. The first game takes it from the coin toss. The link doesn't
// reset the turn for another game: whoever didn't make the last move goes next, and
// that's the side whose turn the finished game was left on.
inline uint8_t nextSeat(const Game& previous, uint8_t previousSeat, bool goesFirst) {
  if (!over(previous)) return goesFirst ? kLight : kDarkSeat;
  return previous.turn == previousSeat ? kLight : kDarkSeat;
}

}  // namespace checkers
