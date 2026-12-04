// Shikaku with no panel. The first part is the source's (davozola's CrossPlay fork,
// host-tests/logic/test_logic.cpp): every board is solved again, must have exactly one solution,
// and that solution, played through the rules, must read as solved and survive a save. The rest is
// PocketPlay's: taps and swipes, UNDO, RESTART, NEXT and the sizes, the cells under a tap, and the
// save refusing what it shouldn't load.
#include <cstdio>
#include <cstring>
#include <vector>

#include "shikaku_flow.h"
#include "shikaku_layout.h"
#include "shikaku_rules.h"
#include "shikaku_save.h"
#include "shikaku_solver.h"

using namespace shikaku;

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

// The source's checks, for the Shikaku boards.
void checkBoards() {
  uint8_t blob[512];
  for (int size = 0; size < kSizes; ++size) {
    for (int n = 0; n < boardsPerSize(); ++n) {
      const Board b = boardOf(size, n);
      check(std::strlen(b.cells) == static_cast<size_t>(b.w) * b.h, "shikaku board length");
      std::vector<logicsolve::Rect> rects;
      check(logicsolve::shikaku(asP(b), &rects) == 1, "shikaku has one solution");
      auto s = new Shikaku;
      s->load(b);
      check(!s->solved(), "an empty shikaku is not solved");
      for (const auto& r : rects) {
        s->tap(r.x, r.y);
        s->tap(r.x + r.w - 1, r.y + r.h - 1);
      }
      check(s->solved(), "shikaku solution reads as solved");
      const int len = s->save(blob, sizeof(blob));
      auto t = new Shikaku;
      t->load(b);
      check(len > 0 && t->restore(blob, len) && t->solved(), "shikaku survives a save");
      s->tap(0, 0);
      check(!s->solved() && s->rectAt(0, 0) < 0, "tapping a rectangle removes it");
      delete s;
      delete t;
    }
  }
}

int cell(const State& s, int x, int y) { return y * s.board.b.w + x; }

// The solution of the board on screen, as the solver finds it.
std::vector<logicsolve::Rect> solutionOf(const State& s) {
  std::vector<logicsolve::Rect> rects;
  logicsolve::shikaku(asP(s.board.b), &rects);
  return rects;
}

void checkTaps() {
  auto s = new State;
  loadPuzzle(*s);
  check(tapCell(*s, -1) == Change::None, "a tap off the board changes nothing");
  check(!canUndo(*s) && !canRestart(*s), "a fresh board has nothing to undo or restart");
  check(tapCell(*s, cell(*s, 0, 0)) == Change::View && hasAnchor(*s), "the first tap sets a corner");
  check(canUndo(*s) && canRestart(*s), "a corner can be undone");
  check(undo(*s) == Change::View && !hasAnchor(*s) && s->logCount == 0, "UNDO lets a corner go first");
  tapCell(*s, cell(*s, 0, 0));
  check(tapCell(*s, cell(*s, 1, 1)) != Change::None && s->board.count == 1 && !hasAnchor(*s), "the second closes it");
  const Shikaku::Rect r = s->board.rects[0];
  check(r.x == 0 && r.y == 0 && r.w == 2 && r.h == 2, "the rectangle spans both corners");
  check(tapCell(*s, cell(*s, 1, 0)) == Change::Move && s->board.count == 0, "a tap on a rectangle removes it");
  check(undo(*s) == Change::Move && s->board.count == 1, "UNDO puts it back");
  check(undo(*s) == Change::Move && s->board.count == 0 && !canUndo(*s), "and takes the first away");

  // A swipe makes the rectangle two taps would, even starting on one already there.
  check(swipe(*s, cell(*s, 2, 2), cell(*s, 0, 0)) == Change::Move && s->board.count == 1, "a swipe draws one");
  const Shikaku::Rect q = s->board.rects[0];
  check(q.x == 0 && q.y == 0 && q.w == 3 && q.h == 3, "from either corner");
  check(swipe(*s, cell(*s, 1, 1), cell(*s, 3, 1)) == Change::Move && s->board.count == 1, "over one replaces it");
  check(s->board.rects[0].x == 1 && s->board.rects[0].w == 3 && s->board.rects[0].h == 1, "with the new one");
  check(swipe(*s, -1, cell(*s, 0, 0)) == Change::None, "a swipe from off the board changes nothing");
  tapCell(*s, cell(*s, 5, 5));
  swipe(*s, cell(*s, 0, 4), cell(*s, 0, 5));
  check(!hasAnchor(*s), "a swipe lets a waiting corner go");
  check(undo(*s) == Change::Move && undo(*s) == Change::Move && s->board.count == 1 && s->board.rects[0].w == 3,
        "UNDO goes back one swipe at a time");
  check(restart(*s) == Change::NewPuzzle && s->board.count == 0 && !canUndo(*s), "RESTART clears the board");

  // Played to the end through taps: solved, marked, and then the board refuses taps.
  const auto rects = solutionOf(*s);
  Change last = Change::None;
  for (const auto& rect : rects) {
    tapCell(*s, cell(*s, rect.x, rect.y));
    last = tapCell(*s, cell(*s, rect.x + rect.w - 1, rect.y + rect.h - 1));
  }
  check(last == Change::Solved && isSolved(*s) && isDone(*s, 0, 0), "the last rectangle solves and marks it");
  check(doneCount(*s, 0) == 1 && doneCount(*s, 1) == 0, "one solved, in its size");
  check(tapCell(*s, cell(*s, 0, 0)) == Change::None && swipe(*s, 0, 1) == Change::None, "a solved board refuses taps");
  check(undo(*s) == Change::Move && !isSolved(*s), "UNDO takes the last one back");
  delete s;
}

