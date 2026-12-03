// Polyomino Panic with no panel: the shapes match the card files, both decks deal each card once
// and then stop, and the save.
#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "polyominopanic_cards.h"
#include "polyominopanic_deck.h"
#include "polyominopanic_save.h"

using namespace polyominopanic;

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    failures++;
  }
}

// Every square reaches every other through side-by-side neighbours.
bool connected(const Shape& s) {
  bool seen[kMaxHeight][kMaxWidth] = {};
  int stack[kMaxWidth * kMaxHeight][2];
  int top = 0, found = 0;
  for (int y = 0; y < height(s) && top == 0; y++) {
    for (int x = 0; x < width(s) && top == 0; x++) {
      if (filled(s, x, y)) {
        seen[y][x] = true;
        stack[top][0] = x;
        stack[top][1] = y;
        top++;
      }
    }
  }
  while (top > 0) {
    top--;
    const int x = stack[top][0], y = stack[top][1];
    found++;
    const int d[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (const auto& step : d) {
      const int nx = x + step[0], ny = y + step[1];
      if (nx < 0 || ny < 0 || nx >= kMaxWidth || ny >= kMaxHeight) continue;
      if (seen[ny][nx] || !filled(s, nx, ny)) continue;
      seen[ny][nx] = true;
      stack[top][0] = nx;
      stack[top][1] = ny;
      top++;
    }
  }
  return found == squares(s);
}

// Every row has the same width, so a typo in a shape shows up.
bool rectangular(const Shape& s) {
  int run = 0, first = -1;
  for (const char* p = s.rows;; p++) {
    if (*p == '|' || *p == '\0') {
      if (first < 0) first = run;
      if (run != first) return false;
      run = 0;
      if (*p == '\0') return true;
    } else if (*p == '#' || *p == '.') {
      run++;
    } else {
      return false;
    }
  }
}

void testCards() {
  check(kStarterCount == 13, "13 starter cards");
  check(kGameCount == 40, "40 game cards");
  for (const Shape& s : kStarter) {
    check(squares(s) == 8, "every starter is 8 squares");
    check(rectangular(s) && width(s) <= kMaxWidth && height(s) <= kMaxHeight, "a starter fits the card");
    check(connected(s), "a starter is one piece");
  }
  // The sizes in the card file names, 01 to 40.
  const int sizes[] = {1, 1, 1, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 4, 5, 5, 5, 5, 5,
                       5, 5, 5, 5, 6, 6, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 7, 7, 7, 7};
  for (int i = 0; i < kGameCount; i++) {
    check(squares(kGame[i]) == sizes[i], "a game card has the size in its file name");
    check(rectangular(kGame[i]) && width(kGame[i]) <= kMaxWidth && height(kGame[i]) <= kMaxHeight,
          "a game card fits the card");
    check(connected(kGame[i]), "a game card is one piece");
  }
  check(width(kStarter[8]) == 5 && height(kStarter[8]) == 2, "the trident is 5 wide, 2 high");
  check(filled(kStarter[11], 1, 0) && !filled(kStarter[11], 0, 0) && filled(kStarter[11], 0, 3),
        "the pinwheel's squares are where the card has them");
  check(!filled(kGame[0], 1, 0) && !filled(kGame[0], 0, 1) && !filled(kGame[0], -1, 0), "off the shape is empty");
}

// The DECK sheet: 34 different shapes, repeats only among the smallest, adding up to 40.
void testDistinct() {
  int first[kGameCount], count[kGameCount];
  const int n = distinctShapes(first, count);
  check(n == 34, "34 different shapes in the game deck");
  check(n <= 35, "the shapes fit the 5 x 7 sheet");
  int total = 0;
  for (int i = 0; i < n; i++) total += count[i];
  check(total == kGameCount, "the counts add up to the deck");
  check(first[0] == 0 && count[0] == 3, "three single squares");
  check(first[1] == 3 && count[1] == 3, "three dominoes");
  check(first[2] == 6 && count[2] == 2, "two straight threes");
  check(first[3] == 8 && count[3] == 2, "two bent threes");
  bool singles = true;
  for (int i = 4; i < n; i++) singles = singles && count[i] == 1 && first[i] == i + 6;
  check(singles, "every other shape is one card, in deck order");
  check(sameShape(kGame[0], kGame[2]) && !sameShape(kGame[3], kGame[6]) && !sameShape(kGame[6], kGame[3]),
        "shapes compare by their rows");
}

void testOrders() {
  for (uint32_t seed = 1; seed < 3000; seed++) {
    for (int count : {kStarterCount, kGameCount}) {
      uint8_t cards[kGameCount];
      order(shuffled(seed), count, cards);
      bool seen[kGameCount] = {};
      bool ok = true;
      for (int i = 0; i < count; i++) {
        ok = ok && cards[i] < count && !seen[cards[i]];
        if (cards[i] < count) seen[cards[i]] = true;
      }
      check(ok, "an order holds every card once");
    }
  }
  check(shuffled(0).seed != 0, "a zero seed is replaced");
}

void testStarter() {
  State s;
  newGame(s, 12345, 678);
  check(starterCard(s) == -1, "nothing on show before the first deal");
  check(shuffleStarter(s, 5) == Change::None, "nothing to shuffle before a deal");
  bool seen[kStarterCount] = {};
  for (int i = 0; i < kStarterCount; i++) {
    check(deal(s) == Change::Redraw, "a deal shows a card");
    const int card = starterCard(s);
    check(card >= 0 && card < kStarterCount && !seen[card], "each deal is a new starter");
    if (card >= 0 && card < kStarterCount) seen[card] = true;
  }
  check(starterEmpty(s) && deal(s) == Change::None, "no deal after all 13");
  check(shuffleStarter(s, 99) == Change::Redraw && s.starter.drawn == 0, "a shuffle puts them all back");
  check(deal(s) == Change::Redraw, "dealing again after a shuffle");
  check(nextRound(s) == Change::None, "no round before play");
}

void testPlay() {
  State s;
  newGame(s, 1, 2);
  deal(s);
  check(startPlay(s) == Change::Full && s.phase == Phase::Play, "start goes to play");
  check(startPlay(s) == Change::None && deal(s) == Change::None, "start and deal do nothing in play");
  check(roundNumber(s) == 1 && cardsLeft(s) == 38, "round 1 has two cards out");
  check(chanceCard(s) == -1 && done(s) == Change::None, "no second chance on show to put away");
  bool seen[kGameCount] = {};
  const int rounds = kGameCount / kPerRound;
  for (int r = 1; r <= rounds; r++) {
    check(roundNumber(s) == r, "rounds count up");
    for (int which = 0; which < kPerRound; which++) {
      const int card = gameCard(s, which);
      check(card >= 0 && card < kGameCount && !seen[card], "each game card turns up once");
      if (card >= 0 && card < kGameCount) seen[card] = true;
    }
    const Change c = nextRound(s);
    check(c == (r == rounds ? Change::None : r == rounds - 1 ? Change::Full : Change::Redraw),
          "a round redraws, and the last one refreshes fully");
  }
  check(over(s) && cardsLeft(s) == 0 && roundNumber(s) == rounds, "the game ends with the deck");
  check(secondChance(s) == Change::None, "no second chance once the game is over");
  check(gameCard(s, 0) >= 0, "the last pair stays on show");
  check(newGame(s, 3, 4) == Change::Full && s.phase == Phase::Starter && s.game.drawn == 0 && !over(s) &&
            s.round == 0 && s.pairAt == 0 && !s.chance,
        "a new game goes back to the starter deck");
}

void testSecondChance() {
  State s;
  newGame(s, 7, 8);
  check(secondChance(s) == Change::None, "no second chance before play");
  startPlay(s);
  const int a = gameCard(s, 0), b = gameCard(s, 1);
  check(secondChance(s) == Change::Redraw && s.chance, "SC shows a card");
  const int first = chanceCard(s);
  check(first >= 0 && first != a && first != b, "the SC card is a new one");
  check(gameCard(s, 0) == a && gameCard(s, 1) == b, "the pair stays during a second chance");
  check(cardsLeft(s) == 37 && roundNumber(s) == 1, "an SC takes a card but not a round");
  check(secondChance(s) == Change::None && nextRound(s) == Change::None, "SC and NEXT wait for DONE");
  check(done(s) == Change::Redraw && !s.chance && chanceCard(s) == -1, "DONE puts it away");
  check(done(s) == Change::None, "DONE twice does nothing");
  check(secondChance(s) == Change::Redraw, "another player takes a second chance");
  const int second = chanceCard(s);
  check(second >= 0 && second != first && second != a && second != b, "each SC is a different card");
  done(s);
  check(gameCard(s, 0) == a && gameCard(s, 1) == b && roundNumber(s) == 1, "back to the same pair");
  check(nextRound(s) == Change::Redraw && roundNumber(s) == 2, "the next round after second chances");
  const int c = gameCard(s, 0), d = gameCard(s, 1);
  check(c != a && c != b && c != first && c != second && d != first && d != second,
        "a card used as a second chance doesn't come again");

  // Whole games with second chances: every card shows exactly once, and the game ends when a
  // pair can't be flipped.
  for (uint32_t seed = 1; seed < 400; seed++) {
    newGame(s, seed, seed * 7919u);
    startPlay(s);
    int shown[kGameCount] = {};
    uint32_t r = seed;
    int guard = 0;
    shown[gameCard(s, 0)]++;
    shown[gameCard(s, 1)]++;
    while (!over(s) && guard++ < 100) {
      r = r * 1103515245u + 12345u;
      int chances = (r >> 16) % 3;
      while (chances-- > 0 && secondChance(s) == Change::Redraw) {
        shown[chanceCard(s)]++;
        const Change end = done(s);
        check(end == (over(s) ? Change::Full : Change::Redraw), "DONE refreshes fully when it ends the game");
      }
      if (!over(s)) {
        const Change next = nextRound(s);
        check(next == (over(s) ? Change::Full : Change::Redraw), "NEXT refreshes fully when it ends the game");
        shown[gameCard(s, 0)]++;
        shown[gameCard(s, 1)]++;
      }
    }
    bool once = true;
    int total = 0;
    for (int n : shown) {
      once = once && n <= 1;
      total += n;
    }
    check(once, "no card shows twice in a game");
    check(over(s) && cardsLeft(s) < kPerRound && total == kGameCount - cardsLeft(s),
          "the game ends with fewer than two cards left, every other card shown");
    check(secondChance(s) == Change::None, "no SC after the game ends");
  }
}

// A version 1 save: the phase and both decks, the pair always the last two cards.
void testOldSave() {
  const uint8_t v1[SAVE_SIZE_V1] = {1, 5, 0, 0, 0, 3, 9, 0, 0, 0, 6};
  State back;
  check(unpack(1, v1, sizeof(v1), back), "a version 1 save still loads");
  check(back.phase == Phase::Play && back.game.drawn == 6 && back.pairAt == 4 && back.round == 3 && !back.chance,
        "a version 1 save's pair is the last two cards");
  const uint8_t starter[SAVE_SIZE_V1] = {0, 5, 0, 0, 0, 3, 9, 0, 0, 0, 0};
  check(unpack(1, starter, sizeof(starter), back) && back.phase == Phase::Starter && back.round == 0,
        "a version 1 starter save loads");
  const uint8_t odd[SAVE_SIZE_V1] = {1, 5, 0, 0, 0, 3, 9, 0, 0, 0, 5};
  check(!unpack(1, odd, sizeof(odd), back), "a version 1 odd count is refused");
  check(!unpack(1, v1, SAVE_SIZE, back) && !unpack(SAVE_VERSION, v1, sizeof(v1), back),
        "a size that doesn't match its version is refused");
}

void testSave() {
  State s;
  newGame(s, 0xDEADBEEF, 0x01020304);
  deal(s);
  deal(s);
  uint8_t data[SAVE_SIZE];
  for (int phase = 0; phase < 2; phase++) {
    check(pack(s, data) == SAVE_SIZE, "pack writes the whole save");
    State back;
    check(unpack(SAVE_VERSION, data, SAVE_SIZE, back), "a save comes back");
    check(back.phase == s.phase && back.starter.seed == s.starter.seed && back.starter.drawn == s.starter.drawn &&
              back.game.seed == s.game.seed && back.game.drawn == s.game.drawn && back.pairAt == s.pairAt &&
              back.round == s.round && back.chance == s.chance,
          "the round trip keeps everything");
    startPlay(s);
    nextRound(s);
    secondChance(s);
  }
  // Now round 2, its pair at 2, a second-chance card at 4 on show.

  pack(s, data);
  State back;
  check(!unpack(SAVE_VERSION + 1, data, SAVE_SIZE, back), "a wrong version is refused");
  check(!unpack(SAVE_VERSION, data, SAVE_SIZE - 1, back), "a short save is refused");
  uint8_t bad[SAVE_SIZE];
  std::memcpy(bad, data, SAVE_SIZE);
  bad[0] = 2;
  check(!unpack(SAVE_VERSION, bad, SAVE_SIZE, back), "an unknown phase is refused");
  std::memcpy(bad, data, SAVE_SIZE);
  bad[10] = 4;
  check(!unpack(SAVE_VERSION, bad, SAVE_SIZE, back), "a second chance with no card after the pair is refused");
  bad[13] = 0;
  check(unpack(SAVE_VERSION, bad, SAVE_SIZE, back), "the pair alone, no second chance, loads");
  bad[13] = 2;
  check(!unpack(SAVE_VERSION, bad, SAVE_SIZE, back), "an unknown second-chance flag is refused");
  std::memcpy(bad, data, SAVE_SIZE);
  bad[11] = 4;
  check(!unpack(SAVE_VERSION, bad, SAVE_SIZE, back), "a pair past the cards turned over is refused");
  std::memcpy(bad, data, SAVE_SIZE);
  bad[12] = 0;
  check(!unpack(SAVE_VERSION, bad, SAVE_SIZE, back), "round 0 in play is refused");
  bad[12] = 3;
  check(!unpack(SAVE_VERSION, bad, SAVE_SIZE, back), "more rounds than pairs is refused");
  std::memcpy(bad, data, SAVE_SIZE);
  bad[10] = 42;
  check(!unpack(SAVE_VERSION, bad, SAVE_SIZE, back), "too many game cards is refused");
  bad[10] = 0;
  check(!unpack(SAVE_VERSION, bad, SAVE_SIZE, back), "play with no cards out is refused");
  std::memcpy(bad, data, SAVE_SIZE);
  bad[5] = 14;
  check(!unpack(SAVE_VERSION, bad, SAVE_SIZE, back), "too many starters is refused");
  std::memcpy(bad, data, SAVE_SIZE);
  bad[1] = bad[2] = bad[3] = bad[4] = 0;
  check(!unpack(SAVE_VERSION, bad, SAVE_SIZE, back), "a zero seed is refused");
  std::memcpy(bad, data, SAVE_SIZE);
  bad[0] = 0;
  check(!unpack(SAVE_VERSION, bad, SAVE_SIZE, back), "the starter phase with game cards out is refused");
}

}  // namespace

int main() {
  testCards();
  testDistinct();
  testOrders();
  testStarter();
  testPlay();
  testSecondChance();
  testSave();
  testOldSave();
  if (failures) {
    std::printf("polyominopanic: %d failed\n", failures);
    return 1;
  }
  std::printf("polyominopanic: all passed\n");
  return 0;
}
