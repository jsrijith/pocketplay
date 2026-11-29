#pragma once

#include <cstddef>
#include <cstdint>

#include "senseiduel_rules.h"

// Sensei Duel as bytes, with no screen or card: the five cards, who has which colour, who moves,
// and the swaps for UNDO.
// The start screen isn't saved; END erases the file.
namespace senseiduel {

// Phase, first mover, mover, the player with red pieces, the four hand cards and the common card,
// the number of swaps, then the slot each swap used. Version 1 had no colours, and isn't loaded.
constexpr uint8_t SAVE_VERSION = 2;
constexpr size_t SAVE_HEADER = 4 + kPlayers * kHand + 1 + 1;
constexpr size_t SAVE_MAX = SAVE_HEADER + kHistory;

size_t pack(const State& state, uint8_t* out);

// Returns false and leaves the state alone unless the bytes hold five different real cards, a
// phase that's being played, and swaps that agree with who moves.
bool unpack(uint8_t version, const uint8_t* in, size_t size, State& state);

}  // namespace senseiduel
