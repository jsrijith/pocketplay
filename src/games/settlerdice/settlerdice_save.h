#pragma once

#include <cstddef>
#include <cstdint>

#include "settlerdice_rules.h"

// Settler Dice as bytes, with no screen or card: the rolls, then for each die its face, its
// row, its slot and its trade partner.
namespace settlerdice {

constexpr uint8_t SAVE_VERSION = 1;
constexpr size_t SAVE_BYTES = 1 + 4 * kDice;

size_t pack(const Turn& turn, uint8_t* out);

// Returns false and leaves the turn alone unless the bytes make a turn play could reach
// (`valid()`) that has been rolled. A turn before its first roll is never saved.
bool unpack(uint8_t version, const uint8_t* in, size_t size, Turn& turn);

}  // namespace settlerdice
