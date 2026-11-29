// PocketPlay's side of Dots and Boxes: a game kept as its lines, UNDO, the saves, and
// a tap on a line's middle finding that line.

#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "dotsandboxes_flow.h"
#include "dotsandboxes_layout.h"
#include "dotsandboxes_save.h"

namespace {
int failures = 0;
void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    ++failures;
  }
}

using namespace boxes;

bool sameBoard(const Board& a, const Board& b) {
  return std::memcmp(a.line, b.line, sizeof(a.line)) == 0 && std::memcmp(a.owner, b.owner, sizeof(a.owner)) == 0 &&
         a.turn == b.turn && a.score[1] == b.score[1] && a.score[2] == b.score[2] && a.last == b.last;
}

// The first free line, for a "player" who takes it.
int firstFree(const Match& m) {
  for (int line = 0; line < m.board.lines(); ++line) {
    if (!m.board.line[line]) return line;
  }
  return -1;
}

void wholeGames() {
  Rng rng;
  for (int side = kMinSide; side <= kMaxSide; ++side) {
    for (int level = 0; level < kLevels; ++level) {
      for (uint8_t first = 1; first <= 2; ++first) {
        Match m;
        begin(m, level, side, first);
        int guard = 0;
        while (!finished(m) && guard++ < 200) {
          if (computerToMove(m)) {
            check(playerMove(m, firstFree(m)) < 0, "a tap on the computer's turn is refused");
            check(computerMove(m, rng) >= 0, "the computer always draws on its turn");
          } else {
            check(playerMove(m, firstFree(m)) >= 0, "a free line is drawn");
          }
          Match copy = m;
          check(replay(copy) && sameBoard(copy.board, m.board), "replaying the lines reaches the same board");
        }
        check(finished(m) && m.count == m.board.lines(), "a game ends with every line drawn");
        check(!canUndo(m), "there's no UNDO once it has ended");
        uint8_t data[GAME_MAX_BYTES];
        Match read;
        check(!unpackGame(data, packGame(m, data), read), "a finished game isn't taken as a save");
      }
    }
  }
}

void undoing() {
  Rng rng;
  Match m;
  begin(m, 2, 4, kYou);
  check(!canUndo(m), "nothing to undo at the start");
  check(playerMove(m, 0) == 0 && computerToMove(m), "a line, then the computer's turn");
  check(!canUndo(m), "no UNDO while the computer is to move");
  while (computerToMove(m)) computerMove(m, rng);
  check(canUndo(m), "UNDO once it's your turn again");
  check(undo(m) && m.count == 0 && m.board.turn == kYou, "back to the empty board");

  // The computer drawing first: its line alone can't be undone.
  Match c;
  begin(c, 0, 3, kComputer);
  check(computerMove(c, rng) >= 0 && c.count == 1 && !canUndo(c), "the computer's first line stays");

  // Closing a square keeps the turn, and UNDO takes back one line at a time between two.
  Match two;
  begin(two, kTwoPlayers, 3, 1);
  for (const int line : {two.board.top(0), two.board.left(0), two.board.bottom(0)}) playerMove(two, line);
  check(two.board.turn == 2, "three sides drawn, player 2 to draw");
  check(playerMove(two, two.board.right(0)) == 1 && two.board.turn == 2 && two.board.score[2] == 1,
        "the fourth side is player 2's square, and player 2 goes again");
  check(undo(two) && two.count == 3 && two.board.turn == 2 && two.board.score[2] == 0, "one line back");
}

