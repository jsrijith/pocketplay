#pragma once

#include <cstddef>
#include <cstdint>

#include "shikaku_flow.h"

// Shikaku as bytes, with no screen or card: the size, your place in every size, which boards
// you've solved, and the rectangles on the board on screen.
namespace shikaku {

// Size, place per size, each size's solved boards a bit each, then the rectangles as the source
// saves them: their count, then x, y, width and height of each. UNDO and a corner waiting for its
// second aren't kept.
constexpr uint8_t SAVE_VERSION = 1;
constexpr size_t SAVE_HEADER = 1 + kSizes + kSizes * kDoneBytes;
constexpr size_t SAVE_MAX = SAVE_HEADER + 1 + kMaxCells * 4;
static_assert(SAVE_MAX <= 512, "a save holds up to 512 bytes");

size_t pack(const State& state, uint8_t* out);

// Returns false and leaves the state alone unless the bytes name a real size and places, mark no
// board past the last, and hold rectangles that fit the board without overlapping.
bool unpack(uint8_t version, const uint8_t* in, size_t size, State& state);

}  // namespace shikaku
