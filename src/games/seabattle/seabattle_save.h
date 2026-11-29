#pragma once

#include <cstddef>
#include <cstdint>

#include "seabattle_rules.h"

// Sea Battle's saves as bytes. No screen or card code, so tests/seabattle/ can check
// them.
namespace bship {

// The game in play against the computer, in the save named "seabattle", once both
// fleets are set, and erased when it's won. You are side 0, which sets up and fires
// first. A match between two devices isn't saved, and nor is a fleet still being
// arranged.
//
//   [0..23]   side 0, your side: each ship's bow cell and 1 if it lies across (10),
//             the cells fired at it as 100 bits, low bit first (13), and 1 for set (1)
//   [24..47]  side 1, the computer's, the same way
//   [48]      whose turn: 0 or 1
//   [49]      the last shot's cell + 1, or 0 before the first
constexpr uint8_t GAME_VERSION = 1;
constexpr size_t SIDE_BYTES = 2 * kShipCount + kShotBytes + 1;
constexpr size_t GAME_BYTES = 2 * SIDE_BYTES + 2;

void packGame(const Game& game, uint8_t* out);

// False for anything a game still being played can't hold: a wrong size, a fleet
// off the board or overlapping, shots past the hundredth cell, shots that don't
// alternate from side 0, a last shot that wasn't fired, or a game that's won.
bool unpackGame(const uint8_t* data, size_t size, Game& game);

// The record, in the save named "seabattle-record": the tally, and the last finished
// game's shots at the other fleet, for the menu's picture.
//
//   [0..1]    games played
//   [2..3]    won
//   [4..5]    the current run of wins
//   [6]       1 once a game has ended, so what follows means something
//   [7..30]   their side in that game, as above
constexpr uint8_t RECORD_VERSION = 1;
constexpr size_t RECORD_BYTES = 7 + SIDE_BYTES;

struct Record {
  int played = 0;
  int won = 0;
  int streak = 0;
  bool hasLast = false;
  Side last;
};

void packRecord(const Record& record, uint8_t* out);

// False for a wrong size, more won than played or a run longer than the wins, or a
// last game whose fleet isn't legal or whose shots run past the hundredth cell.
bool unpackRecord(const uint8_t* data, size_t size, Record& record);

}  // namespace bship