void saves() {
  Rng rng;
  Match m;
  begin(m, 1, 5, kComputer);
  computerMove(m, rng);
  playerMove(m, firstFree(m));
  while (computerToMove(m)) computerMove(m, rng);
  uint8_t data[GAME_MAX_BYTES];
  const size_t size = packGame(m, data);
  check(size == GAME_HEADER + static_cast<size_t>(m.count), "every line packed");
  Match read;
  check(unpackGame(data, size, read), "a game round-trips");
  check(read.opponent == 1 && read.side == 5 && read.first == kComputer && read.count == m.count &&
            sameBoard(read.board, m.board),
        "to the same game");

  uint8_t bad[GAME_MAX_BYTES];
  auto refused = [&](void (*damage)(uint8_t*), size_t len, const char* what) {
    std::memcpy(bad, data, size);
    damage(bad);
    Match r;
    check(!unpackGame(bad, len, r), what);
  };
  refused([](uint8_t* d) { d[0] = kOpponents; }, size, "an opponent out of range");
  refused([](uint8_t* d) { d[1] = 2; }, size, "a board too small");
  refused([](uint8_t* d) { d[1] = 7; }, size, "a board too big");
  refused([](uint8_t* d) { d[2] = 0; }, size, "nobody first");
  refused([](uint8_t* d) { d[3] = static_cast<uint8_t>(d[3] + 1); }, size, "a count that doesn't match the size");
  refused([](uint8_t* d) { d[GAME_HEADER + 1] = d[GAME_HEADER]; }, size, "a line drawn twice");
  refused([](uint8_t* d) { d[GAME_HEADER] = 200; }, size, "a line off the board");
  refused([](uint8_t*) {}, size - 1, "a short save");
  refused([](uint8_t*) {}, 3, "a save shorter than its header");

  Record record;
  record.options = {3, 2, 1};
  record.won[0] = 7;
  record.lost[2] = 0x0102;
  record.drawn[1] = MAX_TALLY;
  uint8_t bytes[RECORD_BYTES];
  packRecord(record, bytes);
  Record back;
  check(unpackRecord(bytes, sizeof(bytes), back), "the record round-trips");
  check(back.options.opponent == 3 && back.options.board == 2 && back.options.first == 1 && back.won[0] == 7 &&
            back.lost[2] == 0x0102 && back.drawn[1] == MAX_TALLY,
        "with every count and choice");
  for (int i = 0; i < 3; ++i) {
    uint8_t broken[RECORD_BYTES];
    std::memcpy(broken, bytes, sizeof(bytes));
    broken[i] = 9;
    check(!unpackRecord(broken, sizeof(broken), back), "a choice out of range is refused");
  }
  check(!unpackRecord(bytes, sizeof(bytes) - 1, back), "a short record is refused");
}

void taps() {
  for (int side = kMinSide; side <= kMaxSide; ++side) {
    const layout::Grid g = layout::grid(side);
    check(g.top - layout::kDotRadius >= layout::kContentTop && g.top + g.span() + layout::kDotRadius <= layout::kGridBottom,
          "the dots fit their room");
    Board b;
    start(b, side, side);
    for (int line = 0; line < b.lines(); ++line) {
      int x = 0;
      int y = 0;
      g.lineMiddle(line, x, y);
      check(g.lineAt(b, x, y) == line, "a tap on a line's middle is that line");
      // A little off the middle, towards the square below or right, still finds it.
      const bool isAcross = line < b.across();
      check(g.lineAt(b, isAcross ? x : x + g.cell / 5, isAcross ? y + g.cell / 5 : y) == line, "and a little off it");
    }
    b.line[0] = true;
    int x = 0;
    int y = 0;
    g.lineMiddle(0, x, y);
    check(g.lineAt(b, x, y) != 0, "a drawn line isn't found again");
    check(g.lineAt(b, g.dotX(0) - g.cell, g.dotY(0) - g.cell) == -1, "well outside the dots is no line");
  }
  check(layout::kScoreTop + layout::kScoreHeight <= layout::kStatusTop, "the score sits above the status");
  check(layout::choiceRow(layout::kChoices - 1).y + layout::kRowHeight < layout::upperRow().y, "the choices clear RESUME");
}

}  // namespace

int main() {
  wholeGames();
  undoing();
  saves();
  taps();
  if (failures == 0) std::printf("dotsandboxes game: all tests passed\n");
  return failures == 0 ? 0 : 1;
}
