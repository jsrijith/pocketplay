// Slitherlink with no panel. The first part is the source's (davozola's CrossPlay fork,
// host-tests/logic/test_logic.cpp): every board is solved again, must have exactly one solution,
// and that solution, played through the rules, must read as solved and survive a save, with one
// changed edge unsolving it. The rest is PocketPlay's: taps, UNDO, RESTART, NEXT and the sizes, the
// edge under a tap, and the save refusing what it shouldn't load.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "slitherlink_flow.h"
#include "slitherlink_layout.h"
#include "slitherlink_rules.h"
#include "slitherlink_save.h"
#include "slitherlink_solver.h"

using namespace slitherlink;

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

// The source's checks, for the Slitherlink boards.
void checkBoards() {
  uint8_t blob[512];
  for (int size = 0; size < kSizes; ++size) {
    for (int n = 0; n < boardsPerSize(); ++n) {
      const Board b = boardOf(size, n);
      check(std::strlen(b.cells) == static_cast<size_t>(b.w) * b.h, "slither board length");
      std::string in;
      check(logicsolve::slither(asP(b), &in, 2, 50000000) == 1, "slither has one solution");
      auto s = new Slither;
      s->load(b);
      check(!s->solved(), "an empty slither is not solved");
      auto inside = [&](int x, int y) { return x >= 0 && y >= 0 && x < b.w && y < b.h && in[y * b.w + x] == '1'; };
      for (int y = 0; y <= b.h; ++y)
        for (int x = 0; x < b.w; ++x)
          if (inside(x, y - 1) != inside(x, y)) s->cycleH(x, y);
      for (int y = 0; y < b.h; ++y)
        for (int x = 0; x <= b.w; ++x)
          if (inside(x - 1, y) != inside(x, y)) s->cycleV(x, y);
      check(s->solved(), "slither solution reads as solved");
      const int len = s->save(blob, sizeof(blob));
      auto t = new Slither;
      t->load(b);
      check(len > 0 && t->restore(blob, len) && t->solved(), "slither survives a save");
      s->cycleH(0, 0);
      check(!s->solved(), "one changed edge unsolves it");
      s->cycleH(0, 0);  // now a cross where there was a line or none
      s->cycleH(0, 0);
      check(s->solved(), "three taps come back round");
      delete s;
      delete t;
    }
  }
}

// The edges of the loop for the board on screen, numbered as slitherlink_flow.h numbers them.
std::vector<int> solutionEdges(const State& s) {
  const Board& b = s.board.b;
  std::string in;
  logicsolve::slither(asP(b), &in, 2, 50000000);
  auto inside = [&](int x, int y) { return x >= 0 && y >= 0 && x < b.w && y < b.h && in[y * b.w + x] == '1'; };
  std::vector<int> edges;
  for (int y = 0; y <= b.h; ++y)
    for (int x = 0; x < b.w; ++x)
      if (inside(x, y - 1) != inside(x, y)) edges.push_back(y * b.w + x);
  const int nh = (b.h + 1) * b.w;
  for (int y = 0; y < b.h; ++y)
    for (int x = 0; x <= b.w; ++x)
      if (inside(x - 1, y) != inside(x, y)) edges.push_back(nh + y * (b.w + 1) + x);
  return edges;
}

void checkTaps() {
  auto s = new State;
  loadPuzzle(*s);
  check(edges(s->board) == 2 * 7 * 6, "a 6x6 board has 84 edges");
  check(tapEdge(*s, -1) == Change::None && tapEdge(*s, edges(s->board)) == Change::None, "an edge off the board changes nothing");
  check(!canUndo(*s) && !canRestart(*s), "a fresh board has nothing to undo or restart");
  check(tapEdge(*s, 0) == Change::Move && s->board.hz[0] == Slither::Line, "the first tap is a line");
  check(tapEdge(*s, 0) == Change::Move && s->board.hz[0] == Slither::Cross, "the second a cross");
  check(tapEdge(*s, 0) == Change::Move && s->board.hz[0] == Slither::None, "the third clears it");
  const int vertical = 6 * 7 + 7 + 3;  // second row of vertical edges, fourth along
  check(tapEdge(*s, vertical) == Change::Move && s->board.vt[7 + 3] == Slither::Line, "a vertical edge is a line");
  check(edgeAt(s->board, vertical) == Slither::Line, "and reads back as one");
  check(undo(*s) == Change::Move && s->board.vt[7 + 3] == Slither::None, "UNDO takes it back");
  check(undo(*s) == Change::Move && s->board.hz[0] == Slither::Cross, "then brings back the cross");
  check(undo(*s) == Change::Move && undo(*s) == Change::Move && !anyMark(*s) && !canUndo(*s), "then nothing");
  tapEdge(*s, 5);
  check(restart(*s) == Change::NewPuzzle && !anyMark(*s) && !canUndo(*s), "RESTART clears the board");

  // Played to the end through taps: solved, marked, and then the board refuses taps.
  const std::vector<int> loop = solutionEdges(*s);
  Change last = Change::None;
  for (const int e : loop) last = tapEdge(*s, e);
  check(last == Change::Solved && isSolved(*s) && isDone(*s, 0, 0), "the last line solves and marks it");
  check(doneCount(*s, 0) == 1 && doneCount(*s, 1) == 0, "one solved, in its size");
  check(!anyOver(*s), "a solution has no number with too many lines");
  check(tapEdge(*s, 0) == Change::None, "a solved board refuses taps");
  check(undo(*s) == Change::Move && !isSolved(*s), "UNDO takes the last line back");
  delete s;
}

