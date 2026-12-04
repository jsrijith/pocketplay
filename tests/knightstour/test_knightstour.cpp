// Knight's Tour with no panel, after touch-licorice-apps' test_knightstour.py: placing the knight,
// the jumps from a corner, wrong taps, the Warnsdorff hint, complete tours on 6x6 and 8x8 (found by
// a search here), a dead end and UNDO, sizes, and the record and path kept across a save; then the
// cells under a tap, and saves that must be refused.
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

#include "knightstour_flow.h"
#include "knightstour_layout.h"
#include "knightstour_rules.h"
#include "knightstour_save.h"

using namespace knightstour;

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    failures++;
  }
}

int at(int n, int r, int c) { return r * n + c; }

// A full tour from start, by Warnsdorff with backtracking, as the source's test finds one.
bool search(Board& b, std::vector<int>& path) {
  if (complete(b)) return true;
  int moves[8];
  const int count = movesFrom(b, here(b), moves);
  // By fewest onward jumps, in the jumps' order on a tie.
  int onward[8];
  for (int k = 0; k < count; k++) onward[k] = movesFrom(b, moves[k], nullptr);
  for (int i = 1; i < count; i++) {
    for (int j = i; j > 0 && onward[j] < onward[j - 1]; j--) {
      std::swap(onward[j], onward[j - 1]);
      std::swap(moves[j], moves[j - 1]);
    }
  }
  for (int k = 0; k < count; k++) {
    go(b, moves[k]);
    path.push_back(moves[k]);
    if (search(b, path)) return true;
    undo(b);
    path.pop_back();
  }
  return false;
}

std::vector<int> tour(int n, int start) {
  Board b;
  clear(b, n);
  go(b, start);
  std::vector<int> path{start};
  check(search(b, path), "a full tour exists");
  return path;
}

void checkPlay() {
  State s;
  newBoard(s);
  check(s.size == 1 && s.board.n == 8 && s.board.length == 0, "the source starts on an empty 8x8");
  check(!canUndo(s) && !canHint(s) && !canNew(s), "nothing to undo, hint or clear yet");
  check(tapCell(s, -1) == Change::None && tapCell(s, 64) == Change::None, "a tap off the board changes nothing");
  check(tapCell(s, at(8, 0, 0)) == Change::Move && s.board.length == 1 && here(s.board) == 0, "the first tap places it");
  int moves[8];
  check(movesFrom(s.board, 0, moves) == 2, "two jumps from a corner");
  check(tapCell(s, at(8, 0, 1)) == Change::View && s.message == Message::CannotJump, "a knight cannot jump there");
  check(tapCell(s, at(8, 0, 2)) == Change::None, "the same message again changes nothing");
  check(tapCell(s, at(8, 0, 0)) == Change::View && s.message == Message::Visited, "already visited");
  check(showHint(s) == Change::View && s.hintCell >= 0 && s.message == Message::Hint, "the hint frames a square");
  check(showHint(s) == Change::None, "the same hint again changes nothing");
  check(canGo(s.board, s.hintCell), "the hint is a jump the knight can make");
  check(tapCell(s, s.hintCell) == Change::Move && s.hintCell < 0 && s.message == Message::Help, "a jump clears the hint");
  check(undo(s) == Change::Move && s.board.length == 1, "UNDO takes the jump back");
  check(startNew(s) == Change::NewBoard && s.board.length == 0, "NEW clears the board");
}

void checkTours() {
  State s;
  newBoard(s);
  for (int size : {1, 0}) {
    openMore(s);
    chooseSize(s, size);
    if (s.view == View::More) closePage(s);
    const int n = sideOf(size);
    check(s.size == size && s.board.n == n, "the size chosen");
    const auto path = tour(n, 0);
    Change last = Change::None;
    for (int cell : path) last = tapCell(s, cell);
    check(last == Change::Ended && complete(s.board) && ended(s), "a full tour ends the board");
    check(s.best[size] == n * n && s.tours[size] == 1, "a complete tour is counted, with its best");
    check(tapCell(s, 0) == Change::None && !canHint(s), "an ended board refuses taps and hints");
    check(startNew(s) == Change::NewBoard, "NEW after a tour");
  }
  // Played on a smaller board: the Warnsdorff hint alone, followed every move, as the source says
  // usually completes it.
  check(s.size == 0, "back on 6x6");
  tapCell(s, 0);
  while (!ended(s)) {
    showHint(s);
    tapCell(s, s.hintCell);
  }
  std::printf("hint alone from a 6x6 corner: %d of 36\n", s.board.length);
}

