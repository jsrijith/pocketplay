// Akari with no panel. The first part is the source's (davozola's CrossPlay fork,
// host-tests/logic/test_logic.cpp): every board is solved again, must have exactly one solution,
// and that solution, played through the rules, must read as solved and survive a save; then its
// by-hand check of bulbs that see each other. The rest is PocketPlay's: taps, UNDO, RESTART, NEXT
// and the sizes, the cells under a tap, and the save refusing what it shouldn't load.
#include <cstdio>
#include <cstring>
#include <string>

#include "akari_flow.h"
#include "akari_layout.h"
#include "akari_rules.h"
#include "akari_save.h"
#include "akari_solver.h"

using namespace akari;

namespace {

int failures = 0;
void check(const bool ok, const char* what) {
  if (!ok) {
    if (failures < 20) std::printf("FAIL: %s\n", what);
    ++failures;
  }
}
logicsolve::P asP(const Board& b) {
  logicsolve::P p;
  p.w = b.w;
  p.h = b.h;
  p.c.assign(b.cells, static_cast<size_t>(b.w) * b.h);
  return p;
}

// The source's checks, for the Akari boards.
void checkBoards() {
  uint8_t blob[512];
  for (int size = 0; size < kSizes; ++size) {
    for (int n = 0; n < boardsPerSize(); ++n) {
      const Board b = boardOf(size, n);
      check(std::strlen(b.cells) == static_cast<size_t>(b.w) * b.h, "akari board length");
      std::string bulbs;
      check(logicsolve::akari(asP(b), &bulbs) == 1, "akari has one solution");
      auto s = new Akari;
      s->load(b);
      check(!s->solved(), "an empty akari is not solved");
      for (int i = 0; i < b.w * b.h; ++i)
        if (bulbs[i] == '1') s->tap(i % b.w, i / b.w);
      check(s->solved(), "akari solution reads as solved");
      const int len = s->save(blob, sizeof(blob));
      auto t = new Akari;
      t->load(b);
      check(len > 0 && t->restore(blob, len) && t->solved(), "akari survives a save");
      delete s;
      delete t;
    }
  }

  // Akari by hand: two bulbs in sight of each other clash.
  static const char cells[] = "....#....";
  Board b;
  b.w = b.h = 3;
  b.cells = cells;
  Akari a;
  a.load(b);
  a.tap(0, 0);
  a.tap(2, 0);
  check(a.clash(0, 0) && a.clash(2, 0), "bulbs in a row clash");
  a.tap(2, 0);
  check(a.mark[2] == Akari::Dot && !a.clash(0, 0), "second tap is a dot");
  a.tap(1, 1);
  check(a.mark[4] == Akari::Empty, "a wall takes no mark");
  check(a.lit(1, 0) && a.lit(0, 2) && !a.lit(2, 2), "light runs along rows and columns");
}

int cell(const State& s, int x, int y) { return y * s.board.b.w + x; }

// The first white and the first black square of the board on screen.
int firstWhite(const State& s) {
  for (int i = 0; i < cells(s); i++)
    if (s.board.b.cells[i] == '.') return i;
  return -1;
}
int firstBlack(const State& s) {
  for (int i = 0; i < cells(s); i++)
    if (s.board.b.cells[i] != '.') return i;
  return -1;
}

void checkTaps() {
  auto s = new State;
  loadPuzzle(*s);
  const int white = firstWhite(*s);
  const int black = firstBlack(*s);
  check(white >= 0 && black >= 0, "the first board has white and black squares");
  check(tapCell(*s, -1) == Change::None && tapCell(*s, cells(*s)) == Change::None, "a tap off the board changes nothing");
  check(tapCell(*s, black) == Change::None && s->logCount == 0, "a tap on a black square changes nothing");
  check(!canUndo(*s) && !canRestart(*s), "a fresh board has nothing to undo or restart");
  check(tapCell(*s, white) == Change::Move && s->board.mark[white] == Akari::Bulb, "the first tap is a bulb");
  check(canUndo(*s) && canRestart(*s), "a bulb can be undone or restarted");
  check(tapCell(*s, white) == Change::Move && s->board.mark[white] == Akari::Dot, "the second a dot");
  check(tapCell(*s, white) == Change::Move && s->board.mark[white] == Akari::Empty, "the third clears it");
  check(canRestart(*s) == false && canUndo(*s), "a cleared board has nothing to restart, but can undo");
  check(undo(*s) == Change::Move && s->board.mark[white] == Akari::Dot, "UNDO brings back the dot");
  check(undo(*s) == Change::Move && s->board.mark[white] == Akari::Bulb, "then the bulb");
  check(undo(*s) == Change::Move && s->board.mark[white] == Akari::Empty && !canUndo(*s), "then nothing");
  tapCell(*s, white);
  check(restart(*s) == Change::NewPuzzle && !anyMark(*s) && !canUndo(*s), "RESTART clears the board");

  // Played to the end through taps: solved, marked, and then the board refuses taps.
  std::string bulbs;
  logicsolve::akari(asP(s->board.b), &bulbs);
  Change last = Change::None;
  for (int i = 0; i < cells(*s); i++)
    if (bulbs[i] == '1') last = tapCell(*s, i);
  check(last == Change::Solved && isSolved(*s) && isDone(*s, 0, 0), "the last bulb solves and marks it");
  check(doneCount(*s, 0) == 1 && doneCount(*s, 1) == 0, "one solved, in its size");
  check(!anyClash(*s), "a solution has no clash");
  check(tapCell(*s, white) == Change::None, "a solved board refuses taps");
  check(undo(*s) == Change::Move && !isSolved(*s), "UNDO takes the last bulb back");
  delete s;
}

void checkClash() {
  // Two bulbs in one open row of the first 6x6 board see each other.
  auto s = new State;
  loadPuzzle(*s);
  const int w = s->board.b.w;
  int a = -1, b = -1;
  for (int y = 0; y < w && b < 0; y++) {
    a = -1;
    for (int x = 0; x < w; x++) {
      if (s->board.b.at(x, y) != '.') {
        a = -1;
        continue;
      }
      if (a < 0) {
        a = cell(*s, x, y);
      } else {
        b = cell(*s, x, y);
        break;
      }
    }
  }
  check(a >= 0 && b >= 0, "a row with two white squares side by side");
  tapCell(*s, a);
  check(!anyClash(*s), "one bulb alone doesn't clash");
  tapCell(*s, b);
  check(anyClash(*s), "two in sight clash");
  undo(*s);
  check(!anyClash(*s), "UNDO ends the clash");
  delete s;
}

void checkUndoPastTheLog() {
  auto s = new State;
  loadPuzzle(*s);
  const int white = firstWhite(*s);
  for (int k = 0; k < kLogMax + 50; k++) tapCell(*s, white);
  check(s->logCount == kLogMax, "the log stops at its size");
  const uint8_t before = s->board.mark[white];
  tapCell(*s, white);
  undo(*s);
  check(s->board.mark[white] == before, "UNDO past a full log is right");
  int undone = 0;
  while (canUndo(*s)) {
    undo(*s);
    undone++;
  }
  check(undone == kLogMax - 1, "only what the log holds can be undone");
  delete s;
}

void checkPagesAndSizes() {
  auto s = new State;
  loadPuzzle(*s);
  check(stepPuzzle(*s, -1) == Change::NewPuzzle && s->place[0] == kPerSize - 1, "PREVIOUS wraps round");
  check(stepPuzzle(*s, 1) == Change::NewPuzzle && s->place[0] == 0, "NEXT wraps round");
  check(openMore(*s) == Change::View && s->view == View::More, "MORE opens");
  check(tapCell(*s, firstWhite(*s)) == Change::None, "no taps on the board from MORE");
  check(chooseLevel(*s, 2) == Change::NewPuzzle && s->level == 2 && s->board.b.w == 10, "a size on MORE opens it");
  openMore(*s);
  check(chooseLevel(*s, 2) == Change::View && s->view == View::Board, "the size you're on goes back");
  openMore(*s);
  check(openRules(*s) == Change::View && stepPuzzle(*s, 1) == Change::None, "no stepping on how to play");
  check(closePage(*s) == Change::View && closePage(*s) == Change::None, "BACK closes a page once");
  check(std::strcmp(sizeLabel(0), "6X6") == 0 && sideOf(1) == 8 && sideOf(2) == 10, "names and sizes");
  delete s;
}

void checkLayout() {
  for (int size = 0; size < kSizes; size++) {
    const int n = sideOf(size);
    const Layout l = layoutFor(n);
    check(l.left >= 16 && l.left + l.cell * n <= kScreenWidth - 16, "the board fits the margins");
    check(cellAt(l, l.left, l.top) == 0, "the top left corner is the first cell");
    check(cellAt(l, l.left + l.cell * n - 1, l.top + l.cell * n - 1) == n * n - 1, "the bottom right is the last");
    check(cellAt(l, l.left - 1, l.top) < 0 && cellAt(l, l.left, l.top + l.cell * n) < 0, "off the board is no cell");
    check(cellAt(l, l.left + l.cell + l.cell / 2, l.top + l.cell / 2) == 1, "the middle of a cell is that cell");
  }
}

void checkSave() {
  auto s = new State;
  loadPuzzle(*s);
  s->level = 1;
  s->place[1] = 7;
  s->place[2] = 29;
  s->done[0][0] = 0x05;
  s->done[2][3] = 0x20;  // board 29
  loadPuzzle(*s);
  const int white = firstWhite(*s);
  tapCell(*s, white);  // a bulb
  int second = -1;
  for (int i = white + 1; i < cells(*s) && second < 0; i++)
    if (s->board.b.cells[i] == '.') second = i;
  tapCell(*s, second);
  tapCell(*s, second);  // a dot
  uint8_t data[SAVE_MAX];
  const size_t size = pack(*s, data);
  check(size == SAVE_HEADER + 64, "the save is the header and a byte a square");

  auto t = new State;
  loadPuzzle(*t);
  check(unpack(SAVE_VERSION, data, size, *t), "a save loads");
  check(t->level == 1 && t->place[1] == 7 && t->place[2] == 29 && t->done[0][0] == 0x05 && t->done[2][3] == 0x20,
        "with the place and the solved boards");
  check(t->board.b.w == 8 && !canUndo(*t), "on its board, with no undo");
  check(t->board.mark[white] == Akari::Bulb && t->board.mark[second] == Akari::Dot, "and the same marks");

  auto u = new State;
  loadPuzzle(*u);
  const auto refused = [&](const uint8_t* bytes, size_t n, uint8_t version, const char* what) {
    check(!unpack(version, bytes, n, *u) && u->level == 0 && !anyMark(*u), what);
  };
  refused(data, size, SAVE_VERSION + 1, "another version is refused");
  refused(data, SAVE_HEADER, SAVE_VERSION, "a save with no marks is refused");
  refused(data, size - 1, SAVE_VERSION, "a short save is refused");
  uint8_t bad[SAVE_MAX];
  std::memcpy(bad, data, size);
  bad[0] = kSizes;
  refused(bad, size, SAVE_VERSION, "a size past the last is refused");
  std::memcpy(bad, data, size);
  bad[2] = kPerSize;
  refused(bad, size, SAVE_VERSION, "a place past the last board is refused");
  std::memcpy(bad, data, size);
  bad[1 + kSizes + kDoneBytes - 1] = 0x40;  // board 30 of the first size
  refused(bad, size, SAVE_VERSION, "a solved bit past the last board is refused");
  std::memcpy(bad, data, size);
  bad[SAVE_HEADER + white] = 3;
  refused(bad, size, SAVE_VERSION, "a mark that isn't one is refused");
  std::memcpy(bad, data, size);
  int black = -1;
  for (int i = 0; i < cells(*s) && black < 0; i++)
    if (s->board.b.cells[i] != '.') black = i;
  bad[SAVE_HEADER + black] = Akari::Bulb;
  refused(bad, size, SAVE_VERSION, "a bulb on a black square is refused");
  delete s;
  delete t;
  delete u;
}

}  // namespace

int main() {
  checkBoards();
  checkTaps();
  checkClash();
  checkUndoPastTheLog();
  checkPagesAndSizes();
  checkLayout();
  checkSave();
  if (failures == 0) std::printf("akari: all tests passed\n");
  return failures == 0 ? 0 : 1;
}