void checkOver() {
  // A 0 with a line beside it has too many lines.
  auto s = new State;
  loadPuzzle(*s);
  int zx = -1, zy = -1;
  for (int i = 0; i < 36 && zx < 0; i++)
    if (s->board.b.cells[i] == '0') {
      zx = i % 6;
      zy = i / 6;
    }
  check(zx >= 0, "the first board has a 0");
  check(!anyOver(*s), "a fresh board has no number over");
  tapEdge(*s, zy * 6 + zx);  // the 0's top side
  check(overClue(s->board, zx, zy) && anyOver(*s), "a line beside a 0 is too many");
  tapEdge(*s, zy * 6 + zx);  // a cross isn't a line
  check(!anyOver(*s), "a cross beside a 0 isn't");
  delete s;
}

void checkUndoPastTheLog() {
  auto s = new State;
  loadPuzzle(*s);
  for (int k = 0; k < kLogMax + 50; k++) tapEdge(*s, 0);
  check(s->logCount == kLogMax, "the log stops at its size");
  const uint8_t before = s->board.hz[0];
  tapEdge(*s, 0);
  undo(*s);
  check(s->board.hz[0] == before, "UNDO past a full log is right");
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
  check(tapEdge(*s, 0) == Change::None, "no taps on the board from MORE");
  check(chooseLevel(*s, 2) == Change::NewPuzzle && s->level == 2 && s->board.b.w == 10, "a size on MORE opens it");
  check(edges(s->board) == 2 * 11 * 10, "a 10x10 board has 220 edges");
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
    const int nh = (n + 1) * n;
    check(l.left >= 16 && l.left + l.cell * n <= kScreenWidth - 16, "the board fits the margins");
    // Every edge is found by a tap on its middle, and a little off it either way.
    bool all = true;
    for (int y = 0; y <= n; y++)
      for (int x = 0; x < n; x++) {
        const int mx = l.left + x * l.cell + l.cell / 2;
        const int my = l.top + y * l.cell;
        all &= edgeAt(l, mx, my) == y * n + x;
        all &= edgeAt(l, mx, my - l.cell / 4) == y * n + x;
        all &= edgeAt(l, mx, my + l.cell / 4) == y * n + x;
      }
    for (int y = 0; y < n; y++)
      for (int x = 0; x <= n; x++) {
        const int mx = l.left + x * l.cell;
        const int my = l.top + y * l.cell + l.cell / 2;
        all &= edgeAt(l, mx, my) == nh + y * (n + 1) + x;
        all &= edgeAt(l, mx - l.cell / 4, my) == nh + y * (n + 1) + x;
        all &= edgeAt(l, mx + l.cell / 4, my) == nh + y * (n + 1) + x;
      }
    check(all, "a tap on or near an edge's middle finds it");
    check(edgeAt(l, l.left + l.cell / 2, l.top + l.cell / 2) == -1, "the middle of a square is no edge");
    check(edgeAt(l, l.left + l.cell / 2, l.top - l.cell / 4) == 0, "just above the board finds its top edge");
    check(edgeAt(l, l.left + l.cell / 2, l.top - l.cell / 2) == -1, "half a square above finds nothing");
    check(edgeAt(l, l.left + n * l.cell + l.cell / 4, l.top + l.cell / 2) == nh + n, "just right of it finds its right edge");
    check(edgeAt(l, l.left + n * l.cell + l.cell / 2, l.top + l.cell / 2) == -1, "half a square right finds nothing");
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
  const int vertical = 9 * 8 + 4;
  tapEdge(*s, 3);  // a line
  tapEdge(*s, vertical);
  tapEdge(*s, vertical);  // a cross
  uint8_t data[SAVE_MAX];
  const size_t size = pack(*s, data);
  check(size == SAVE_HEADER + 2 * 9 * 8, "the save is the header and a byte an edge");

  auto t = new State;
  loadPuzzle(*t);
  check(unpack(SAVE_VERSION, data, size, *t), "a save loads");
  check(t->level == 1 && t->place[1] == 7 && t->place[2] == 29 && t->done[0][0] == 0x05 && t->done[2][3] == 0x20,
        "with the place and the solved boards");
  check(t->board.b.w == 8 && !canUndo(*t), "on its board, with no undo");
  check(edgeAt(t->board, 3) == Slither::Line && edgeAt(t->board, vertical) == Slither::Cross, "and the same edges");

  auto u = new State;
  loadPuzzle(*u);
  const auto refused = [&](const uint8_t* bytes, size_t n, uint8_t version, const char* what) {
    check(!unpack(version, bytes, n, *u) && u->level == 0 && !anyMark(*u), what);
  };
  refused(data, size, SAVE_VERSION + 1, "another version is refused");
  refused(data, SAVE_HEADER, SAVE_VERSION, "a save with no edges is refused");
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
  bad[SAVE_HEADER + 3] = 3;
  refused(bad, size, SAVE_VERSION, "an edge that isn't nothing, a line or a cross is refused");
  delete s;
  delete t;
  delete u;
}

}  // namespace

int main() {
  checkBoards();
  checkTaps();
  checkOver();
  checkUndoPastTheLog();
  checkPagesAndSizes();
  checkLayout();
  checkSave();
  if (failures == 0) std::printf("slitherlink: all tests passed\n");
  return failures == 0 ? 0 : 1;
}
