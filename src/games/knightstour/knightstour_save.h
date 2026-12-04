#pragma once

#include <cstddef>
#include <cstdint>

#include "knightstour_flow.h"

// Knight's Tour as bytes, with no screen or card: the size you're on, each size's record, and the
// knight's path on the board.
namespace knightstour {

// Size, then for each size the best and the tours (two bytes, high first), then the path's length
// and its squares in order. The hint and the message aren't kept.
constexpr uint8_t SAVE_VERSION = 1;
constexpr size_t SAVE_HEADER = 1 + kSizes * 3 + 1;
constexpr size_t SAVE_MAX = SAVE_HEADER + kMaxCells;

size_t pack(const State& state, uint8_t* out);

// Returns false and leaves the state alone unless the bytes name a real size, a best no bigger
// than its board, and a path of squares on the board, none twice, each a knight's jump from the
// one before.
bool unpack(uint8_t version, const uint8_t* in, size_t size, State& state);

}  // namespace knightstour
