#include "minesudoku_save.h"

namespace minesudoku {

size_t pack(const Saved& saved, uint8_t* out) {
  size_t at = 0;
  out[at++] = saved.level;
  out[at++] = saved.volume;
  for (int l = 0; l < kLevels; l++) {
    for (int v = 0; v < kVolumes; v++) {
      out[at++] = static_cast<uint8_t>(saved.place[l][v] & 0xFF);
      out[at++] = static_cast<uint8_t>(saved.place[l][v] >> 8);
    }
  }
  for (size_t k = 0; k < kMarkBytes; k++) out[at + k] = 0;
  for (int i = 0; i < kCells; i++) {
    out[at + i / 4] = static_cast<uint8_t>(out[at + i / 4] | ((saved.board.mark[i] & 3) << ((i % 4) * 2)));
  }
  return SAVE_BYTES;
}

bool unpack(uint8_t version, const uint8_t* in, size_t size, Saved& saved) {
  if (version != SAVE_VERSION || size != SAVE_BYTES) return false;
  Saved s;
  size_t at = 0;
  s.level = in[at++];
  s.volume = in[at++];
  if (s.level >= kLevels || s.volume >= kVolumes) return false;
  for (int l = 0; l < kLevels; l++) {
    for (int v = 0; v < kVolumes; v++) {
      s.place[l][v] = static_cast<uint16_t>(in[at] | (in[at + 1] << 8));
      at += 2;
      if (s.place[l][v] >= kPerVolume) return false;
    }
  }
  for (int i = 0; i < kCells; i++) {
    const uint8_t mark = (in[at + i / 4] >> ((i % 4) * 2)) & 3;
    if (mark > Clear) return false;
    s.board.mark[i] = mark;
  }
  // The spare bits after the last square are always 0.
  if (in[at + kMarkBytes - 1] >> ((kCells % 4) * 2) != 0) return false;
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
