#include "senseiduel_save.h"

namespace senseiduel {

size_t pack(const State& state, uint8_t* out) {
  size_t at = 0;
  out[at++] = static_cast<uint8_t>(state.phase);
  out[at++] = state.first;
  out[at++] = state.mover;
  out[at++] = state.red;
  for (int p = 0; p < kPlayers; p++) {
    for (int k = 0; k < kHand; k++) out[at++] = state.hand[p][k];
  }
  out[at++] = state.common;
  out[at++] = static_cast<uint8_t>(state.historyCount);
  for (int k = 0; k < state.historyCount; k++) out[at++] = state.history[k];
  return at;
}

bool unpack(uint8_t version, const uint8_t* in, size_t size, State& state) {
  if (version != SAVE_VERSION || size < SAVE_HEADER) return false;
  const uint8_t phase = in[0];
  const uint8_t first = in[1];
  const uint8_t mover = in[2];
  const uint8_t red = in[3];
  if (phase != static_cast<uint8_t>(Phase::Choosing) && phase != static_cast<uint8_t>(Phase::Playing)) return false;
  if (first >= kPlayers || mover >= kPlayers || red >= kPlayers) return false;
  const uint8_t* cards = in + 4;
  bool seen[kCards] = {};
  for (int k = 0; k < kPlayers * kHand + 1; k++) {
    if (cards[k] >= kCards || seen[cards[k]]) return false;
    seen[cards[k]] = true;
  }
  const int count = in[SAVE_HEADER - 1];
  if (count > kHistory || size != SAVE_HEADER + static_cast<size_t>(count)) return false;
  for (int k = 0; k < count; k++) {
    if (in[SAVE_HEADER + k] >= kHand) return false;
  }
  if (phase == static_cast<uint8_t>(Phase::Choosing) && count != 0) return false;
  if (phase == static_cast<uint8_t>(Phase::Playing) && mover != (first ^ (count & 1))) return false;

  state = State{};
  state.phase = static_cast<Phase>(phase);
  state.first = first;
  state.mover = mover;
  state.red = red;
  for (int p = 0; p < kPlayers; p++) {
    for (int k = 0; k < kHand; k++) state.hand[p][k] = cards[p * kHand + k];
  }
  state.common = cards[kPlayers * kHand];
  state.historyCount = count;
  for (int k = 0; k < count; k++) state.history[k] = in[SAVE_HEADER + k];
  return true;
}

}  // namespace senseiduel
