#pragma once

#include <cstddef>
#include <cstdint>

#include "reversi_flow.h"

// Reversi's saves as bytes. No screen or card code, so tests/reversi/ can check them.
namespace reversi {

// The game in play, in the save named "reversi", erased once it ends.
//
//   [0]      the opponent: a level 0-3, or 4 for two players
//   [1]      the board's side: 8 or 6
//   [2]      your colour against the computer: 1 black, 2 white
//   [3]      how many moves follow
//   [4..]    each move's square, row by row from the top left
constexpr uint8_t GAME_VERSION = 1;
constexpr size_t GAME_HEADER = 4;
constexpr size_t GAME_MAX_BYTES = GAME_HEADER + kMaxMoves;

size_t packGame(const Match& match, uint8_t* out);

// False for a wrong size, an opponent, side or colour out of range, a move that
// isn't allowed when it comes, or a game that has already ended.
bool unpackGame(const uint8_t* data, size_t size, Match& match);

// The choices for the next game, and the record against each level of the computer,
// in the save named "reversi-record". Games between two players aren't counted.
//
//   [0]      the opponent: 0-4
//   [1]      the board: 0 for 8 by 8, 1 for 6 by 6
//   [2]      your colour: 0 black, 1 white
//   [3]      the dots where you can play: 0 shown, 1 hidden
//   [4..27]  for each level, wins, losses and draws, two bytes each, high byte first
constexpr uint8_t RECORD_VERSION = 1;
constexpr size_t RECORD_BYTES = 4 + kLevels * 6;
constexpr int MAX_TALLY = 0xFFFF;

struct Options {
  uint8_t opponent = 0;
  uint8_t board = 0;
  uint8_t colour = 0;
  uint8_t dots = 0;
};
constexpr uint8_t kBoardChoices = 2;
constexpr uint8_t kColourChoices = 2;
constexpr uint8_t kDotsChoices = 2;

struct Record {
  Options options;
  int won[kLevels] = {};
  int lost[kLevels] = {};
  int drawn[kLevels] = {};
};

void packRecord(const Record& record, uint8_t* out);

// False for a wrong size or a choice out of range.
bool unpackRecord(const uint8_t* data, size_t size, Record& record);

}  // namespace reversi