void checkDeadEnd() {
  // Random jumps until stuck short of a tour, then UNDO, as the source's test does.
  std::mt19937 rng(3);
  State s;
  newBoard(s);
  for (;;) {
    startNew(s);
    tapCell(s, 0);
    while (!ended(s)) {
      int moves[8];
      const int count = movesFrom(s.board, here(s.board), moves);
      tapCell(s, moves[rng() % count]);
    }
    if (!complete(s.board)) break;
  }
  const int length = s.board.length;
  check(ended(s) && !complete(s.board) && s.best[1] == length && s.tours[1] == 0, "stuck: the best, and no tour");
  check(undo(s) == Change::Move && s.board.length == length - 1 && !ended(s), "UNDO from a dead end");
}

void checkPages() {
  State s;
  newBoard(s);
  tapCell(s, 10);
  check(openMore(s) == Change::View && tapCell(s, 0) == Change::None, "no taps on the board from MORE");
  check(chooseSize(s, 1) == Change::View && s.view == View::Board && s.board.length == 1, "the size you're on goes back");
  openMore(s);
  check(openRules(s) == Change::View && closePage(s) == Change::View && closePage(s) == Change::None, "pages close once");
  openMore(s);
  check(chooseSize(s, 0) == Change::NewBoard && s.board.n == 6 && s.board.length == 0, "a new size, empty");
  check(std::strcmp(sizeLabel(0), "6X6") == 0 && sideOf(1) == 8, "names and sizes");
}

void checkLayout() {
  for (int size = 0; size < kSizes; size++) {
    const int n = sideOf(size);
    const Layout l = layoutFor(n);
    check(l.left >= 16 && l.left + l.cell * n <= kScreenWidth - 16, "the board fits the margins");
    check(cellAt(l, l.left, l.top) == 0, "the top left corner is the first square");
    check(cellAt(l, l.left + l.cell * n - 1, l.top + l.cell * n - 1) == n * n - 1, "the bottom right is the last");
    check(cellAt(l, l.left - 1, l.top) < 0 && cellAt(l, l.left, l.top + l.cell * n) < 0, "off the board is no square");
  }
}

void checkSave() {
  State s;
  newBoard(s);
  s.best[0] = 36;
  s.tours[0] = 300;
  s.best[1] = 51;
  const auto path = tour(8, at(8, 3, 3));
  for (int k = 0; k < 20; k++) tapCell(s, path[k]);
  showHint(s);
  uint8_t data[SAVE_MAX];
  const size_t size = pack(s, data);
  check(size == SAVE_HEADER + 20, "the save is the header and the path");

  State t;
  newBoard(t);
  check(unpack(SAVE_VERSION, data, size, t), "a save loads");
  check(t.size == 1 && t.best[0] == 36 && t.tours[0] == 300 && t.best[1] == 51, "with the record");
  check(t.board.length == 20 && std::memcmp(t.board.path, s.board.path, 20) == 0 && t.hintCell < 0, "and the path");
  check(std::memcmp(t.board.order, s.board.order, sizeof(t.board.order)) == 0, "with its move numbers");

  const auto refused = [&](const uint8_t* bytes, size_t n, uint8_t version, const char* what) {
    State u;
    newBoard(u);
    check(!unpack(version, bytes, n, u) && u.board.length == 0 && u.best[0] == 0, what);
  };
  refused(data, size, SAVE_VERSION + 1, "another version is refused");
  refused(data, size - 1, SAVE_VERSION, "a short save is refused");
  uint8_t bad[SAVE_MAX];
  std::memcpy(bad, data, size);
  bad[0] = kSizes;
  refused(bad, size, SAVE_VERSION, "a size past the last is refused");
  std::memcpy(bad, data, size);
  bad[1] = 37;
  refused(bad, size, SAVE_VERSION, "a best past the board is refused");
  std::memcpy(bad, data, size);
  bad[SAVE_HEADER + 5] = 64;
  refused(bad, size, SAVE_VERSION, "a square off the board is refused");
  std::memcpy(bad, data, size);
  bad[SAVE_HEADER + 5] = bad[SAVE_HEADER + 3];
  refused(bad, size, SAVE_VERSION, "a square twice is refused");
  std::memcpy(bad, data, size);
  bad[SAVE_HEADER + 5] = static_cast<uint8_t>(bad[SAVE_HEADER + 4] + 1);
  refused(bad, size, SAVE_VERSION, "a step that isn't a knight's jump is refused");
}

}  // namespace

int main() {
  checkPlay();
  checkTours();
  checkDeadEnd();
  checkPages();
  checkLayout();
  checkSave();
  if (failures == 0) std::printf("knightstour: all tests passed\n");
  return failures == 0 ? 0 : 1;
}
