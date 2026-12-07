#pragma once

#include <cstddef>
#include <cstdint>

#include "patchworkdoodle_rules.h"

// The game as bytes, so sleep or a flat battery keeps the table: the phase, each deck's seed
// (4 bytes, low first) and how many cards it has turned over, the round, the eight places (a
// card or 0xFF), the marker (0xFF before the first card), whether its card is picked, and the
// last roll.
namespace patchworkdoodle {

constexpr uint8_t SAVE_VERSION = 1;
constexpr size_t SAVE_SIZE = 1 + 2 * 5 + 1 + kSlots + 3;

size_t pack(const State& state, uint8_t* out);

// Returns false and leaves the state alone unless every value is one the game could have made.
bool unpack(uint8_t version, const uint8_t* in, size_t size, State& state);

}  // namespace patchworkdoodle
