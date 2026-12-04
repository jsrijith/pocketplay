#pragma once

#include <cstddef>
#include <cstdint>

#include "slitherlink_flow.h"

// Slitherlink as bytes, with no screen or card: the size, your place in every size, which boards you've
// solved, and the lines and crosses on the board on screen.
namespace slitherlink {

// Size, place per size, each size's solved boards a bit each, then the edges as the source saves
// them: a byte an edge, the horizontal ones row by row and then the vertical ones, 0 nothing, 1 a
// line, 2 a cross. UNDO isn't kept.
constexpr uint8_t SAVE_VERSION = 1;
constexpr size_t SAVE_HEADER = 1 + kSizes + kSizes * kDoneBytes;
constexpr size_t SAVE_MAX = SAVE_HEADER + 2 * (kMaxSide + 1) * kMaxSide;
static_assert(SAVE_MAX <= 512, "a save holds up to 512 bytes");

size_t pack(const State& state, uint8_t* out);

// Returns false and leaves the state alone unless the bytes name a real size and places, mark no
// board past the last, and hold nothing, a line or a cross for every edge of the board.
bool unpack(uint8_t version, const uint8_t* in, size_t size, State& state);

}  // namespace slitherlink
