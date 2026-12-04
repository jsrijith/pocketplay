#include "shikaku_save.h"

namespace shikaku {

size_t pack(const State& state, uint8_t* out) {
  size_t at = 0;
  out[at++] = state.level;
  for (int l = 0; l < kSizes; l++) out[at++] = state.place[l];
  for (int l = 0; l < kSizes; l++) {
    for (int k = 0; k < kDoneBytes; k++) out[at++] = state.done[l][k];
  }
  return at + static_cast<size_t>(state.board.save(out + at, static_cast<int>(SAVE_MAX - at)));
}

bool unpack(uint8_t version, const uint8_t* in, size_t size, State& state) {
  if (version != SAVE_VERSION || size < SAVE_HEADER + 1 || size > SAVE_MAX) return false;
  const uint8_t lvl = in[0];
  if (lvl >= kSizes) return false;
  for (int l = 0; l < kSizes; l++) {
    if (in[1 + l] >= kPerSize) return false;
  }
  for (int l = 0; l < kSizes; l++) {
    for (int p = kPerSize; p < kDoneBytes * 8; p++) {
      if ((in[1 + kSizes + l * kDoneBytes + p / 8] >> (p % 8)) & 1) return false;
    }
  }
  // The rectangles are checked against the board before anything changes. restore() lays them
  // through tap(), which takes away any a later one overlaps, so fewer coming out than went in
  // means two overlapped.
  Shikaku board;
  board.load(boardOf(lvl, in[1 + lvl]));
  const uint8_t* rects = in + SAVE_HEADER;
  if (!board.restore(rects, static_cast<int>(size - SAVE_HEADER)) || board.count != rects[0]) return false;

  state.level = lvl;
  for (int l = 0; l < kSizes; l++) state.place[l] = in[1 + l];
  for (int l = 0; l < kSizes; l++) {
    for (int k = 0; k < kDoneBytes; k++) state.done[l][k] = in[1 + kSizes + l * kDoneBytes + k];
  }
  loadPuzzle(state);
  state.board = board;
  settle(state);
  return true;
}

}  // namespace shikaku
