#pragma once

#include <cstddef>
#include <cstdint>

#include "game2048_rules.h"

// 2048 as bytes, with no screen or card. Only a game in progress is saved: a game that's
// over erases its save. The best score lives in a file of its own, so it outlasts it.
namespace game2048 {

// Each tile is saved as its power of two (1 = 2, 11 = 2048), 0 for empty. 17 is the
// largest a 4x4 board can make.
constexpr uint8_t kMaxPower = 17;

constexpr uint8_t SAVE_VERSION = 1;
constexpr size_t SAVE_BYTES = kCells + 5;  // tiles 16, score 4, won 1

size_t packGame(const Game& game, uint8_t* out);

// Returns false and leaves the game alone unless the bytes are a game still in play:
// real tiles, at least one of them, a board that can still move, and a won flag that
// agrees with the tiles. The best score isn't in these bytes, so it's left alone.
bool unpackGame(uint8_t version, const uint8_t* in, size_t size, Game& game);

constexpr uint8_t STATS_VERSION = 1;
constexpr size_t STATS_BYTES = 4;  // best score

size_t packBest(uint32_t best, uint8_t* out);
bool unpackBest(uint8_t version, const uint8_t* in, size_t size, uint32_t& best);

}  // namespace game2048
