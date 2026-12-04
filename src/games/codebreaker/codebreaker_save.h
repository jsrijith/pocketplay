#pragma once

#include <cstddef>
#include <cstdint>

#include "codebreaker_rules.h"

// Code Breaker as bytes, with no screen or card: the game being played, and each mode's record.
namespace codebreaker {

// The open game: mode, rows used, the code, each guess so far, then the row being made (0xFF for
// an empty slot), each a symbol a byte for the mode's pegs. The scores aren't kept: they're worked
// out again from the code. Only a game still being played is saved.
constexpr uint8_t SAVE_VERSION = 1;
constexpr size_t SAVE_MAX = 2 + kMaxPegs + kMaxRows * kMaxPegs + kMaxPegs;

size_t packGame(const Game& game, uint8_t* out);

// Returns false and leaves the game alone unless the bytes are a game still being played: a real
// mode, fewer rows used than it has, every symbol one of the mode's, no repeats where the mode
// allows none, and no guess that already matched the code.
bool unpackGame(uint8_t version, const uint8_t* in, size_t size, Game& game);

// Each mode's games played, games won and the guesses those wins took, two bytes each, high first.
struct Record {
  uint16_t played = 0;
  uint16_t won = 0;
  uint16_t guessesInWins = 0;
};

constexpr uint8_t STATS_VERSION = 1;
constexpr size_t STATS_BYTES = kModeCount * 6;

size_t packStats(const Record* records, uint8_t* out);

// Returns false and leaves the records alone unless each mode won no more than it played, and its
// wins took from one guess up to its rows each.
bool unpackStats(uint8_t version, const uint8_t* in, size_t size, Record* records);

// Adds a finished game to its mode's record.
void addToRecord(const Game& game, Record* records);

}  // namespace codebreaker
