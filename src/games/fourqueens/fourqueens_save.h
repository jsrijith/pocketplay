#pragma once

#include <cstddef>
#include <cstdint>

#include "fourqueens_rules.h"

// Four Queens' saves as bytes, with no screen or card, so they can be tested off the
// device.
namespace fourqueens {

// The game in play: who moved first, how many moves, then each move's from and to.
// Only a running game is saved; a finished one erases its save.
constexpr uint8_t GAME_VERSION = 1;
constexpr size_t GAME_HEADER = 2;
constexpr size_t GAME_MAX_BYTES = GAME_HEADER + 2 * kMaxPlies;
static_assert(GAME_MAX_BYTES <= 512, "a save holds at most 512 bytes");

size_t packGame(const Game& game, uint8_t* out);

// Returns false and leaves `game` alone unless the bytes replay as a legal game that
// hasn't ended.
bool unpackGame(uint8_t version, const uint8_t* in, size_t size, Game& game);

// Games won by each side and drawn, and how the last one ended.
struct Record {
  uint16_t whiteWins = 0;
  uint16_t blackWins = 0;
  uint16_t draws = 0;
  bool hasLast = false;
  Outcome lastOutcome = Outcome::Running;
  uint8_t lastPlies = 0;
  uint8_t lastCells[kCells] = {};
};

constexpr uint8_t RECORD_VERSION = 1;
constexpr size_t RECORD_BYTES = 6 + 3 + kCells;

// Counts a finished game and keeps its final board.
void addResult(Record& record, const Game& game);

size_t packRecord(const Record& record, uint8_t* out);
bool unpackRecord(uint8_t version, const uint8_t* in, size_t size, Record& record);

}  // namespace fourqueens
