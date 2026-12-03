#include "polyominopanic_save.h"

namespace polyominopanic {

namespace {

void putDeck(const Deck& deck, uint8_t* out) {
  for (int i = 0; i < 4; i++) out[i] = static_cast<uint8_t>(deck.seed >> (8 * i));
  out[4] = deck.drawn;
}

Deck getDeck(const uint8_t* in) {
  Deck deck;
  deck.seed = 0;
  for (int i = 0; i < 4; i++) deck.seed |= static_cast<uint32_t>(in[i]) << (8 * i);
  deck.drawn = in[4];
  return deck;
}

}  // namespace

size_t pack(const State& state, uint8_t* out) {
  out[0] = static_cast<uint8_t>(state.phase);
  putDeck(state.starter, out + 1);
  putDeck(state.game, out + 6);
  out[11] = state.pairAt;
  out[12] = state.round;
  out[13] = state.chance ? 1 : 0;
  return SAVE_SIZE;
}

bool unpack(uint8_t version, const uint8_t* in, size_t size, State& state) {
  const bool v1 = version == 1 && size == SAVE_SIZE_V1;
  if (!v1 && (version != SAVE_VERSION || size != SAVE_SIZE)) return false;
  if (in[0] > static_cast<uint8_t>(Phase::Play)) return false;
  State loaded;
  loaded.phase = static_cast<Phase>(in[0]);
  loaded.starter = getDeck(in + 1);
  loaded.game = getDeck(in + 6);
  if (loaded.starter.seed == 0 || loaded.game.seed == 0) return false;
  if (loaded.starter.drawn > kStarterCount) return false;
  const uint8_t drawn = loaded.game.drawn;
  if (drawn > kGameCount) return false;
  const bool play = loaded.phase == Phase::Play;
  if (v1) {
    // Version 1 turned over whole pairs only, the last of them on show.
    if (drawn % kPerRound != 0) return false;
    if (play && drawn != 0) {
      loaded.pairAt = drawn - kPerRound;
      loaded.round = drawn / kPerRound;
    }
  } else {
    if (in[13] > 1) return false;
    loaded.pairAt = in[11];
    loaded.round = in[12];
    loaded.chance = in[13] == 1;
  }
  if (!play) {
    // The game deck is untouched before play.
    if (drawn != 0 || loaded.pairAt != 0 || loaded.round != 0 || loaded.chance) return false;
  } else {
    // A pair is out, any second-chance card comes after it, and every round before this one
    // took at least a pair.
    if (drawn < kPerRound || loaded.pairAt + kPerRound > drawn) return false;
    if (drawn - loaded.pairAt - kPerRound < (loaded.chance ? 1 : 0)) return false;
    if (loaded.round < 1 || loaded.round > loaded.pairAt / kPerRound + 1) return false;
  }
  state = loaded;
  return true;
}

}  // namespace polyominopanic
