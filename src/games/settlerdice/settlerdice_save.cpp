#include "settlerdice_save.h"

namespace settlerdice {

size_t pack(const Turn& turn, uint8_t* out) {
  out[0] = turn.rolls;
  for (int d = 0; d < kDice; d++) {
    out[1 + 4 * d] = turn.face[d];
    out[2 + 4 * d] = turn.row[d];
    out[3 + 4 * d] = turn.slot[d];
    out[4 + 4 * d] = turn.partner[d];
  }
  return SAVE_BYTES;
}

bool unpack(uint8_t version, const uint8_t* in, size_t size, Turn& turn) {
  if (version != SAVE_VERSION || size != SAVE_BYTES) return false;
  Turn t;
  t.rolls = in[0];
  for (int d = 0; d < kDice; d++) {
    t.face[d] = in[1 + 4 * d];
    t.row[d] = in[2 + 4 * d];
    t.slot[d] = in[3 + 4 * d];
    t.partner[d] = in[4 + 4 * d];
  }
  if (t.rolls == 0 || !valid(t)) return false;
  turn = t;
  return true;
}

}  // namespace settlerdice
