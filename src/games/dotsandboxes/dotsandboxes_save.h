#pragma once

#include <cstddef>
#include <cstdint>

#include "dotsandboxes_flow.h"

// Dots and Boxes' saves as bytes. No screen or card code, so tests/dotsandboxes/ can
// check them.
namespace boxes {

// The game in play, in the save named "dotsandboxes", erased once it ends.
//
//   [0]      the opponent: a level 0-2, or 3 for two players
//   [1]      squares along each side: 3 to 6
//   [2]      who drew first: 1 you (or player 1), 2 the computer (or player 2)
//   [3]      how many lines follow
//   [4..]    each line, numbered as the rules number them: the rows across, then the
//            uprights
constexpr uint8_t GAME_VERSION = 1;
constexpr size_t GAME_HEADER = 4;
constexpr size_t GAME_MAX_BYTES = GAME_HEADER + kMaxLines;

size_t packGame(const Match& match, uint8_t* out);

// False for a wrong size, an opponent, side or first player out of range, a line drawn
// twice or off the board, or a game that has already ended.
bool unpackGame(const uint8_t* data, size_t size, Match& match);

// The choices for the next game, and the record against each level of the computer,
// in the save named "dotsandboxes-record". Games between two players aren't counted.
//
//   [0]      the opponent: 0-3
//   [1]      the board: 0 for 4 by 4, 1 for 5 by 5, 2 for 6 by 6, 3 for 3 by 3
//   [2]      who starts: 0 you (or player 1), 1 the other side
//   [3..20]  for each level, wins, losses and draws, two bytes each, high byte first
constexpr uint8_t RECORD_VERSION = 1;
constexpr size_t RECORD_BYTES = 3 + kLevels * 6;
constexpr int MAX_TALLY = 0xFFFF;

constexpr uint8_t kBoardChoices = 4;
constexpr int kBoardSides[kBoardChoices] = {4, 5, 6, 3};
constexpr uint8_t kFirstChoices = 2;

struct Options {
  uint8_t opponent = 0;
  uint8_t board = 0;
  uint8_t first = 0;
};

struct Record {
  Options options;
  int won[kLevels] = {};
  int lost[kLevels] = {};
  int drawn[kLevels] = {};
};

void packRecord(const Record& record, uint8_t* out);

// False for a wrong size or a choice out of range.
bool unpackRecord(const uint8_t* data, size_t size, Record& record);

}  // namespace boxes
