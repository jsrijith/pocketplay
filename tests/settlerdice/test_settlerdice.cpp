// Settler Dice's rolls, build table and gold trades, checked on the PC.
#include <cstdio>
#include <initializer_list>

#include "settlerdice_rules.h"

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

// The random number that rolls the tray's dice to `faces`, in die order.
uint32_t randomFor(std::initializer_list<int> faces) {
  uint32_t r = 0;
  uint32_t place = 1;
  for (int f : faces) {
    r += static_cast<uint32_t>(f) * place;
    place *= kFaces;
  }
  return r;
}

// Every die is in the tray or in exactly one slot, and the turn is one play can reach.
bool sound(const Turn& t) {
  if (!valid(t)) return false;
  for (int b = 0; b < kBuilds; b++) {
    for (int s = 0; s < slotCount(b); s++) {
      int n = 0;
      for (int d = 0; d < kDice; d++) n += (t.row[d] == b && t.slot[d] == s) ? 1 : 0;
      if (n > 1) return false;
    }
  }
  return true;
}

void testRolls() {
  Turn t;
  CHECK(canRoll(t) && !rollingOver(t));
  CHECK(!usable(t, 0));  // nothing to pick before the first roll
  CHECK(roll(t, randomFor({Ore, Grain, Wool, Lumber, Brick, Gold})));
  CHECK(t.rolls == 1);
  CHECK(t.face[0] == Ore && t.face[3] == Lumber && t.face[5] == Gold);

  // Brick and lumber set aside as a road; the second roll throws the other four only.
  CHECK(drop(t, 4, Road) == Drop::Placed);
  CHECK(drop(t, 3, Road) == Drop::Placed);
  CHECK(roll(t, randomFor({Grain, Grain, Grain, Grain})));
  CHECK(t.face[4] == Brick && t.face[3] == Lumber);
  CHECK(t.face[0] == Grain && t.face[1] == Grain && t.face[2] == Grain && t.face[5] == Grain);

  // A set-aside die picked up again is thrown with the rest.
  CHECK(lift(t, 4));
  CHECK(roll(t, randomFor({Ore, Ore, Ore, Ore, Ore})));
  CHECK(t.face[4] == Ore && t.face[3] == Lumber);
  CHECK(t.rolls == 3 && rollingOver(t) && !canRoll(t));
  CHECK(!roll(t, 0));  // no fourth roll
  CHECK(t.rolls == 3);
  CHECK(sound(t));
}

void testEmptyTray() {
  Turn t;
  CHECK(roll(t, randomFor({Brick, Lumber, Brick, Lumber, Brick, Lumber})));
  for (int d = 0; d < kDice; d++) CHECK(drop(t, d, Road) == Drop::Placed);
  CHECK(completed(t, Road) == 3);
  CHECK(trayCount(t) == 0 && !canRoll(t));  // three roads, nothing left to throw
  CHECK(!roll(t, 0));
}

void testMatching() {
  Turn t;
  CHECK(roll(t, randomFor({Ore, Ore, Ore, Grain, Grain, Wool})));
  CHECK(drop(t, 0, Road) == Drop::NoRoom);  // a road takes no ore
  CHECK(inTray(t, 0));
  CHECK(drop(t, 0, City) == Drop::Placed && t.slot[0] == 0);
  CHECK(drop(t, 1, City) == Drop::Placed && t.slot[1] == 1);
  CHECK(drop(t, 3, City) == Drop::Placed && t.slot[3] == 3);  // grain skips to its own slots
  CHECK(drop(t, 2, City) == Drop::Placed && t.slot[2] == 2);
  CHECK(!copyComplete(t, City, 0));
  CHECK(drop(t, 4, City) == Drop::Placed);
  CHECK(copyComplete(t, City, 0) && completed(t, City) == 1);
  CHECK(drop(t, 5, City) == Drop::NoRoom);  // one city a turn, and no wool in it anyway
  CHECK(drop(t, 0, Knight) == Drop::Refused);  // already in the table
  CHECK(drop(t, 6, Knight) == Drop::Refused && drop(t, -1, Knight) == Drop::Refused);
  CHECK(drop(t, 5, 4) == Drop::Refused);
  CHECK(sound(t));
}

