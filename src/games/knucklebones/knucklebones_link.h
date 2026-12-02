#pragma once

// What PocketPlay adds to CrossPlay's Knucklebones for two devices: whether a state
// from the other device is one placement on from ours, and which seat this device
// takes in another match. Freestanding, so it's tested on the PC. The rules
// themselves are CrossPlay's, unchanged, in knucklebones_rules.h.

#include <cstdint>

#include "knucklebones_rules.h"

namespace knucklebones {

inline bool sameGame(const Game& a, const Game& b) {
  for (int seat = 0; seat < kSeats; ++seat) {
    for (int column = 0; column < kColumns; ++column) {
      for (int row = 0; row < kRows; ++row) {
        if (a.grid[seat].cell[column][row] != b.grid[seat].cell[column][row]) return false;
      }
    }
  }
  return a.turn == b.turn && a.die == b.die && a.rng == b.rng;
}

inline int diceOn(const Grid& grid) {
  int used = 0;
  for (int column = 0; column < kColumns; ++column) used += columnCount(grid, column);
  return used;
}

// Whether `after` is a first placement: seat 0 has dropped one die, and seat 1 has
// the next to place. All the device that didn't deal can check, as it never saw the
// opening die.
inline bool isOpening(const Game& after) {
  return plausible(after) && after.turn == 1 && after.die != kEmpty && after.rng != 0 && diceOn(after.grid[0]) == 1 &&
         diceOn(after.grid[1]) == 0;
}

// Whether `after` is `before` with one placement added, by `mover`, down to the next
// die and the random state it came from. A state from the other device is only used
// if it is, so a damaged or foreign packet can't put a board on screen the rules
// couldn't have made. A `before` with no die is a match not dealt here yet.
inline bool isNextMove(const Game& before, const Game& after, int mover) {
  if (over(before) || before.turn != mover) return false;
  if (before.die == kEmpty) return isOpening(after);
  for (int column = 0; column < kColumns; ++column) {
    Game next = before;
    if (place(next, column) && sameGame(next, after)) return true;
  }
  return false;
}

// This device's seat in a match between two devices. Seat 0 deals and opens. The
// first match takes it from the coin toss. The link doesn't reset the turn for
// another match: whoever didn't make the last placement goes next, and a finished
// match is left on the turn of whoever did.
inline int nextSeat(const Game& previous, int previousSeat, bool goesFirst) {
  if (!over(previous)) return goesFirst ? 0 : 1;
  return previous.turn == previousSeat ? 1 : 0;
}

}  // namespace knucklebones
