#include "knightstour_save.h"

namespace knightstour {

size_t pack(const State& state, uint8_t* out) {
  size_t at = 0;
  out[at++] = state.size;
  for (int k = 0; k < kSizes; k++) {
    out[at++] = state.best[k];
    out[at++] = static_cast<uint8_t>(state.tours[k] >> 8);
    out[at++] = static_cast<uint8_t>(state.tours[k] & 0xFF);
  }
  out[at++] = static_cast<uint8_t>(state.board.length);
  for (int k = 0; k < state.board.length; k++) out[at++] = state.board.path[k];
  return at;
}

bool unpack(uint8_t version, const uint8_t* in, size_t size, State& state) {
  if (version != SAVE_VERSION || size < SAVE_HEADER) return false;
  const uint8_t sz = in[0];
  if (sz >= kSizes) return false;
  for (int k = 0; k < kSizes; k++) {
    if (in[1 + k * 3] > sideOf(k) * sideOf(k)) return false;
  }
  const int length = in[SAVE_HEADER - 1];
  if (size != SAVE_HEADER + static_cast<size_t>(length)) return false;
  // The path is played onto an empty board, so it's checked by the same rules as a tap.
  Board board;
  clear(board, sideOf(sz));
  if (length > cells(board)) return false;
  for (int k = 0; k < length; k++) {
    const int cell = in[SAVE_HEADER + k];
    if (!canGo(board, cell)) return false;
    go(board, cell);
  }

  state.size = sz;
  for (int k = 0; k < kSizes; k++) {
    state.best[k] = in[1 + k * 3];
    state.tours[k] = static_cast<uint16_t>((in[2 + k * 3] << 8) | in[3 + k * 3]);
  }
  newBoard(state);
  state.board = board;
  return true;
}

}  // namespace knightstour
