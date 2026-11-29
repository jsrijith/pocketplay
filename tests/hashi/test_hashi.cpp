// Hashi with no panel, after touch-licorice-apps' test_hashi.py: every bank puzzle has one
// solution, reached by its level's reasoning; the edges and crossings; a solution played by taps on
// the water; a crossing bridge refused, UNDO, island-to-island taps and RESTART; the place and the
// bridges kept across a save; and levels.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>

#include "hashi_flow.h"
#include "hashi_layout.h"
#include "hashi_rules.h"
#include "hashi_save.h"
#include "hashi_solver.h"

using namespace hashi;

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    failures++;
  }
}

// The cells strictly between an edge's islands, as make_bank.py's Puzzle keeps them.
std::set<int> between(const Puzzle& p, const Edge& e) {
  std::set<int> cells;
  const int step = e.across ? 1 : p.n;
  for (int c = e.a + step; c < e.b; c += step) cells.insert(c);
  return cells;
}

void checkBanks() {
  int maxIslands = 0;
  int maxEdges = 0;
  for (int lvl = 0; lvl < kLevels; lvl++) {
    const Level& l = level(lvl);
    std::set<std::string> seen;
    for (int k = 0; k < kBankPuzzles; k++) {
      const char* line = l.lines[k];
      check(static_cast<int>(std::strlen(line)) == l.n * l.n, "a bank line is n x n");
      check(seen.insert(line).second, "no puzzle twice in a bank");
      Puzzle p;
      if (!parse(line, l.n, p)) {
        check(false, "every bank line parses");
        continue;
      }
      if (p.islandCount > maxIslands) maxIslands = p.islandCount;
      if (p.edgeCount > maxEdges) maxEdges = p.edgeCount;

      // Edges in the source's order, over water only; crossings as shared cells of water.
      for (int e = 0; e < p.edgeCount; e++) {
        const Edge& ed = p.edges[e];
        check(e == 0 || p.edges[e - 1].a <= ed.a, "edges in island order");
        check(ed.across ? ed.a / l.n == ed.b / l.n : ed.a % l.n == ed.b % l.n, "an edge is straight");
        const std::set<int> cells = between(p, ed);
        check(!cells.empty(), "an edge crosses water");
        for (int c : cells) check(p.need[c] == 0, "an edge passes over no island");
        std::set<int> crossing;
        for (int f = 0; f < p.edgeCount; f++) {
          if (f == e) continue;
          const std::set<int> other = between(p, p.edges[f]);
          for (int c : cells) {
            if (other.count(c)) {
              crossing.insert(f);
              break;
            }
          }
        }
        check(crossing == std::set<int>(p.cross[e], p.cross[e] + p.crossCount[e]), "the crossings are the edges sharing water");
      }

      const hashisolve::Graph g = hashisolve::graphOf(p);
      check(hashisolve::countSolutions(g) == 1, "every puzzle has one solution");
      check(hashisolve::solveLogic(g, lvl + 1), "every puzzle is solved by its level's reasoning");
      if (lvl > 0) check(!hashisolve::solveLogic(g, lvl), "no puzzle is easy enough for the level below");
    }
  }
  std::printf("banks: at most %d islands and %d edges\n", maxIslands, maxEdges);
  check(maxIslands <= kMaxIslands && maxEdges <= kMaxEdges, "the banks fit the arrays");
}

void checkRules() {
  // Two islands with water between, and a third below the first: 2=2 is a full pair, apart.
  Puzzle p;
  check(parse("2.2..........1...........", 5, p), "a small board parses");
  check(!parse("2.2..", 5, p), "a short line is refused");
  check(!parse("9.2..........1...........", 5, p), "a 9 is refused");
  check(!parse("2.2..........1.....x.....", 5, p), "a stray letter is refused");
  check(parse("....1....." "....1....." "1........1" "..........", 10, p) == false, "a line of the wrong length is refused");

  // A plus: a bridge across the middle crosses one down it.
  check(parse(".1." "1.1" ".1.", 3, p) == false, "a side under 4 is refused");
  check(parse("..1.." "....." "1...1" "....." "..1..", 5, p), "a plus parses");
  check(p.edgeCount == 2, "a plus has two edges");
  check(p.crossCount[0] == 1 && p.cross[0][0] == 1 && p.crossCount[1] == 1, "the two edges of a plus cross");
  Bridges br;
  br.count[0] = 1;
  check(blocked(p, br, 1), "a bridge blocks the one it crosses");
  check(!blocked(p, br, 0), "a bridge doesn't block itself");
  check(countAt(p, br, 2) == 1 && countAt(p, br, 22) == 1 && countAt(p, br, 10) == 0, "bridges counted at each end");
  check(!solved(p, br), "a plus can't be solved");
}