void testRepeats() {
  Turn t;
  CHECK(roll(t, randomFor({Ore, Wool, Grain, Ore, Wool, Grain})));
  CHECK(copiesShown(t, Knight) == 1);
  CHECK(drop(t, 0, Knight) == Drop::Placed);
  CHECK(drop(t, 1, Knight) == Drop::Placed);
  CHECK(drop(t, 3, Knight) == Drop::NoRoom);  // the second knight shows only once the first is done
  CHECK(drop(t, 2, Knight) == Drop::Placed);
  CHECK(copiesShown(t, Knight) == 2);
  CHECK(drop(t, 3, Knight) == Drop::Placed && t.slot[3] == 3);
  CHECK(drop(t, 4, Knight) == Drop::Placed && drop(t, 5, Knight) == Drop::Placed);
  CHECK(completed(t, Knight) == 2);

  // Taking a die out of the first knight reopens it, and its place is filled first.
  CHECK(lift(t, 1));
  CHECK(completed(t, Knight) == 1 && copiesShown(t, Knight) == 2);
  CHECK(drop(t, 1, Knight) == Drop::Placed && t.slot[1] == 1);
  CHECK(lift(t, 1) && inTray(t, 1));
  CHECK(!lift(t, 1));  // already in the tray
  CHECK(sound(t));
}

void testGold() {
  Turn t;
  CHECK(roll(t, randomFor({Gold, Brick, Ore, Ore, Ore, Ore})));
  CHECK(drop(t, 0, Road) == Drop::NeedsGold);  // one gold buys nothing
  CHECK(inTray(t, 0) && t.face[0] == Gold && !traded(t));

  CHECK(roll(t, randomFor({Gold, Brick, Gold, Grain, Grain, Ore})));
  CHECK(drop(t, 1, Road) == Drop::Placed);  // brick into the first road
  CHECK(drop(t, 0, Road) == Drop::Traded);  // gold buys its lumber
  CHECK(t.face[0] == Lumber && t.row[0] == Road && t.slot[0] == 1);
  CHECK(t.partner[0] == 2 && spent(t, 2) && inTray(t, 2));
  CHECK(!usable(t, 2) && drop(t, 2, Road) == Drop::Refused);  // the spent gold can't be used
  CHECK(completed(t, Road) == 1);
  CHECK(traded(t) && rollingOver(t) && !canRoll(t) && !roll(t, 0));  // trading ends the rolling
  CHECK(t.rolls == 2);
  CHECK(sound(t));

  // Taking the bought die back undoes the trade, and rolling is open again.
  CHECK(lift(t, 0));
  CHECK(t.face[0] == Gold && inTray(t, 0) && !spent(t, 2) && !traded(t));
  CHECK(canRoll(t));
  CHECK(sound(t));
}

void testSixGold() {
  Turn t;
  CHECK(roll(t, randomFor({Gold, Gold, Gold, Gold, Gold, Gold})));
  CHECK(drop(t, 0, City) == Drop::Traded && t.face[0] == Ore);
  CHECK(drop(t, 1, City) == Drop::Refused);  // spent by the first trade
  CHECK(drop(t, 2, City) == Drop::Traded && t.slot[2] == 1);
  CHECK(drop(t, 4, City) == Drop::Traded && t.slot[4] == 2);
  int left = 0;
  for (int d = 0; d < kDice; d++) left += usable(t, d) ? 1 : 0;
  CHECK(left == 0);  // three trades use all six
  CHECK(sound(t));
}

void testValid() {
  Turn t;
  CHECK(valid(t));
  t.rolls = 4;
  CHECK(!valid(t));

  t = Turn{};
  t.row[0] = Road;  // in the table before any roll
  CHECK(!valid(t));

  Turn base;
  CHECK(roll(base, randomFor({Brick, Lumber, Gold, Gold, Ore, Wool})));
  CHECK(drop(base, 0, Road) == Drop::Placed);
  CHECK(drop(base, 2, Road) == Drop::Traded);
  CHECK(valid(base));

  Turn bad = base;
  bad.face[0] = Ore;  // ore in a brick slot
  CHECK(!valid(bad));
  bad = base;
  bad.slot[2] = 0;  // two dice in one slot
  CHECK(!valid(bad));
  bad = base;
  bad.face[3] = Ore;  // the spent die isn't gold
  CHECK(!valid(bad));
  bad = base;
  bad.partner[2] = 2;  // spends itself
  CHECK(!valid(bad));
  bad = base;
  bad.row[0] = kTray;
  bad.slot[0] = 0;
  bad.partner[0] = 3;  // a die in the tray with a trade
  CHECK(!valid(bad));
  bad = base;
  bad.slot[0] = 6;  // past the row's slots
  CHECK(!valid(bad));
  bad = base;
  bad.row[4] = City;
  bad.slot[4] = 0;
  bad.partner[4] = 3;  // two trades spending the same gold
  CHECK(!valid(bad));
  bad = base;
  bad.face[1] = 6;
  CHECK(!valid(bad));
}

}  // namespace

int main() {
  testRolls();
  testEmptyTray();
  testMatching();
  testRepeats();
  testGold();
  testSixGold();
  testValid();
  std::printf("settlerdice rules: %d checks, %d failed\n", checks, failures);
  return failures == 0 ? 0 : 1;
}
