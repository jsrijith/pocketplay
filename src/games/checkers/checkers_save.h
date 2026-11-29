#pragma once

#include <cstddef>
#include <cstdint>

#include "checkers_rules.h"

// Checkers' saves as bytes. No screen or card code, so tests/checkers/ can check them.
// A board is 64 bytes, one a square, rank by rank from the top as the rules number
// them, each byte the rules' own: 0 empty, then bit 0 a piece, bit 1 dark, bit 2 a
// king.
namespace checkers {

// The game in play against the computer, in the save named "checkers", erased once
// it's settled. You always play light, which opens. A match between two devices
// isn't saved.
//
//   [0..63]  the board
//   [64]     whose turn: 0 light, 1 dark
//   [65]     plies since the last capture or man moved, for the draw rule
constexpr uint8_t GAME_VERSION = 1;
constexpr size_t GAME_BYTES = kCells + 2;

void packGame(const Game& game, uint8_t* out);

// False for anything a game still being played can't hold: a wrong size, a square
// the rules can't make, more than twelve a side, a turn other than 0 or 1, or a
// game that's over.
bool unpackGame(const uint8_t* data, size_t size, Game& game);

// The record, in the save named "checkers-record", as CrossPlay keeps it: the tally,
// and the board the last game ended on, drawn on the menu. That board is turned so
// your pieces are at the bottom, whichever side you played.
//
//   [0..1]    wins
//   [2..3]    losses
//   [4..5]    draws
//   [6]       1 once a game has ended, so what follows means something
//   [7]       how the last game ended: 0 you won, 1 they won, 2 a draw
//   [8]       your pieces left at the end
//   [9]       theirs
//   [10..73]  the last board
constexpr uint8_t RECORD_VERSION = 1;
constexpr size_t RECORD_BYTES = 10 + kCells;

constexpr uint8_t LAST_WON = 0;
constexpr uint8_t LAST_LOST = 1;
constexpr uint8_t LAST_DRAW = 2;

struct Record {
  int wins = 0;
  int losses = 0;
  int draws = 0;
  bool hasLast = false;
  uint8_t lastOutcome = LAST_DRAW;
  int lastYourPieces = 0;
  int lastTheirPieces = 0;
  uint8_t lastCells[kCells] = {};
};

void packRecord(const Record& record, uint8_t* out);

// False for a wrong size, a last outcome other than 0-2, more than twelve pieces a
// side, a square the rules can't make, or a last board where none is claimed.
bool unpackRecord(const uint8_t* data, size_t size, Record& record);

}  // namespace checkers
