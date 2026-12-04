#pragma once

#include <cstdint>

#include "slitherlink_bank.h"
#include "slitherlink_rules.h"

// What each tap does to Slitherlink, with no screen or card, so it can be tested off the device:
// the board, the MORE page and how to play, your place and solved boards in every size. Laid out as
// Shikaku's and Akari's, from the same source.
//
// An edge between two dots is numbered as the source's save lays the board out: the horizontal
// ones first, row by row ((h + 1) * w of them), then the vertical ones (h * (w + 1)).
namespace slitherlink {

enum class View : uint8_t { Board, More, Rules };

// What a tap changed, for the screen to choose its refresh and whether to save.
enum class Change : uint8_t { None, View, Move, NewPuzzle, Solved };

constexpr int kDoneBytes = 4;  // 30 boards a size, a bit each
static_assert(kDoneBytes * 8 >= kPerSize, "every board has a solved bit");
constexpr int kLogMax = 200;

inline const char* sizeLabel(int size) {
  static const char* const kLabels[kSizes] = {"6X6", "8X8", "10X10"};
  return kLabels[size];
}

struct State {
  uint8_t level = 0;  // the size: 6X6, 8X8 or 10X10
  uint8_t place[kSizes] = {};
  uint8_t done[kSizes][kDoneBytes] = {};
  Slither board;  // what's on screen
  // UNDO: the edges tapped, newest last. A tap steps an edge round nothing, line and cross, so two
  // more taps on it take one back. Past kLogMax the oldest is dropped.
  uint16_t log[kLogMax] = {};
  int logCount = 0;
  View view = View::Board;
};

inline bool isDone(const State& s, int lvl, int puzzle) { return (s.done[lvl][puzzle / 8] >> (puzzle % 8)) & 1; }

inline int doneCount(const State& s, int lvl) {
  int n = 0;
  for (int p = 0; p < kPerSize; p++) n += isDone(s, lvl, p);
  return n;
}

inline bool isSolved(const State& s) { return s.board.solved(); }

inline int horizontalEdges(const Slither& k) { return (k.b.h + 1) * k.b.w; }
inline int edges(const Slither& k) { return horizontalEdges(k) + k.b.h * (k.b.w + 1); }

// What an edge holds: nothing, a line or a cross.
inline uint8_t edgeAt(const Slither& k, int edge) {
  const int nh = horizontalEdges(k);
  return edge < nh ? k.hz[edge] : k.vt[edge - nh];
}

// One step round nothing, line and cross, through the source's own calls.
inline void cycleEdge(Slither& k, int edge) {
  const int nh = horizontalEdges(k);
  if (edge < nh) {
    k.cycleH(edge % k.b.w, edge / k.b.w);
  } else {
    const int v = edge - nh;
    k.cycleV(v % (k.b.w + 1), v / (k.b.w + 1));
  }
}

inline bool anyMark(const State& s) {
  for (int e = 0; e < edges(s.board); e++)
    if (edgeAt(s.board, e) != Slither::None) return true;
  return false;
}

// True for a clue with more lines round it than its number: the one mistake the board points at
// without giving the answer away, as in the source.
inline bool overClue(const Slither& k, int x, int y) {
  const char ch = k.b.at(x, y);
  return ch != '.' && k.linesAround(x, y) > ch - '0';
}

inline bool anyOver(const State& s) {
  for (int y = 0; y < s.board.b.h; y++)
    for (int x = 0; x < s.board.b.w; x++)
      if (overClue(s.board, x, y)) return true;
  return false;
}

// The board at your place in the size, with nothing on it. Only the board on screen keeps its
// lines, as in the source.
inline void loadPuzzle(State& s) {
  s.board.load(boardOf(s.level, s.place[s.level]));
  s.logCount = 0;
  s.view = View::Board;
}

// An edge: a line, then a cross, then nothing again. An edge off the board changes nothing, and nor
// does a board already solved.
inline Change tapEdge(State& s, int edge) {
  if (s.view != View::Board || isSolved(s) || edge < 0 || edge >= edges(s.board)) return Change::None;
  cycleEdge(s.board, edge);
  if (s.logCount == kLogMax) {
    for (int k = 1; k < kLogMax; k++) s.log[k - 1] = s.log[k];
    s.logCount--;
  }
  s.log[s.logCount++] = static_cast<uint16_t>(edge);
  if (!isSolved(s)) return Change::Move;
  s.done[s.level][s.place[s.level] / 8] |= static_cast<uint8_t>(1 << (s.place[s.level] % 8));
  return Change::Solved;
}

inline bool canUndo(const State& s) { return s.view == View::Board && s.logCount > 0; }

// UNDO: the last tap taken back, by stepping its edge round the other two marks.
inline Change undo(State& s) {
  if (!canUndo(s)) return Change::None;
  const int edge = s.log[--s.logCount];
  cycleEdge(s.board, edge);
  cycleEdge(s.board, edge);
  return Change::Move;
}

inline bool canRestart(const State& s) { return s.view == View::Board && anyMark(s); }

// RESTART: every line and cross off, and nothing left to undo.
inline Change restart(State& s) {
  if (!canRestart(s)) return Change::None;
  loadPuzzle(s);
  return Change::NewPuzzle;
}

// NEXT, PREVIOUS and the Up and Down buttons: round at the ends of the size.
inline Change stepPuzzle(State& s, int delta) {
  if (s.view == View::Rules) return Change::None;
  s.place[s.level] = static_cast<uint8_t>(((s.place[s.level] + delta) % kPerSize + kPerSize) % kPerSize);
  loadPuzzle(s);
  return Change::NewPuzzle;
}

inline Change openMore(State& s) {
  if (s.view != View::Board) return Change::None;
  s.view = View::More;
  return Change::View;
}

inline Change openRules(State& s) {
  if (s.view == View::Rules) return Change::None;
  s.view = View::Rules;
  return Change::View;
}

inline Change closePage(State& s) {
  if (s.view == View::Board) return Change::None;
  s.view = View::Board;
  return Change::View;
}

// A size on MORE: its board at your place there. The one you're on goes back to the board.
inline Change chooseLevel(State& s, int lvl) {
  if (s.view != View::More || lvl < 0 || lvl >= kSizes) return Change::None;
  if (lvl == s.level) return closePage(s);
  s.level = static_cast<uint8_t>(lvl);
  loadPuzzle(s);
  return Change::NewPuzzle;
}

}  // namespace slitherlink
