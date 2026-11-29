#include "hashi_save.h"

namespace hashi {

size_t pack(const State& state, uint8_t* out) {
  size_t at = 0;
  out[at++] = state.level;
  for (int l = 0; l < kLevels; l++) out[at++] = state.place[l];
  for (int l = 0; l < kLevels; l++) {
    for (int k = 0; k < kDoneBytes; k++) out[at++] = state.done[l][k];
  }
  out[at++] = static_cast<uint8_t>(state.puzzle.edgeCount);
  for (int e = 0; e < state.puzzle.edgeCount; e++) out[at++] = state.bridges.count[e];
  return at;
}

bool unpack(uint8_t version, const uint8_t* in, size_t size, State& state) {
  if (version != SAVE_VERSION || size < SAVE_HEADER) return false;
  const uint8_t lvl = in[0];
  if (lvl >= kLevels) return false;
  for (int l = 0; l < kLevels; l++) {
    if (in[1 + l] >= kBankPuzzles) return false;
  }
  // The bridges are checked against the puzzle before anything changes.
  Puzzle p;
  if (!parse(level(lvl).lines[in[1 + lvl]], level(lvl).n, p)) return false;
  const int edges = in[SAVE_HEADER - 1];
  if (edges != p.edgeCount || size != SAVE_HEADER + static_cast<size_t>(edges)) return false;
  Bridges br;
  for (int e = 0; e < edges; e++) {
    const uint8_t v = in[SAVE_HEADER + e];
    if (v > 2) return false;
    br.count[e] = v;
  }
  for (int e = 0; e < edges; e++) {
    if (br.count[e] > 0 && blocked(p, br, e)) return false;
  }

  state.level = lvl;
  for (int l = 0; l < kLevels; l++) state.place[l] = in[1 + l];
  for (int l = 0; l < kLevels; l++) {
    for (int k = 0; k < kDoneBytes; k++) state.done[l][k] = in[1 + kLevels + l * kDoneBytes + k];
  }
  loadPuzzle(state);
  state.bridges = br;
  settle(state);
  return true;
}

}  // namespace hashi
