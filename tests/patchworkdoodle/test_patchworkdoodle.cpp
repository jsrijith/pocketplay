// Patchwork Doodle with no panel: the shapes match the cards, the marker counts and wraps, the
// rounds end where they should and carry two cards on, the die is fair, and the save.
#include <cstdio>
#include <cstring>

#include "patchworkdoodle_cards.h"
#include "patchworkdoodle_rules.h"
#include "patchworkdoodle_save.h"

using namespace patchworkdoodle;

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    failures++;
  }
}

// The number printed in each card's corner.
constexpr int kPlaySquares[kPlayCount] = {4, 5, 2, 2, 3, 3, 5, 6, 4, 3, 1, 6, 6, 4, 5,
                                          4, 6, 4, 2, 5, 1, 3, 1, 5, 5, 6, 5, 6, 5, 5};

// Every square reaches every other through side-by-side neighbours, and the shape has no empty
// edge row or column.
bool wellFormed(const Shape& s) {
  const int w = width(s), h = height(s);
  if (w > kMaxWidth || h > kMaxHeight) return false;
  for (const char* p = s.rows; *p != '\0'; p++) {
    if (*p != '#' && *p != '.' && *p != '|') return false;
  }
  bool rowUsed[kMaxHeight] = {}, colUsed[kMaxWidth] = {};
  bool seen[kMaxHeight][kMaxWidth] = {};
  int stack[kMaxWidth * kMaxHeight][2];
  int top = 0, found = 0;
  for (int y = 0; y < h; y++) {
    for (int x = 0; x < w; x++) {
      if (!filled(s, x, y)) continue;
      rowUsed[y] = colUsed[x] = true;
      if (top == 0 && found == 0) {
        seen[y][x] = true;
        stack[top][0] = x;
        stack[top][1] = y;
        top++;
      }
    }
  }
  for (int y = 0; y < h; y++) {
    if (!rowUsed[y]) return false;
  }
  for (int x = 0; x < w; x++) {
    if (!colUsed[x]) return false;
  }
  while (top > 0) {
    top--;
    const int x = stack[top][0], y = stack[top][1];
    found++;
    const int dx[] = {1, -1, 0, 0}, dy[] = {0, 0, 1, -1};
    for (int d = 0; d < 4; d++) {
      const int nx = x + dx[d], ny = y + dy[d];
      if (nx < 0 || ny < 0 || nx >= w || ny >= h || seen[ny][nx] || !filled(s, nx, ny)) continue;
      seen[ny][nx] = true;
      stack[top][0] = nx;
      stack[top][1] = ny;
      top++;
    }
  }
  return found == squares(s);
}

void testCards() {
  check(kStarterCount == 10, "ten starter cards");
  check(kPlayCount == 30, "thirty play cards");
  for (const Shape& s : kStarter) {
    check(squares(s) == 7, "a starter card has 7 squares");
    check(wellFormed(s), "a starter shape is whole");
  }
  for (int i = 0; i < kPlayCount; i++) {
    check(squares(kPlay[i]) == kPlaySquares[i], "a play card's squares match its number");
    check(wellFormed(kPlay[i]), "a play shape is whole");
  }
}

State started(uint32_t seed) {
  State s;
  newGame(s, seed, seed * 2654435761u + 7);
  startPlay(s);
  return s;
}

void testStarter() {
  State s;
  newGame(s, 5, 9);
  check(starterCard(s) == -1, "nothing on show before a deal");
  check(shuffleStarter(s, 3) == Change::None, "nothing to shuffle before a deal");
  bool seen[kStarterCount] = {};
  for (int i = 0; i < kStarterCount; i++) {
    check(deal(s) == Change::Redraw, "a deal turns a card");
    const int card = starterCard(s);
    check(card >= 0 && card < kStarterCount && !seen[card], "each starter card once");
    if (card >= 0 && card < kStarterCount) seen[card] = true;
  }
  check(deal(s) == Change::None, "no deal once the starters are out");
  check(shuffleStarter(s, 3) == Change::Redraw && s.starter.drawn == 0, "SHUFFLE puts them back");
  check(roll(s, 1) == Change::None, "no roll before play");
  check(startPlay(s) == Change::Full && s.round == 1 && cardsOnTable(s) == kSlots, "START deals eight");
  check(startPlay(s) == Change::None, "START only once");
  check(deal(s) == Change::None, "no starter deal in play");
}