void checkUndoPastTheLog() {
  auto s = new State;
  loadPuzzle(*s);
  // More changes than the log holds: the oldest go into the base, and UNDO still steps back.
  for (int k = 0; k < kLogMax + 50; k++) swipe(*s, cell(*s, k % 6, 0), cell(*s, k % 6, 1));
  check(s->logCount == kLogMax, "the log stops at its size");
  Shikaku before = s->board;
  swipe(*s, cell(*s, 0, 3), cell(*s, 5, 3));
  undo(*s);
  check(s->board.count == before.count && std::memcmp(s->board.rects, before.rects, before.count * sizeof(Shikaku::Rect)) == 0,
        "UNDO past a full log is right");
  int undone = 0;
  while (canUndo(*s)) {
    undo(*s);
    undone++;
  }
  check(undone == kLogMax - 1 && s->board.count > 0, "only what the log holds can be undone");
  delete s;
}

void checkPagesAndSizes() {
  auto s = new State;
  loadPuzzle(*s);
  check(stepPuzzle(*s, -1) == Change::NewPuzzle && s->place[0] == kPerSize - 1, "PREVIOUS wraps round");
  check(stepPuzzle(*s, 1) == Change::NewPuzzle && s->place[0] == 0, "NEXT wraps round");
  tapCell(*s, 0);
  check(openMore(*s) == Change::View && s->view == View::More && !hasAnchor(*s), "MORE lets a corner go");
  check(tapCell(*s, 0) == Change::None, "no taps on the board from MORE");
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
  swipe(*s, cell(*s, 0, 0), cell(*s, 1, 2));
  swipe(*s, cell(*s, 4, 4), cell(*s, 7, 4));
  tapCell(*s, cell(*s, 6, 6));  // a waiting corner isn't kept
  uint8_t data[SAVE_MAX];
  const size_t size = pack(*s, data);
  check(size == SAVE_HEADER + 1 + 2 * 4, "the save is the header and the rectangles");

  auto t = new State;
  loadPuzzle(*t);
  check(unpack(SAVE_VERSION, data, size, *t), "a save loads");
  check(t->level == 1 && t->place[1] == 7 && t->place[2] == 29 && t->done[0][0] == 0x05 && t->done[2][3] == 0x20,
        "with the place and the solved boards");
  check(t->board.count == 2 && t->board.b.w == 8 && !hasAnchor(*t) && !canUndo(*t), "and the rectangles, no undo");
  check(std::memcmp(t->board.rects, s->board.rects, 2 * sizeof(Shikaku::Rect)) == 0, "the same rectangles");

  auto u = new State;
  loadPuzzle(*u);
  const auto refused = [&](const uint8_t* bytes, size_t n, uint8_t version, const char* what) {
    check(!unpack(version, bytes, n, *u) && u->level == 0 && u->board.count == 0, what);
  };
  refused(data, size, SAVE_VERSION + 1, "another version is refused");
  refused(data, SAVE_HEADER, SAVE_VERSION, "a save with no rectangle count is refused");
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
  bad[SAVE_HEADER + 1 + 2] = 9;  // a width past the 8 x 8 board's edge
  refused(bad, size, SAVE_VERSION, "a rectangle off the board is refused");
  std::memcpy(bad, data, size);
  bad[SAVE_HEADER + 1 + 4 + 0] = 1;  // the second starts at (1, 1), inside the first
  bad[SAVE_HEADER + 1 + 4 + 1] = 1;
  bad[SAVE_HEADER + 1 + 4 + 2] = 1;
  bad[SAVE_HEADER + 1 + 4 + 3] = 1;
  refused(bad, size, SAVE_VERSION, "a rectangle starting inside another is refused");
  std::memcpy(bad, data, size);
  // The first becomes (5, 3) to (5, 4): the second, (4, 4) to (7, 4), starts clear of it but
  // runs over (5, 4).
  bad[SAVE_HEADER + 1 + 0] = 5;
  bad[SAVE_HEADER + 1 + 1] = 3;
  bad[SAVE_HEADER + 1 + 2] = 1;
  bad[SAVE_HEADER + 1 + 3] = 2;
  refused(bad, size, SAVE_VERSION, "a rectangle overlapping another is refused");
  delete s;
  delete t;
  delete u;
}

}  // namespace

int main() {
  checkBoards();
  checkTaps();
  checkUndoPastTheLog();
  checkPagesAndSizes();
  checkLayout();
  checkSave();
  if (failures == 0) std::printf("shikaku: all tests passed\n");
  return failures == 0 ? 0 : 1;
}
