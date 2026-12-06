#pragma once

#include <cstdint>

// Settler Dice: six resource dice for a dice-and-paper settling game, and a table that shows
// what a turn's dice will build. The board and the score stay on paper. No screen or card,
// so it can be tested off the device. A roll takes a random number and never reaches for the
// hardware's itself.
//
// A turn is up to three rolls. The first throws all six dice; each later one throws only the
// dice still in the tray. Putting a die in the table sets it aside, and taking it back out
// puts it in the tray to be thrown again.
//
// Gold builds nothing. Once rolling is over, two gold buy one resource: one gold die turns to
// that resource and the other is spent for the turn. Here a trade happens by dropping a gold
// die into the table while a second gold waits in the tray, and a trade ends the rolling.
namespace settlerdice {

enum Face : uint8_t { Ore, Grain, Wool, Lumber, Brick, Gold };
enum Build : uint8_t { Road, Knight, Settlement, City };

constexpr int kDice = 6;
constexpr int kFaces = 6;
constexpr int kBuilds = 4;
constexpr int kRolls = 3;
constexpr int kSlots = 6;           // the most slots a row of the table has
constexpr uint8_t kTray = 0xFF;     // a die's row while it's in the tray
constexpr uint8_t kNone = 0xFF;     // no trade partner

constexpr const char* kFaceNames[kFaces] = {"ORE", "GRAIN", "WOOL", "LUMBER", "BRICK", "GOLD"};
constexpr const char* kBuildNames[kBuilds] = {"ROAD", "KNIGHT", "SETTLEMENT", "CITY"};

// What one of each build costs, in the order its slots are drawn, and how many of it fit a
// row's six slots.
constexpr uint8_t kCost[kBuilds][5] = {
    {Brick, Lumber},
    {Ore, Wool, Grain},
    {Brick, Lumber, Wool, Grain},
    {Ore, Ore, Ore, Grain, Grain},
};
constexpr int kCostSize[kBuilds] = {2, 3, 4, 5};
constexpr int kCopies[kBuilds] = {3, 2, 1, 1};

inline int slotCount(int build) { return kCostSize[build] * kCopies[build]; }
inline uint8_t slotResource(int build, int slot) { return kCost[build][slot % kCostSize[build]]; }

struct Turn {
  uint8_t rolls = 0;              // 0 before the first roll
  uint8_t face[kDice] = {};
  uint8_t row[kDice] = {kTray, kTray, kTray, kTray, kTray, kTray};
  uint8_t slot[kDice] = {};
  uint8_t partner[kDice] = {kNone, kNone, kNone, kNone, kNone, kNone};  // a traded die's spent gold
};

inline bool inTray(const Turn& t, int die) { return t.row[die] == kTray; }

inline bool spent(const Turn& t, int die) {
  for (int d = 0; d < kDice; d++) {
    if (t.partner[d] == die) return true;
  }
  return false;
}

inline bool traded(const Turn& t) {
  for (int d = 0; d < kDice; d++) {
    if (t.partner[d] != kNone) return true;
  }
  return false;
}

// A die that can be picked up from the tray: rolled, there, and not spent in a trade.
inline bool usable(const Turn& t, int die) { return t.rolls > 0 && inTray(t, die) && !spent(t, die); }

inline int trayCount(const Turn& t) {
  int n = 0;
  for (int d = 0; d < kDice; d++) n += inTray(t, d) ? 1 : 0;
  return n;
}

// Rolling ends after the third roll, or with the first trade.
inline bool rollingOver(const Turn& t) { return t.rolls >= kRolls || traded(t); }
inline bool canRoll(const Turn& t) { return !rollingOver(t) && trayCount(t) > 0; }

// The die in a slot of the table, or -1.
inline int occupant(const Turn& t, int build, int slot) {
  for (int d = 0; d < kDice; d++) {
    if (t.row[d] == build && t.slot[d] == slot) return d;
  }
  return -1;
}

inline int filledInCopy(const Turn& t, int build, int copy) {
  int n = 0;
  for (int s = copy * kCostSize[build]; s < (copy + 1) * kCostSize[build]; s++) n += occupant(t, build, s) >= 0 ? 1 : 0;
  return n;
}

inline bool copyComplete(const Turn& t, int build, int copy) { return filledInCopy(t, build, copy) == kCostSize[build]; }

// How many copies of a build the table shows: the first always, and each next one once the
// one before is complete, or while it holds a die.
inline int copiesShown(const Turn& t, int build) {
  int shown = 1;
  while (shown < kCopies[build] && (copyComplete(t, build, shown - 1) || filledInCopy(t, build, shown) > 0)) shown++;
  return shown;
}

inline int completed(const Turn& t, int build) {
  int n = 0;
  for (int c = 0; c < kCopies[build]; c++) n += copyComplete(t, build, c) ? 1 : 0;
  return n;
}

// Throws every die in the tray, from one random number: a base-6 digit a die.
inline bool roll(Turn& t, uint32_t random) {
  if (!canRoll(t)) return false;
  for (int d = 0; d < kDice; d++) {
    if (!inTray(t, d)) continue;
    t.face[d] = static_cast<uint8_t>(random % kFaces);
    random /= kFaces;
  }
  t.rolls++;
  return true;
}

enum class Drop : uint8_t { Placed, Traded, NoRoom, NeedsGold, Refused };

// The first open slot of a build, among the copies shown, that takes `resource`, or any
// resource when `resource` is kFaces. -1 if there's none.
inline int openSlot(const Turn& t, int build, int resource) {
  const int last = copiesShown(t, build) * kCostSize[build];
  for (int s = 0; s < last; s++) {
    if (occupant(t, build, s) >= 0) continue;
    if (resource == kFaces || slotResource(build, s) == resource) return s;
  }
  return -1;
}

// Puts a die from the tray into a build's row. A gold die needs a second gold in the tray,
// which it spends, and it turns to the resource of the row's first open slot.
inline Drop drop(Turn& t, int die, int build) {
  if (die < 0 || die >= kDice || build < 0 || build >= kBuilds || !usable(t, die)) return Drop::Refused;
  if (t.face[die] != Gold) {
    const int s = openSlot(t, build, t.face[die]);
    if (s < 0) return Drop::NoRoom;
    t.row[die] = static_cast<uint8_t>(build);
    t.slot[die] = static_cast<uint8_t>(s);
    return Drop::Placed;
  }
  int other = -1;
  for (int d = 0; d < kDice && other < 0; d++) {
    if (d != die && usable(t, d) && t.face[d] == Gold) other = d;
  }
  if (other < 0) return Drop::NeedsGold;
  const int s = openSlot(t, build, kFaces);
  if (s < 0) return Drop::NoRoom;
  t.face[die] = slotResource(build, s);
  t.row[die] = static_cast<uint8_t>(build);
  t.slot[die] = static_cast<uint8_t>(s);
  t.partner[die] = static_cast<uint8_t>(other);
  return Drop::Traded;
}

// Takes a die out of the table, back to the tray. A traded die turns back to gold, and its
// spent partner is free again.
inline bool lift(Turn& t, int die) {
  if (die < 0 || die >= kDice || inTray(t, die)) return false;
  t.row[die] = kTray;
  t.slot[die] = 0;
  if (t.partner[die] != kNone) {
    t.face[die] = Gold;
    t.partner[die] = kNone;
  }
  return true;
}

// Whether a turn could have come about by play: every value in range, a slot's die matching
// its resource, one die a slot, no gold in the table, and every trade spending a gold from
// the tray that nothing else spends.
inline bool valid(const Turn& t) {
  if (t.rolls > kRolls) return false;
  for (int d = 0; d < kDice; d++) {
    if (t.face[d] >= kFaces) return false;
    if (t.rolls == 0 && (t.row[d] != kTray || t.partner[d] != kNone)) return false;
    if (t.row[d] == kTray) {
      if (t.slot[d] != 0 || t.partner[d] != kNone) return false;
      continue;
    }
    if (t.row[d] >= kBuilds || t.slot[d] >= slotCount(t.row[d])) return false;
    if (t.face[d] != slotResource(t.row[d], t.slot[d])) return false;
    for (int e = d + 1; e < kDice; e++) {
      if (t.row[e] == t.row[d] && t.slot[e] == t.slot[d]) return false;
    }
    const uint8_t p = t.partner[d];
    if (p == kNone) continue;
    if (p >= kDice || p == d || t.row[p] != kTray || t.face[p] != Gold) return false;
    for (int e = 0; e < kDice; e++) {
      if (e != d && t.partner[e] == p) return false;
    }
  }
  return true;
}

inline void reset(Turn& t) { t = Turn{}; }

}  // namespace settlerdice