struct Player {
  State s;
  Layout l;

  explicit Player(int lvl) { open(lvl); }

  void open(int lvl) {
    s.level = static_cast<uint8_t>(lvl);
    loadPuzzle(s);
    l = layoutFor(s.puzzle.n);
  }

  // A tap as the screen makes one: an island first, then the water.
  Change tap(int x, int y) {
    const int i = islandAt(s.puzzle, l, x, y);
    if (i >= 0) return tapIsland(s, i);
    return tapEdge(s, edgeAt(s.puzzle, l, x, y));
  }

  // A tap on the water of edge e, a quarter cell past the cell beside its first island, as the
  // source's test taps (a crossing edge's line runs through the centre).
  Change tapWater(int e) {
    const Edge& ed = s.puzzle.edges[e];
    const int x = centerX(l, ed.a) + (ed.across ? l.cell + l.cell / 4 : 0);
    const int y = centerY(l, ed.a) + (ed.across ? 0 : l.cell + l.cell / 4);
    check(edgeAt(s.puzzle, l, x, y) == e, "a tap on the water finds its edge");
    return tap(x, y);
  }

  Change tapIslandCentre(int cell) { return tap(centerX(l, cell), centerY(l, cell)); }

  // The one solution, laid by taps on the water.
  Change playSolution() {
    const hashisolve::Values sol = hashisolve::solution(hashisolve::graphOf(s.puzzle));
    check(static_cast<int>(sol.size()) == s.puzzle.edgeCount, "a solution has a value per edge");
    Change last = Change::None;
    for (int e = 0; e < static_cast<int>(sol.size()); e++) {
      for (int k = 0; k < sol[e]; k++) last = tapWater(e);
    }
    return last;
  }
};

void checkTaps() {
  // Every edge of every puzzle can be tapped, and every island's centre is that island.
  for (int lvl = 0; lvl < kLevels; lvl++) {
    for (int k = 0; k < kBankPuzzles; k += 7) {
      Player pl(lvl);
      pl.s.place[lvl] = static_cast<uint8_t>(k);
      pl.open(lvl);
      for (int e = 0; e < pl.s.puzzle.edgeCount; e++) {
        const Edge& ed = pl.s.puzzle.edges[e];
        const int x = centerX(pl.l, ed.a) + (ed.across ? pl.l.cell + pl.l.cell / 4 : 0);
        const int y = centerY(pl.l, ed.a) + (ed.across ? 0 : pl.l.cell + pl.l.cell / 4);
        check(islandAt(pl.s.puzzle, pl.l, x, y) < 0 && edgeAt(pl.s.puzzle, pl.l, x, y) == e, "every edge can be tapped");
      }
      for (int i = 0; i < pl.s.puzzle.islandCount; i++) {
        const int c = pl.s.puzzle.islands[i];
        check(islandAt(pl.s.puzzle, pl.l, centerX(pl.l, c), centerY(pl.l, c)) == c, "every island can be tapped");
      }
      const Layout& l = pl.l;
      check(l.left >= 16 && l.left + l.cell * l.n <= kScreenWidth - 16, "the board fits the margins");
    }
  }
}