void testMarker() {
  State s = started(42);
  check(s.marker == kBeforeFirst && !s.picked, "the marker starts before the first card");
  check(remove(s) == Change::None, "nothing to remove before a roll");
  check(roll(s, 1) == Change::Redraw && s.marker == 0 && pickedSlot(s) == 0, "a 1 picks the first card");
  check(roll(s, 2) == Change::None, "no roll while a card is picked");
  check(remove(s) == Change::Redraw && s.slots[0] == kEmpty && s.marker == 0 && !s.picked,
        "REMOVE empties the place and the marker stays");
  roll(s, 3);
  check(s.marker == 3, "counting from an empty place");
  remove(s);
  // Places 0 and 3 are empty: from 3, a 2 skips nothing to reach 5.
  roll(s, 2);
  check(s.marker == 5, "two on from the fourth place");
  remove(s);
  // 6, 7, then wraps past the empty first place to 1.
  roll(s, 3);
  check(s.marker == 1, "the count wraps and skips empty places");
  check(roll(s, 0) == Change::None || s.picked, "a face of 0 never rolls");
}

void testRounds() {
  State s = started(7);
  bool used[kPlayCount] = {};
  for (uint8_t card : s.slots) used[card] = true;
  for (int round = 1; round <= kRounds; round++) {
    check(s.round == round, "round number");
    const int endsAt = roundEndsAt(round);
    check(endsAt == (round == 3 ? 3 : 2), "rounds 1 and 2 end at 2, round 3 at 3");
    int removes = 0;
    while (!roundOver(s)) {
      check(nextRound(s) == Change::None, "no next round mid-round");
      check(roll(s, 1 + removes % 3) == Change::Redraw, "a roll in play");
      const Change change = remove(s);
      removes++;
      check(change == (gameOver(s) ? Change::Full : Change::Redraw), "game over blinks");
    }
    check(removes == kSlots - endsAt, "a round removes all but the last cards");
    check(cardsOnTable(s) == endsAt, "cards left at round end");
    check(roll(s, 1) == Change::None, "no roll once the round is over");
    if (round == kRounds) break;
    check(!gameOver(s), "not over before round 3");
    uint8_t kept[2];
    int k = 0;
    for (uint8_t card : s.slots) {
      if (card != kEmpty) kept[k++] = card;
    }
    check(nextRound(s) == Change::Full, "NEXT ROUND");
    check(s.slots[0] == kept[0] && s.slots[1] == kept[1], "the two left are the first two cards");
    check(s.marker == kBeforeFirst && s.die == 0, "the marker goes back before the first card");
    for (int i = 2; i < kSlots; i++) {
      check(s.slots[i] != kEmpty && !used[s.slots[i]], "new cards are new");
      if (s.slots[i] != kEmpty) used[s.slots[i]] = true;
    }
  }
  check(gameOver(s), "the game ends after round 3");
  check(s.play.drawn == 20, "twenty play cards used");
  check(nextRound(s) == Change::None, "no fourth round");
}

void testDie() {
  check(dieFace(0) == 1 && dieFace(1) == 1 && dieFace(2) == 2 && dieFace(5) == 3, "faces 1,1,2,2,3,3");
  check(dieFace(0xFFFFFFFFu) == 0 && dieFace(0xFFFFFFFCu) == 0 && dieFace(0xFFFFFFFBu) != 0,
        "only the uneven top is thrown back");
  uint32_t x = 2463534242u;
  int counts[4] = {};
  const int kRolls = 600000;
  for (int i = 0; i < kRolls; i++) {
    int face = 0;
    while (face == 0) {
      x ^= x << 13;
      x ^= x >> 17;
      x ^= x << 5;
      face = dieFace(x);
    }
    counts[face]++;
  }
  for (int f = 1; f <= 3; f++) {
    check(counts[f] > kRolls / 3 - 2000 && counts[f] < kRolls / 3 + 2000, "each number a third of the time");
  }
}

