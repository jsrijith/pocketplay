#pragma once

#include <cstdint>

#include "akari_bank.h"
#include "akari_rules.h"

// What each tap does to Akari, with no screen or card, so it can be tested off the device: the
// board, the MORE page and how to play, your place and solved boards in every size. Laid out as
// Shikaku's, from the same source.
namespace akari {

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
  Akari board;  // what's on screen
  // UNDO: the squares tapped, newest last. A tap steps a square round empty, bulb and dot, so two
  // more taps on it take one back. Past kLogMax the oldest is dropped.
  uint8_t log[kLogMax] = {};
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

inline int cells(const State& s) { return s.board.b.w * s.board.b.h; }

inline bool anyMark(const State& s) {
  for (int i = 0; i < cells(s); i++)
    if (s.board.mark[i] != Akari::Empty) return true;
  return false;
}

// True while a bulb on the board can see another.
inline bool anyClash(const State& s) {
  const int w = s.board.b.w;
  for (int i = 0; i < cells(s); i++)
    if (s.board.clash(i % w, i / w)) return true;
  return false;
}

// The board at your place in the size, with nothing on it. Only the board on screen keeps its
// marks, as in the source.
inline void loadPuzzle(State& s) {
  s.board.load(boardOf(s.level, s.place[s.level]));
  s.logCount = 0;
  s.view = View::Board;
}

// A white square: a bulb, then a dot, then nothing again. A black square or one off the board
// changes nothing, and nor does a board already solved.
inline Change tapCell(State& s, int cell) {
  if (s.view != View::Board || isSolved(s) || cell < 0 || cell >= cells(s)) return Change::None;
  const int w = s.board.b.w;
  if (!s.board.white(cell % w, cell / w)) return Change::None;
  s.board.tap(cell % w, cell / w);
  if (s.logCount == kLogMax) {
    for (int k = 1; k < kLogMax; k++) s.log[k - 1] = s.log[k];
    s.logCount--;
  }
  s.log[s.logCount++] = static_cast<uint8_t>(cell);
  if (!isSolved(s)) return Change::Move;
  s.done[s.level][s.place[s.level] / 8] |= static_cast<uint8_t>(1 << (s.place[s.level] % 8));
  return Change::Solved;
}

inline bool canUndo(const State& s) { return s.view == View::Board && s.logCount > 0; }

// UNDO: the last tap taken back, by stepping its square round the other two marks.
inline Change undo(State& s) {
  if (!canUndo(s)) return Change::None;
  const int cell = s.log[--s.logCount];
  const int w = s.board.b.w;
  s.board.tap(cell % w, cell / w);
  s.board.tap(cell % w, cell / w);
  return Change::Move;
}

inline bool canRestart(const State& s) { return s.view == View::Board && anyMark(s); }

// RESTART: every mark off, and nothing left to undo.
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

}  // namespace akari