void checkPlay() {
  Player pl(0);
  check(pl.s.place[0] == 0 && pl.s.message == Message::Help, "the first easy puzzle opens");
  check(pl.playSolution() == Change::Solved, "the last bridge solves it");
  check(isSolved(pl.s) && pl.s.message == Message::Solved && isDone(pl.s, 0, 0) && doneCount(pl.s, 0) == 1, "solved and marked done");
  check(tapEdge(pl.s, 0) == Change::None, "a solved board takes no bridge");
  check(pl.tapIslandCentre(pl.s.puzzle.islands[0]) == Change::None, "a solved board takes no island tap");
  check(undo(pl.s) == Change::Move && !isSolved(pl.s), "UNDO after solving takes the last bridge back");
  check(isDone(pl.s, 0, 0), "and the puzzle stays solved on MORE");

  // NEXT: a fresh puzzle.
  check(stepPuzzle(pl.s, 1) == Change::NewPuzzle && pl.s.place[0] == 1 && bridgeCount(pl.s) == 0 && !canUndo(pl.s), "NEXT opens the next, empty");
  check(!canRestart(pl.s) && restart(pl.s) == Change::None, "RESTART does nothing on an empty board");
  check(undo(pl.s) == Change::None, "UNDO does nothing with nothing to undo");

  // A crossing bridge is refused, with the message once.
  int a = -1, b = -1;
  for (int lvl = 0; lvl < kLevels && a < 0; lvl++) {
    for (int k = 0; k < kBankPuzzles && a < 0; k++) {
      pl.s.place[lvl] = static_cast<uint8_t>(k);
      pl.open(lvl);
      for (int e = 0; e < pl.s.puzzle.edgeCount && a < 0; e++) {
        if (pl.s.puzzle.crossCount[e] > 0) {
          a = e;
          b = pl.s.puzzle.cross[e][0];
        }
      }
    }
  }
  check(a >= 0, "some puzzle has crossing edges");
  if (a >= 0) {
    check(pl.tapWater(a) == Change::Move, "a bridge");
    check(pl.tapWater(b) == Change::View && pl.s.bridges.count[b] == 0 && pl.s.message == Message::Cross, "a crossing bridge is refused");
    check(pl.tapWater(b) == Change::None, "refused again, nothing changes");
    check(undo(pl.s) == Change::Move && pl.s.bridges.count[a] == 0 && pl.s.message == Message::Help, "UNDO takes the bridge back");
    check(pl.tapWater(b) == Change::Move && pl.s.bridges.count[b] == 1, "with it gone, the other goes in");
  }

  // Island to island: select, then the second cycles the edge between; a tap on the same deselects.
  const Edge ed = pl.s.puzzle.edges[0];
  const int before = pl.s.bridges.count[0];
  check(pl.tapIslandCentre(ed.a) == Change::View && pl.s.selected == ed.a, "the first island is selected");
  check(pl.tapIslandCentre(ed.a) == Change::View && pl.s.selected == -1, "tapped again, it isn't");
  pl.tapIslandCentre(ed.b);
  const Change c = pl.tapIslandCentre(ed.a);
  if (before == 0 && blocked(pl.s.puzzle, pl.s.bridges, 0)) {
    check(c == Change::View && pl.s.message == Message::Cross, "island to island refuses a crossing too");
  } else {
    check(c == Change::Move && pl.s.bridges.count[0] == (before + 1) % 3 && pl.s.selected == -1, "island to island cycles the edge");
  }
  // Two islands not in line: a message, and the second is selected instead.
  int far = -1;
  for (int k = 0; k < pl.s.puzzle.islandCount && far < 0; k++) {
    const int cell = pl.s.puzzle.islands[k];
    if (cell != ed.a && edgeBetween(pl.s.puzzle, ed.a, cell) < 0) far = cell;
  }
  check(far >= 0, "an island out of line");
  pl.tapIslandCentre(ed.a);
  check(pl.tapIslandCentre(far) == Change::View && pl.s.message == Message::NotInLine && pl.s.selected == far, "out of line: said, and the second selected");
  check(pl.tap(2, 790) == Change::None, "a tap off the board changes nothing");

  check(canRestart(pl.s) && restart(pl.s) == Change::NewPuzzle && bridgeCount(pl.s) == 0 && !canUndo(pl.s), "RESTART clears the board");

  // UNDO keeps the newest steps past its limit.
  Player many(0);
  for (int k = 0; k < kUndoSteps + 20; k++) setBridge(many.s, 0, k % 2 + 1);
  check(many.s.undoCount == kUndoSteps, "UNDO holds its limit");
  check(undo(many.s) == Change::Move && many.s.bridges.count[0] == (kUndoSteps + 18) % 2 + 1, "and the newest step comes back first");
}

void checkPagesAndLevels() {
  Player pl(0);
  pl.s.place[0] = 4;
  pl.open(0);
  check(openMore(pl.s) == Change::View && pl.s.view == View::More, "MORE opens");
  check(openMore(pl.s) == Change::None, "MORE twice changes nothing");
  check(pl.tapWater(0) == Change::None && bridgeCount(pl.s) == 0, "the board takes no taps under MORE");
  check(chooseLevel(pl.s, 2) == Change::NewPuzzle && pl.s.level == 2 && pl.s.place[0] == 4 && pl.s.view == View::Board, "a level opens at your place there");
  pl.l = layoutFor(pl.s.puzzle.n);
  check(pl.s.puzzle.n == 11, "the hard level is 11 x 11");
  check(pl.playSolution() == Change::Solved && isDone(pl.s, 2, 0), "a hard puzzle solved by taps");
  openMore(pl.s);
  check(chooseLevel(pl.s, 2) == Change::View && pl.s.view == View::Board && isSolved(pl.s), "the level you're on goes back to the board as it was");
  openMore(pl.s);
  check(chooseLevel(pl.s, 0) == Change::NewPuzzle && pl.s.level == 0 && pl.s.place[0] == 4, "back to easy, at its place");
  openMore(pl.s);
  check(openRules(pl.s) == Change::View && pl.s.view == View::Rules, "HOW TO PLAY opens");
  check(stepPuzzle(pl.s, 1) == Change::None, "Up and Down do nothing on HOW TO PLAY");
  check(closePage(pl.s) == Change::View && pl.s.view == View::Board && closePage(pl.s) == Change::None, "PLAY goes back to the board");
  check(stepPuzzle(pl.s, -5) == Change::NewPuzzle && pl.s.place[0] == kBankPuzzles - 1, "PREVIOUS wraps round");
  check(stepPuzzle(pl.s, 1) == Change::NewPuzzle && pl.s.place[0] == 0, "NEXT wraps round");
}

