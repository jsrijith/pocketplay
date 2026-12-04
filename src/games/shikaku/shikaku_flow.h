#pragma once

#include <cstdint>

#include "shikaku_bank.h"
#include "shikaku_rules.h"

// What each tap and swipe does to Shikaku, with no screen or card, so it can be tested off the
// device: the board, the MORE page and how to play, your place and solved boards in every size.
namespace shikaku {

enum class View : uint8_t { Board, More, Rules };

// What a tap changed, for the screen to choose its refresh and whether to save.
enum class Change : uint8_t { None, View, Move, NewPuzzle, Solved };

constexpr int kDoneBytes = 4;  // 30 boards a size, a bit each
static_assert(kDoneBytes * 8 >= kPerSize, "every board has a solved bit");
constexpr int kLogMax = 200;
constexpr uint8_t kRemove = 0xFF;

inline const char* sizeLabel(int size) {
  static const char* const kLabels[kSizes] = {"6X6", "8X8", "10X10"};
  return kLabels[size];
}

// One finished change, for UNDO: a rectangle from corner cell a to corner cell b, or with b
// kRemove, the rectangle on cell a taken away. Cells are y * side + x.
struct Action {
  uint8_t a;
  uint8_t b;
};

struct State {
  uint8_t level = 0;  // the size: 6X6, 8X8 or 10X10
  uint8_t place[kSizes] = {};
  uint8_t done[kSizes][kDoneBytes] = {};
  Shikaku board;  // what's on screen
  // UNDO replays the log onto base, the board before the oldest change it holds. Past kLogMax the
  // oldest change goes into base, so the newest are always there to undo.
  Shikaku base;
  Action log[kLogMax] = {};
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
inline bool hasAnchor(const State& s) { return s.board.anchorX >= 0; }

// The board at your place in the size, with nothing drawn on it. Only the board on screen keeps
// its rectangles, as in the source.
inline void loadPuzzle(State& s) {
  s.board.load(boardOf(s.level, s.place[s.level]));
  s.base = s.board;
  s.logCount = 0;
  s.view = View::Board;
}

// After the rectangles are put back from a save: nothing to undo.
inline void settle(State& s) {
  s.board.anchorX = s.board.anchorY = -1;
  s.base = s.board;
  s.logCount = 0;
}

inline void play(Shikaku& k, Action a) {
  const int w = k.b.w;
  if (a.b == kRemove) {
    k.anchorX = k.anchorY = -1;
    k.tap(a.a % w, a.a / w);
    return;
  }
  k.anchorX = static_cast<int8_t>(a.a % w);
  k.anchorY = static_cast<int8_t>(a.a / w);
  k.tap(a.b % w, a.b / w);
}

// A change made: logged for UNDO, and the board checked.
inline Change made(State& s, Action a) {
  if (s.logCount == kLogMax) {
    play(s.base, s.log[0]);
    for (int k = 1; k < kLogMax; k++) s.log[k - 1] = s.log[k];
    s.logCount--;
  }
  s.log[s.logCount++] = a;
  if (!isSolved(s)) return Change::Move;
  s.done[s.level][s.place[s.level] / 8] |= static_cast<uint8_t>(1 << (s.place[s.level] % 8));
  return Change::Solved;
}

inline bool onBoard(const State& s, int cell) { return cell >= 0 && cell < s.board.b.w * s.board.b.h; }

// A tap on a cell: on a rectangle it takes it away; otherwise the first is a corner, and the
// second closes the rectangle between them, taking away any it lands on.
inline Change tapCell(State& s, int cell) {
  if (s.view != View::Board || isSolved(s) || !onBoard(s, cell)) return Change::None;
  const int w = s.board.b.w;
  if (!hasAnchor(s)) {
    if (s.board.rectAt(cell % w, cell / w) < 0) {
      s.board.tap(cell % w, cell / w);  // a corner, waiting for the second
      return Change::View;
    }
    const Action a{static_cast<uint8_t>(cell), kRemove};
    play(s.board, a);
    return made(s, a);
  }
  const Action a{static_cast<uint8_t>(s.board.anchorY * w + s.board.anchorX), static_cast<uint8_t>(cell)};
  play(s.board, a);
  return made(s, a);
}

// A finger drawn from one corner to the other: the rectangle between, as two taps would make it,
// even where it starts on a rectangle already there. A corner tapped before is let go.
inline Change swipe(State& s, int from, int to) {
  if (s.view != View::Board || isSolved(s) || !onBoard(s, from) || !onBoard(s, to)) return Change::None;
  const Action a{static_cast<uint8_t>(from), static_cast<uint8_t>(to)};
  play(s.board, a);
  return made(s, a);
}

inline bool canUndo(const State& s) { return s.view == View::Board && (hasAnchor(s) || s.logCount > 0); }

// UNDO: a corner waiting for its second goes first, then the last change.
inline Change undo(State& s) {
  if (!canUndo(s)) return Change::None;
  if (hasAnchor(s)) {
    s.board.anchorX = s.board.anchorY = -1;
    return Change::View;
  }
  s.logCount--;
  s.board = s.base;
  for (int k = 0; k < s.logCount; k++) play(s.board, s.log[k]);
  return Change::Move;
}

inline bool canRestart(const State& s) { return s.view == View::Board && (s.board.count > 0 || hasAnchor(s)); }

// RESTART: every rectangle off, and nothing left to undo.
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
  s.board.anchorX = s.board.anchorY = -1;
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

}  // namespace shikaku
