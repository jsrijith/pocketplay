// Code Breaker's saves and taps: a game and a record packed and read back, every kind of bad save
// refused, the record after wins and losses, and the slots, palette and menu rows under a tap,
// checked on the PC without a panel. The rules' own test is test_codebreaker_rules.cpp.
#include <cstdio>
#include <cstring>

#include "codebreaker_layout.h"
#include "codebreaker_rules.h"
#include "codebreaker_save.h"

using namespace codebreaker;

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    failures++;
  }
}

bool sameGame(const Game& a, const Game& b) {
  const Rules r = rulesFor(a.mode);
  if (a.mode != b.mode || a.rowsUsed != b.rowsUsed || a.state != b.state) return false;
  for (int i = 0; i < r.pegs; ++i)
    if (a.code[i] != b.code[i] || a.current[i] != b.current[i]) return false;
  for (int row = 0; row < a.rowsUsed; ++row) {
    for (int i = 0; i < r.pegs; ++i)
      if (a.guesses[row][i] != b.guesses[row][i]) return false;
    if (a.scores[row].black != b.scores[row].black || a.scores[row].white != b.scores[row].white) return false;
  }
  return true;
}

// A symbol not in the code, so a row of it never wins.
int missing(const Game& g) {
  const Rules r = rulesFor(g.mode);
  for (int s = 0; s < r.symbols; ++s) {
    bool in = false;
    for (int i = 0; i < r.pegs; ++i) in |= g.code[i] == s;
    if (!in) return s;
  }
  return -1;
}

void testGameRoundTrip() {
  for (int m = 0; m < kModeCount; ++m) {
    Game g;
    start(g, static_cast<Mode>(m), 777u + m);
    const Rules r = rulesFor(g.mode);
    const int wrong = missing(g);
    // Two wrong guesses in Classic and Hard; in Easy, which allows no repeats, the code turned round.
    for (int row = 0; row < 2; ++row) {
      for (int i = 0; i < r.pegs; ++i) {
        const int s = r.repeats ? wrong : g.code[(i + 1) % r.pegs];
        check(add(g, s), "a guess goes in");
      }
      check(submit(g), "a full row submits");
    }
    add(g, g.code[0] == 0 ? 1 : 0);  // half a row being made
    uint8_t data[SAVE_MAX];
    const size_t size = packGame(g, data);
    check(size == 2 + static_cast<size_t>(r.pegs) * 4, "the save is the mode's size");
    Game back;
    check(unpackGame(SAVE_VERSION, data, size, back), "a game reads back");
    check(sameGame(g, back), "the game read back is the same, scores worked out again");

    Game untouched;
    start(untouched, Mode::Classic, 5);
    const Game before = untouched;
    check(!unpackGame(SAVE_VERSION + 1, data, size, untouched), "another version is refused");
    check(!unpackGame(SAVE_VERSION, data, size - 1, untouched), "a short save is refused");
    uint8_t bad[SAVE_MAX];
    std::memcpy(bad, data, size);
    bad[0] = kModeCount;
    check(!unpackGame(SAVE_VERSION, bad, size, untouched), "an unknown mode is refused");
    std::memcpy(bad, data, size);
    bad[2] = static_cast<uint8_t>(r.symbols);
    check(!unpackGame(SAVE_VERSION, bad, size, untouched), "a code symbol out of range is refused");
    std::memcpy(bad, data, size);
    bad[2 + r.pegs] = kEmpty;
    check(!unpackGame(SAVE_VERSION, bad, size, untouched), "an empty slot in a guess is refused");
    std::memcpy(bad, data, size);
    bad[size - 1] = 0x7F;
    check(!unpackGame(SAVE_VERSION, bad, size, untouched), "a row being made out of range is refused");
    check(sameGame(before, untouched), "a refused save leaves the game alone");
  }

  // A guess that already matched the code means the game ended, so it isn't a game to resume.
  Game g;
  start(g, Mode::Classic, 11);
  uint8_t data[SAVE_MAX];
  size_t size = packGame(g, data);
  data[1] = 1;
  uint8_t won[SAVE_MAX];
  std::memcpy(won, data, 2 + 4);
  std::memcpy(won + 6, g.code, 4);
  std::memcpy(won + 10, g.current, 4);
  Game back;
  check(!unpackGame(SAVE_VERSION, won, 14, back), "a won game is refused");
  (void)size;

  // All the rows used means the game was lost.
  Game lost;
  start(lost, Mode::Easy, 3);
  uint8_t full[SAVE_MAX] = {0, 10};
  check(!unpackGame(SAVE_VERSION, full, 2 + 4 * 12, back), "a game with every row used is refused");

  // Easy allows no repeats, in the code or the row being made.
  Game easy;
  start(easy, Mode::Easy, 21);
  add(easy, easy.code[0] == 0 ? 1 : 0);
  size = packGame(easy, data);
  std::memcpy(won, data, size);
  won[3] = won[2];
  check(!unpackGame(SAVE_VERSION, won, size, back), "a repeat in Easy's code is refused");
  std::memcpy(won, data, size);
  won[7] = won[6];
  check(!unpackGame(SAVE_VERSION, won, size, back), "a repeat in Easy's row being made is refused");
}