void checkSave() {
  Player pl(1);
  pl.s.place[1] = 37;
  pl.s.place[0] = 12;
  pl.open(1);
  pl.s.done[0][3] = 0x5A;
  pl.tapWater(0);
  pl.tapWater(0);
  pl.tapWater(pl.s.puzzle.edgeCount - 1);
  uint8_t data[SAVE_MAX];
  const size_t size = pack(pl.s, data);
  check(size == SAVE_HEADER + static_cast<size_t>(pl.s.puzzle.edgeCount) && size <= 512, "the save fits");

  State back;
  check(unpack(SAVE_VERSION, data, size, back), "a save loads");
  check(back.level == 1 && back.place[1] == 37 && back.place[0] == 12 && back.done[0][3] == 0x5A, "the place and solved puzzles come back");
  check(std::memcmp(back.bridges.count, pl.s.bridges.count, sizeof(back.bridges.count)) == 0, "the bridges come back");
  check(back.undoCount == 0 && back.selected == -1 && back.view == View::Board && back.message == Message::Help, "undo and selection start fresh");

  // A solved board loads solved.
  Player won(0);
  won.playSolution();
  const size_t wonSize = pack(won.s, data);
  State wonBack;
  check(unpack(SAVE_VERSION, data, wonSize, wonBack) && isSolved(wonBack) && wonBack.message == Message::Solved, "a solved board loads solved");

  // Damaged saves are refused and change nothing.
  pack(pl.s, data);
  State keep;
  keep.place[2] = 9;
  auto refused = [&](uint8_t version, const uint8_t* bytes, size_t n, const char* what) {
    check(!unpack(version, bytes, n, keep) && keep.place[2] == 9, what);
  };
  refused(2, data, size, "another version is refused");
  refused(SAVE_VERSION, data, size - 1, "a short save is refused");
  refused(SAVE_VERSION, data, 3, "a header cut short is refused");
  uint8_t bad[SAVE_MAX];
  std::memcpy(bad, data, size);
  bad[0] = kLevels;
  refused(SAVE_VERSION, bad, size, "a level past the last is refused");
  std::memcpy(bad, data, size);
  bad[2] = kBankPuzzles;
  refused(SAVE_VERSION, bad, size, "a place past the bank is refused");
  std::memcpy(bad, data, size);
  bad[SAVE_HEADER - 1]++;
  refused(SAVE_VERSION, bad, size + 1, "the wrong number of edges is refused");
  std::memcpy(bad, data, size);
  bad[SAVE_HEADER] = 3;
  refused(SAVE_VERSION, bad, size, "three bridges are refused");

  // Crossing bridges are refused.
  for (int k = 0; k < kBankPuzzles; k++) {
    Player cr(2);
    cr.s.place[2] = static_cast<uint8_t>(k);
    cr.open(2);
    int e = -1;
    for (int q = 0; q < cr.s.puzzle.edgeCount && e < 0; q++) {
      if (cr.s.puzzle.crossCount[q]) e = q;
    }
    if (e < 0) continue;
    const size_t n = pack(cr.s, bad);
    bad[SAVE_HEADER + e] = 1;
    bad[SAVE_HEADER + cr.s.puzzle.cross[e][0]] = 1;
    refused(SAVE_VERSION, bad, n, "crossing bridges are refused");
    break;
  }
}

}  // namespace

int main() {
  checkRules();
  checkBanks();
  checkTaps();
  checkPlay();
  checkPagesAndLevels();
  checkSave();
  if (failures) {
    std::printf("hashi: %d failure(s)\n", failures);
    return 1;
  }
  std::printf("hashi: all passed\n");
  return 0;
}
