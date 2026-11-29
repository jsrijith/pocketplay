#include "secretkeeper_save.h"

#include <cstring>

namespace secretkeeper {

namespace {

void put16(uint8_t* at, uint16_t value) {
  at[0] = static_cast<uint8_t>(value >> 8);
  at[1] = static_cast<uint8_t>(value);
}

uint16_t get16(const uint8_t* at) { return static_cast<uint16_t>(at[0] << 8 | at[1]); }

}  // namespace

void pack(const Saved& saved, uint8_t* out) {
  out[0] = static_cast<uint8_t>(saved.players);
  put16(out + 1, saved.record.rounds);
  put16(out + 3, saved.record.won);
  put16(out + 5, saved.record.lost);
  put16(out + 7, saved.record.outOfTime);
  for (int i = 0; i < 4; ++i) out[9 + i] = static_cast<uint8_t>(saved.record.recent >> (24 - 8 * i));
  std::memcpy(out + 13, saved.deck.mask(), insider::Deck::kMaskBytes);
}

bool unpack(const uint8_t* data, size_t size, Saved& saved) {
  if (size != SAVE_BYTES) return false;
  Saved read;
  read.players = data[0];
  if (read.players < insider::kMinPlayers || read.players > insider::kMaxPlayers) return false;
  read.record.rounds = get16(data + 1);
  read.record.won = get16(data + 3);
  read.record.lost = get16(data + 5);
  read.record.outOfTime = get16(data + 7);
  const uint16_t rounds = read.record.rounds;
  if (read.record.won > rounds || read.record.lost > rounds || read.record.outOfTime > rounds) return false;
  read.record.recent = 0;
  for (int i = 0; i < 4; ++i) read.record.recent = read.record.recent << 8 | data[9 + i];
  // setMask() clears the bits past the last word, so they can't count as dealt.
  read.deck.setMask(data + 13);
  saved = read;
  return true;
}

}  // namespace secretkeeper
