#pragma once

#include <cstddef>
#include <cstdint>

#include "hashi_flow.h"

// Hashi as bytes, with no screen or card: the level, your place in every level, which puzzles
// you've solved, and the bridges of the puzzle on screen.
namespace hashi {

// Level, place per level, each level's solved puzzles a bit each, the number of edges, then a
// byte per edge: 0, 1 or 2 bridges. Undo and the selected island aren't kept.
constexpr uint8_t SAVE_VERSION = 1;
constexpr size_t SAVE_HEADER = 1 + kLevels + kLevels * kDoneBytes + 1;
constexpr size_t SAVE_MAX = SAVE_HEADER + kMaxEdges;

size_t pack(const State& state, uint8_t* out);

// Returns false and leaves the state alone unless the bytes name a real level and places, and
// hold one count of 0 to 2 for each edge of that puzzle, with no two bridges crossing.
bool unpack(uint8_t version, const uint8_t* in, size_t size, State& state);

}  // namespace hashi
