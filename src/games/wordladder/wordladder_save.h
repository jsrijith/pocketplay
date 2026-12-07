#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "wordladder_flow.h"

// Word Ladder's save as bytes, with no screen or card, in one blob. The puzzles aren't saved,
// since each comes from the list by its number.
namespace wordladder {

// Version, the ladder on screen (two bytes), a bit for each ladder solved (kSolvedBytes, first
// ladder in the low bit of the first byte), then the ladder on screen: its step count, 1 if
// solved, the HINT bits (a byte per eight steps), and each step's letters. Version 1 kept a
// ladder for each day played; it isn't read, so its player starts again at ladder 1.
constexpr uint8_t SAVE_VERSION = 2;
constexpr size_t kSolvedBytes = (kPuzzleCount + 7) / 8;

std::vector<uint8_t> pack(const State& state);

// Returns false and leaves the state alone unless the number is a ladder, no bit is set past
// the last ladder, and the ladder on screen could have been played: listed words, each one
// letter from the last, none twice, solved exactly when the last step is the target, and
// marked solved if it is.
bool unpack(const uint8_t* in, size_t size, State& state);

}  // namespace wordladder
