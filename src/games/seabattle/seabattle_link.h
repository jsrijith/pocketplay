#pragma once

// What PocketPlay adds to CrossPlay's Battleship for two devices and for saves:
// whether a fleet or a game could come from play, whether a state from the other
// device is one legal move on from ours, and which side this device takes in another
// game. Freestanding, so it's tested on the PC. The rules themselves are CrossPlay's,
// unchanged, in seabattle_rules.h.

#include <cstdint>
#include <cstring>

#include "seabattle_rules.h"

namespace bship {

// Five ships on the board, none overlapping, as place() would take them.
inline bool validFleet(const Fleet& fleet) {
  for (int i = 0; i < kShipCount; ++i) {
    if (fleet.ships[i].horizontal > 1 || !canPlace(fleet, i, fleet.ships[i])) return false;
  }
  return true;
}

// No shot bits past the hundredth cell: 100 bits leave the last byte half empty.
inline bool validShots(const Side& side) { return (side.shots[kShotBytes - 1] & 0xF0) == 0; }

// A game both sides have set up, as firing could have left it: real fleets, side 0
// firing first so the shots alternate, and the last shot one that was fired. Says
// nothing of whether it's over.
inline bool validPlayedGame(const Game& game) {
  for (const Side& side : game.side) {
    if (side.placed != 1 || !validFleet(side.fleet) || !validShots(side)) return false;
  }
  if (game.turn > 1) return false;
  const int byZero = shotsTaken(game.side[1]);  // side 0 fires at side 1
  const int byOne = shotsTaken(game.side[0]);
  if (byZero != byOne + (game.turn == 1 ? 1 : 0)) return false;
  if (byZero + byOne == 0) return game.lastShot == 0;
  // The last shot went at the side whose turn it now is.
  return game.lastShot >= 1 && game.lastShot <= kCells && shotAt(game.side[game.turn], game.lastShot - 1);
}

inline bool sameGame(const Game& a, const Game& b) { return std::memcmp(&a, &b, sizeof(Game)) == 0; }

// Whether `after` is `before` with one legal move by `mover` added: their fleet set
// down, or one shot. A state from the other device is only used if it is, so a
// damaged or foreign packet can't put a board on screen the rules couldn't have made.
inline bool isNextMove(const Game& before, const Game& after, int mover) {
  if (over(before) || (before.turn & 1) != mover) return false;
  Game next = before;
  if (before.side[mover].placed == 0) {
    return place(next, mover, after.side[mover].fleet) && sameGame(next, after);
  }
  return after.lastShot >= 1 && fire(next, after.lastShot - 1) && sameGame(next, after);
}

// This device's side in a game between two devices. Side 0 sets up and fires first,
// so whoever moves first takes it. The first game takes it from the coin toss. The
// link doesn't reset the turn for another game: whoever didn't make the last move
// goes next, and a finished game's turn has passed to them, the loser.
inline int nextSide(const Game& previous, int previousSide, bool goesFirst) {
  if (!over(previous)) return goesFirst ? 0 : 1;
  return (previous.turn & 1) == previousSide ? 0 : 1;
}

}  // namespace bship
