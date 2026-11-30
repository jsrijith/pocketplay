#include "minesudoku_save.h"

namespace minesudoku {

size_t pack(const Saved& saved, uint8_t* out) {
  out[0] = saved.level;
  out[1] = saved.volume;
  out[2] = saved.book;
  out[3] = saved.puzzle;
  out[4] = saved.playing ? 1 : 0;
  for (size_t k = 0; k < kMarkBytes; k++) out[5 + k] = 0;
  for (int i = 0; i < kCells; i++) {
    out[5 + i / 4] = static_cast<uint8_t>(out[5 + i / 4] | ((saved.board.mark[i] & 3) << ((i % 4) * 2)));
  }
  return SAVE_BYTES;
}

bool unpack(uint8_t version, const uint8_t* in, size_t size, Saved& saved) {
  if (version != SAVE_VERSION || size != SAVE_BYTES) return false;
  Saved s;
  s.level = in[0];
  s.volume = in[1];
  s.book = in[2];
  s.puzzle = in[3];
  if (s.level >= kLevels || s.volume >= kVolumes || s.book >= kBooks || s.puzzle >= kPerBook || in[4] > 1) return false;
  s.playing = in[4] == 1;
  for (int i = 0; i < kCells; i++) {
    const uint8_t mark = (in[5 + i / 4] >> ((i % 4) * 2)) & 3;
    if (mark > Clear) return false;
    s.board.mark[i] = mark;
  }
  // The spare bits after the last square are always 0.
  if (in[5 + kMarkBytes - 1] >> ((kCells % 4) * 2) != 0) return false;
  saved = s;
  return true;
}

size_t packSolved(const Solved& solved, uint8_t* out) {
  out[0] = SOLVED_VERSION;
  for (int k = 0; k < kSolvedBytes; k++) out[1 + k] = solved.bits[k];
  return SOLVED_BYTES;
}

bool unpackSolved(const uint8_t* in, size_t size, Solved& solved) {
  if (size != SOLVED_BYTES || in[0] != SOLVED_VERSION) return false;
  // 7200 bits fill 900 bytes exactly, so every byte is in range.
  static_assert(kSolvedBits % 8 == 0, "no spare bits to check");
  for (int k = 0; k < kSolvedBytes; k++) solved.bits[k] = in[1 + k];
  return true;
}

}  // namespace minesudoku
