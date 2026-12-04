#pragma once

#include <cstddef>
#include <cstdint>

#include "akari_flow.h"

// Akari as bytes, with no screen or card: the size, your place in every size, which boards you've
// solved, and the marks on the board on screen.
namespace akari {

// Size, place per size, each size's solved boards a bit each, then the marks as the source saves
// them: a byte a square, row by row, 0 nothing, 1 a bulb, 2 a dot. UNDO isn't kept.
constexpr uint8_t SAVE_VERSION = 1;
constexpr size_t SAVE_HEADER = 1 + kSizes + kSizes * kDoneBytes;
constexpr size_t SAVE_MAX = SAVE_HEADER + kMaxCells;
static_assert(SAVE_MAX <= 512, "a save holds up to 512 bytes");

size_t pack(const State& state, uint8_t* out);

// Returns false and leaves the state alone unless the bytes name a real size and places, mark no
// board past the last, and hold a mark for every square of the board, only on white squares.
bool unpack(uint8_t version, const uint8_t* in, size_t size, State& state);

}  // namespace akari
