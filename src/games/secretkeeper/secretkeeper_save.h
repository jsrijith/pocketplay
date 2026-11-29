#pragma once

#include <cstddef>
#include <cstdint>

#include "secretkeeper_rules.h"

// Secret Keeper's save as bytes. No screen or card code, so tests/secretkeeper/ can
// check it. A round in progress isn't saved, as in CrossPlay: only what lasts
// between rounds, in the save named "secretkeeper".
//
//   [0]       how many players the menu is set to: 4-8
//   [1..8]    the record: rounds, caught, got away, ran out of time, two bytes
//             each, high byte first
//   [9..12]   the last 16 rounds, two bits each, high byte first (Record::recent)
//   [13..82]  the words already dealt this lap, one bit each (Deck::mask)
namespace secretkeeper {

constexpr uint8_t SAVE_VERSION = 1;
constexpr size_t SAVE_BYTES = 13 + insider::Deck::kMaskBytes;
constexpr int DEFAULT_PLAYERS = 5;

struct Saved {
  int players = DEFAULT_PLAYERS;
  insider::Record record;
  insider::Deck deck;
};

void pack(const Saved& saved, uint8_t* out);

// False for a wrong size, a player count out of range, or a tally above the
// number of rounds.
bool unpack(const uint8_t* data, size_t size, Saved& saved);

}  // namespace secretkeeper