bool roundTrip(const State& s) {
  uint8_t data[SAVE_SIZE];
  check(pack(s, data) == SAVE_SIZE, "pack size");
  State back;
  if (!unpack(SAVE_VERSION, data, SAVE_SIZE, back)) return false;
  uint8_t again[SAVE_SIZE];
  pack(back, again);
  return std::memcmp(data, again, SAVE_SIZE) == 0;
}

void testSave() {
  State s;
  newGame(s, 11, 13);
  deal(s);
  check(roundTrip(s), "starter save");
  startPlay(s);
  check(roundTrip(s), "fresh table save");
  roll(s, 2);
  check(roundTrip(s), "picked save");
  remove(s);
  check(roundTrip(s), "removed save");
  while (!roundOver(s)) {
    roll(s, 3);
    remove(s);
  }
  check(roundTrip(s), "round over save");
  nextRound(s);
  check(roundTrip(s), "round 2 save");

  uint8_t data[SAVE_SIZE];
  pack(s, data);
  State out;
  check(!unpack(SAVE_VERSION + 1, data, SAVE_SIZE, out), "wrong version");
  check(!unpack(SAVE_VERSION, data, SAVE_SIZE - 1, out), "short save");
  uint8_t bad[SAVE_SIZE];
  std::memcpy(bad, data, SAVE_SIZE);
  bad[0] = 2;
  check(!unpack(SAVE_VERSION, bad, SAVE_SIZE, out), "bad phase");
  std::memcpy(bad, data, SAVE_SIZE);
  bad[12] = bad[13];  // the same card twice
  check(!unpack(SAVE_VERSION, bad, SAVE_SIZE, out), "a card twice");
  std::memcpy(bad, data, SAVE_SIZE);
  bad[12] = 40;
  check(!unpack(SAVE_VERSION, bad, SAVE_SIZE, out), "a card past the deck");
  std::memcpy(bad, data, SAVE_SIZE);
  bad[11] = 4;
  check(!unpack(SAVE_VERSION, bad, SAVE_SIZE, out), "a fourth round");
  std::memcpy(bad, data, SAVE_SIZE);
  bad[10] = 9;
  check(!unpack(SAVE_VERSION, bad, SAVE_SIZE, out), "dealt count that doesn't match the round");
  std::memcpy(bad, data, SAVE_SIZE);
  bad[20] = 8;
  check(!unpack(SAVE_VERSION, bad, SAVE_SIZE, out), "marker past the table");
  std::memcpy(bad, data, SAVE_SIZE);
  bad[21] = 1;
  check(!unpack(SAVE_VERSION, bad, SAVE_SIZE, out), "picked with the marker before the first card");
  std::memcpy(bad, data, SAVE_SIZE);
  bad[22] = 4;
  check(!unpack(SAVE_VERSION, bad, SAVE_SIZE, out), "a roll of 4");
  // A dealt card that isn't one the deck turned over.
  std::memcpy(bad, data, SAVE_SIZE);
  uint8_t dealt[kPlayCount];
  order(s.play, kPlayCount, dealt);
  bad[12] = dealt[kPlayCount - 1];
  check(!unpack(SAVE_VERSION, bad, SAVE_SIZE, out), "a card still in the deck");
  check(out.round == 0 && out.phase == Phase::Starter, "a refused save leaves the state alone");
}

}  // namespace

int main() {
  testCards();
  testStarter();
  testMarker();
  testRounds();
  testDie();
  testSave();
  if (failures) {
    std::printf("patchworkdoodle: %d failed\n", failures);
    return 1;
  }
  std::printf("patchworkdoodle: all passed\n");
  return 0;
}
