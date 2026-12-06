// Settler Dice's save packing, checked on the PC.
#include <cstdio>
#include <cstring>

#include "settlerdice_rules.h"
#include "settlerdice_save.h"

using namespace settlerdice;

namespace {

int checks = 0;
int failures = 0;

void check(bool ok, const char* what, int line) {
  checks++;
  if (ok) return;
  failures++;
  std::printf("FAIL line %d: %s\n", line, what);
}
#define CHECK(expr) check((expr), #expr, __LINE__)

bool same(const Turn& a, const Turn& b) {
  return a.rolls == b.rolls && std::memcmp(a.face, b.face, kDice) == 0 && std::memcmp(a.row, b.row, kDice) == 0 &&
         std::memcmp(a.slot, b.slot, kDice) == 0 && std::memcmp(a.partner, b.partner, kDice) == 0;
}

// Two rolls in, a road built with a gold trade, and ore set aside for a city.
Turn sample() {
  Turn t;
  // Brick, lumber, gold, gold, ore, wool: base-6 digits in die order.
  roll(t, Brick + 6 * (Lumber + 6 * (Gold + 6 * (Gold + 6 * (Ore + 6 * Wool)))));
  drop(t, 0, Road);
  drop(t, 4, City);
  roll(t, Lumber + 6 * (Gold + 6 * (Gold + 6 * Grain)));  // dice 1, 2, 3, 5
  drop(t, 2, Road);  // the road's lumber bought with gold: die 3 is spent
  return t;
}

void testRoundTrip() {
  const Turn t = sample();
  CHECK(t.rolls == 2 && traded(t));
  uint8_t data[SAVE_BYTES];
  CHECK(pack(t, data) == SAVE_BYTES);
  Turn back;
  CHECK(unpack(SAVE_VERSION, data, SAVE_BYTES, back));
  CHECK(same(t, back));
}

void testRejects() {
  const Turn t = sample();
  uint8_t data[SAVE_BYTES];
  pack(t, data);
  Turn out;
  const Turn fresh;

  CHECK(!unpack(SAVE_VERSION + 1, data, SAVE_BYTES, out));
  CHECK(!unpack(SAVE_VERSION, data, SAVE_BYTES - 1, out));

  uint8_t bad[SAVE_BYTES];
  std::memcpy(bad, data, SAVE_BYTES);
  bad[0] = 0;  // never rolled: no save
  CHECK(!unpack(SAVE_VERSION, bad, SAVE_BYTES, out));
  bad[0] = 4;
  CHECK(!unpack(SAVE_VERSION, bad, SAVE_BYTES, out));

  std::memcpy(bad, data, SAVE_BYTES);
  bad[1] = 9;  // die 0's face
  CHECK(!unpack(SAVE_VERSION, bad, SAVE_BYTES, out));

  std::memcpy(bad, data, SAVE_BYTES);
  bad[2] = 7;  // die 0's row
  CHECK(!unpack(SAVE_VERSION, bad, SAVE_BYTES, out));

  std::memcpy(bad, data, SAVE_BYTES);
  bad[1] = Ore;  // ore where the road wants brick
  CHECK(!unpack(SAVE_VERSION, bad, SAVE_BYTES, out));

  std::memcpy(bad, data, SAVE_BYTES);
  bad[4 + 4 * 2] = 5;  // die 2's trade spends wool
  CHECK(!unpack(SAVE_VERSION, bad, SAVE_BYTES, out));

  // Nothing rejected touched the turn.
  CHECK(same(out, fresh));
}

}  // namespace

int main() {
  testRoundTrip();
  testRejects();
  std::printf("settlerdice save: %d checks, %d failed\n", checks, failures);
  return failures == 0 ? 0 : 1;
}
