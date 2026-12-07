#include "patchworkdoodle_save.h"

namespace patchworkdoodle {

namespace {

void putSeed(uint32_t seed, uint8_t* out) {
  for (int i = 0; i < 4; i++) out[i] = static_cast<uint8_t>(seed >> (8 * i));
}

uint32_t getSeed(const uint8_t* in) {
  uint32_t seed = 0;
  for (int i = 0; i < 4; i++) seed |= static_cast<uint32_t>(in[i]) << (8 * i);
  return seed;
}

// The table has to hold cards the play deck has dealt, each once, and as many as the round can
// have left.
bool tableValid(const State& s) {
  if (s.phase == Phase::Starter) {
    if (s.round != 0 || s.play.drawn != 0 || s.marker != kBeforeFirst || s.picked || s.die != 0) return false;
    for (uint8_t card : s.slots) {
      if (card != kEmpty) return false;
    }
    return true;
  }
  if (s.round < 1 || s.round > kRounds) return false;
  if (s.play.drawn != kSlots + (s.round - 1) * kNewPerRound) return false;
  uint8_t dealt[kPlayCount];
  order(s.play, kPlayCount, dealt);
  bool seen[kPlayCount] = {};
  for (uint8_t card : s.slots) {
    if (card == kEmpty) continue;
    bool fromDeck = false;
    for (int i = 0; i < s.play.drawn; i++) fromDeck = fromDeck || dealt[i] == card;
    if (!fromDeck || seen[card]) return false;
    seen[card] = true;
  }
  const int onTable = cardsOnTable(s);
  if (onTable < roundEndsAt(s.round) || (s.picked && onTable == roundEndsAt(s.round))) return false;
  if (s.die > 3) return false;
  if (s.marker == kBeforeFirst) return !s.picked && s.die == 0 && onTable == kSlots;
  if (s.marker < 0 || s.marker >= kSlots || s.die == 0) return false;
  // The marker is on its picked card, or in the place a removed card left.
  return s.picked == (s.slots[s.marker] != kEmpty);
}

}  // namespace

size_t pack(const State& s, uint8_t* out) {
  size_t n = 0;
  out[n++] = static_cast<uint8_t>(s.phase);
  putSeed(s.starter.seed, out + n);
  n += 4;
  out[n++] = s.starter.drawn;
  putSeed(s.play.seed, out + n);
  n += 4;
  out[n++] = s.play.drawn;
  out[n++] = s.round;
  for (uint8_t card : s.slots) out[n++] = card;
  out[n++] = s.marker == kBeforeFirst ? 0xFF : static_cast<uint8_t>(s.marker);
  out[n++] = s.picked ? 1 : 0;
  out[n++] = s.die;
  return n;
}

bool unpack(uint8_t version, const uint8_t* in, size_t size, State& state) {
  if (version != SAVE_VERSION || size != SAVE_SIZE) return false;
  State s;
  size_t n = 0;
  if (in[n] > static_cast<uint8_t>(Phase::Play)) return false;
  s.phase = static_cast<Phase>(in[n++]);
  s.starter.seed = getSeed(in + n);
  n += 4;
  s.starter.drawn = in[n++];
  s.play.seed = getSeed(in + n);
  n += 4;
  s.play.drawn = in[n++];
  s.round = in[n++];
  for (uint8_t& card : s.slots) {
    card = in[n++];
    if (card != kEmpty && card >= kPlayCount) return false;
  }
  const uint8_t marker = in[n++];
  if (marker != 0xFF && marker >= kSlots) return false;
  s.marker = marker == 0xFF ? kBeforeFirst : static_cast<int8_t>(marker);
  if (in[n] > 1) return false;
  s.picked = in[n++] == 1;
  s.die = in[n++];
  if (s.starter.seed == 0 || s.play.seed == 0 || s.starter.drawn > kStarterCount) return false;
  if (!tableValid(s)) return false;
  state = s;
  return true;
}

}  // namespace patchworkdoodle