void testRecord() {
  Record records[kModeCount] = {};
  Game g;
  start(g, Mode::Classic, 9);
  for (int i = 0; i < 4; ++i) add(g, g.code[i]);
  submit(g);
  check(g.state == State::Won, "playing the code wins");
  addToRecord(g, records);
  Game h;
  start(h, Mode::Classic, 10);
  const int wrong = missing(h);
  for (int row = 0; row < 10; ++row) {
    for (int i = 0; i < 4; ++i) add(h, wrong);
    submit(h);
  }
  check(h.state == State::Lost, "ten wrong rows lose");
  addToRecord(h, records);
  const int classic = static_cast<int>(Mode::Classic);
  check(records[classic].played == 2 && records[classic].won == 1 && records[classic].guessesInWins == 1,
        "a win in one and a loss make the record");
  check(records[0].played == 0 && records[2].played == 0, "other modes are untouched");

  uint8_t data[STATS_BYTES];
  check(packStats(records, data) == STATS_BYTES, "the record is its size");
  Record back[kModeCount] = {};
  check(unpackStats(STATS_VERSION, data, STATS_BYTES, back), "the record reads back");
  check(std::memcmp(back, records, sizeof(back)) == 0, "the record read back is the same");

  Record untouched[kModeCount] = {};
  data[classic * 6 + 3] = 3;  // won 3 of 2
  check(!unpackStats(STATS_VERSION, data, STATS_BYTES, untouched), "more won than played is refused");
  packStats(records, data);
  data[classic * 6 + 5] = 11;  // one win in 11 guesses, with 10 rows
  check(!unpackStats(STATS_VERSION, data, STATS_BYTES, untouched), "a win in more guesses than rows is refused");
  packStats(records, data);
  data[classic * 6 + 5] = 0;  // one win in no guesses
  check(!unpackStats(STATS_VERSION, data, STATS_BYTES, untouched), "a win in no guesses is refused");
  check(!unpackStats(STATS_VERSION, data, STATS_BYTES - 1, untouched), "a short record is refused");
  check(untouched[classic].played == 0, "a refused record leaves the record alone");
}

void testLayout() {
  for (int m = 0; m < kModeCount; ++m) {
    const Layout l = layoutFor(static_cast<Mode>(m));
    const Rules r = rulesFor(static_cast<Mode>(m));
    check(l.left >= kMargin, "the rows start inside the margin");
    check(l.feedbackLeft + ((r.pegs + 1) / 2) * 3 * l.feedbackRadius <= kScreenWidth - kMargin,
          "the answer pegs end inside the margin");
    check(rowTop(l, r.rows - 1) + l.rowHeight <= kRowsBottom, "the last row ends above the palette");
    check(paletteX(l, r.symbols - 1) + paletteWidth(l) <= kScreenWidth - kMargin, "the palette fits");
    for (int i = 0; i < r.pegs; ++i) {
      const int x = slotX(l, i) + l.peg / 2;
      const int y = slotY(l, 3) + l.peg / 2;
      check(slotAt(l, 3, x, y) == i, "a slot's centre is that slot");
      check(slotAt(l, 4, x, y) == -1, "another row's slot isn't the row being made");
    }
    for (int s = 0; s < r.symbols; ++s) {
      check(paletteAt(l, paletteX(l, s) + paletteWidth(l) / 2, kPaletteTop + kPaletteHeight / 2) == s,
            "a shape's centre is that shape");
    }
    check(paletteAt(l, paletteX(l, 0) + paletteWidth(l) + kPaletteGap / 2, kPaletteTop + 10) == -1,
          "the gap between shapes is nothing");
    check(paletteAt(l, 240, kButtonTop + 10) == -1, "the buttons aren't the palette");
  }
  check(onLeftButton(kMargin + 10, kButtonTop + 10) && !onRightButton(kMargin + 10, kButtonTop + 10), "CLEAR");
  check(onRightButton(kScreenWidth - kMargin - 10, kButtonTop + 10), "GUESS");
  check(!onLeftButton(kScreenWidth / 2, kButtonTop + 10) && !onRightButton(kScreenWidth / 2, kButtonTop + 10),
        "the gap between buttons is nothing");
  check(menuRowAt(true, 240, menuRowTop(0) + 10) == 0, "CONTINUE while a game is open");
  check(menuRowAt(false, 240, menuRowTop(0) + 10) == -1, "no CONTINUE without one");
  for (int m = 0; m < kModeCount; ++m) check(menuRowAt(false, 240, menuRowTop(1 + m) + 30) == 1 + m, "a mode's row");
  check(menuRowTop(kMenuRows - 1) + kMenuRowHeight <= kButtonTop - kGap, "the modes end above HOW TO PLAY");
  check(menuRowTop(0) >= kContentTop + 90, "CONTINUE leaves room for the rule above it");
}

}  // namespace

int main() {
  testGameRoundTrip();
  testRecord();
  testLayout();
  if (failures) {
    std::printf("%d codebreaker check(s) failed\n", failures);
    return 1;
  }
  std::printf("codebreaker: all checks passed\n");
  return 0;
}
