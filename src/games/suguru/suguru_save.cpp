#include "suguru_save.h"

namespace suguru {

size_t pack(const State& state, uint8_t* out) {
  size_t at = 0;
  out[at++] = state.bank;
  for (int b = 0; b < kBanks; b++) out[at++] = state.place[b];
  out[at++] = state.check ? 1 : 0;
  for (int b = 0; b < kBanks; b++) {
    for (int k = 0; k < kDoneBytes; k++) out[at++] = state.done[b][k];
  }
  for (int i = 0; i < cellCount(state); i++) out[at++] = state.cells[i];
  return at;
}

bool unpack(uint8_t version, const uint8_t* in, size_t size, State& state) {
  if (version != 1 && version != SAVE_VERSION) return false;
  const size_t header = version == 1 ? SAVE_HEADER_V1 : SAVE_HEADER;
  if (size < header) return false;
  State s;
  size_t at = 0;
  s.bank = in[at++];
  if (s.bank >= kBanks) return false;
  for (int b = 0; b < kBanks; b++) {
    s.place[b] = in[at++];
    if (s.place[b] >= kBankPuzzles) return false;
  }
  const uint8_t check = in[at++];
  if (check > 1) return false;
  s.check = check == 1;
  if (version == SAVE_VERSION) {
    for (int b = 0; b < kBanks; b++) {
      for (int k = 0; k < kDoneBytes; k++) s.done[b][k] = in[at++];
    }
  }

  loadPuzzle(s);
  if (size != header + static_cast<size_t>(cellCount(s))) return false;
  for (int i = 0; i < cellCount(s); i++) {
    const uint8_t v = in[at++];
    if (v > kMaxDigit) return false;
    if (isGiven(s, i) && v != s.puzzle.givens[i]) return false;
    s.cells[i] = v;
  }
  s.solved = solved(s.puzzle, s.cells);
  // A version 1 save solved on the board marks that one, at least.
  if (s.solved) markDone(s);
  state = s;
  return true;
}

}  // namespace suguru
