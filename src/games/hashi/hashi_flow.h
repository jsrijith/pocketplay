#pragma once

#include <cstdint>

#include "hashi_rules.h"

// What each tap does to Hashi, with no screen or card, so it can be tested off the device: the
// board, the MORE page and how to play, your place and solved puzzles in every level.
namespace hashi {

enum class View : uint8_t { Board, More, Rules };

enum class Message : uint8_t { Help, Cross, NotInLine, Solved };

// What a tap changed, for the screen to choose its refresh and whether to save.
enum class Change : uint8_t { None, View, Move, NewPuzzle, Solved };

constexpr int kDoneBytes = kBankPuzzles / 8;  // 25, with nothing spare
constexpr int kUndoSteps = 255;

struct Step {
  uint8_t edge;
  uint8_t before;
};

struct State {
  uint8_t level = 0;
  uint8_t place[kLevels] = {};
  uint8_t done[kLevels][kDoneBytes] = {};
  Puzzle puzzle;
  Bridges bridges;
  int selected = -1;  // the island tapped first, waiting for a second in line with it
  Step undo[kUndoSteps] = {};
  int undoCount = 0;
  View view = View::Board;
  Message message = Message::Help;
};

inline bool isDone(const State& s, int lvl, int puzzle) { return (s.done[lvl][puzzle / 8] >> (puzzle % 8)) & 1; }

inline int doneCount(const State& s, int lvl) {
  int n = 0;
  for (int p = 0; p < kBankPuzzles; p++) n += isDone(s, lvl, p);
  return n;
}

inline bool isSolved(const State& s) { return solved(s.puzzle, s.bridges); }

inline int bridgeCount(const State& s) {
  int n = 0;
  for (int e = 0; e < s.puzzle.edgeCount; e++) n += s.bridges.count[e];
  return n;
}

// The puzzle at your place in the level, with no bridges. Only the puzzle on screen keeps its
// bridges, as in the source.
inline void loadPuzzle(State& s) {
  const Level& l = level(s.level);
  parse(l.lines[s.place[s.level]], l.n, s.puzzle);
  s.bridges = Bridges{};
  s.selected = -1;
  s.undoCount = 0;
  s.view = View::Board;
  s.message = Message::Help;
}

// After the bridges are put back from a save.
inline void settle(State& s) { s.message = isSolved(s) ? Message::Solved : Message::Help; }

// One edge to v bridges, unless it's solved, or a new bridge would cross one already there.
inline Change setBridge(State& s, int e, int v) {
  if (isSolved(s) || e < 0 || e >= s.puzzle.edgeCount || v < 0 || v > 2) return Change::None;
  uint8_t& count = s.bridges.count[e];
  if (count == v) return Change::None;
  if (v > 0 && count == 0 && blocked(s.puzzle, s.bridges, e)) {
    if (s.message == Message::Cross) return Change::None;
    s.message = Message::Cross;
    return Change::View;
  }
  // Past the limit the oldest step goes, so the newest are always there to undo.
  if (s.undoCount == kUndoSteps) {
    for (int k = 1; k < kUndoSteps; k++) s.undo[k - 1] = s.undo[k];
    s.undoCount--;
  }
  s.undo[s.undoCount++] = {static_cast<uint8_t>(e), count};
  count = static_cast<uint8_t>(v);
  s.message = Message::Help;
  if (!isSolved(s)) return Change::Move;
  s.done[s.level][s.place[s.level] / 8] |= static_cast<uint8_t>(1 << (s.place[s.level] % 8));
  s.message = Message::Solved;
  return Change::Solved;
}

// None, one, two, none again.
inline Change cycle(State& s, int e) {
  if (e < 0 || e >= s.puzzle.edgeCount) return Change::None;
  return setBridge(s, e, (s.bridges.count[e] + 1) % 3);
}

// A tap on the water of an edge.
inline Change tapEdge(State& s, int e) {
  if (s.view != View::Board || isSolved(s) || e < 0) return Change::None;
  const bool wasSelected = s.selected >= 0;
  s.selected = -1;
  const Change c = cycle(s, e);
  return c == Change::None && wasSelected ? Change::View : c;
}

// A tap on an island: the first is selected, and a second in line with it cycles the edge between.
inline Change tapIsland(State& s, int cell) {
  if (s.view != View::Board || isSolved(s) || cell < 0 || cell >= kMaxCells || s.puzzle.need[cell] == 0) return Change::None;
  if (s.selected >= 0 && s.selected != cell) {
    const int e = edgeBetween(s.puzzle, s.selected, cell);
    if (e >= 0) {
      s.selected = -1;
      const Change c = cycle(s, e);
      return c == Change::None ? Change::View : c;
    }
    s.message = Message::NotInLine;
  }
  s.selected = s.selected != cell ? cell : -1;
  return Change::View;
}

inline bool canUndo(const State& s) { return s.view == View::Board && s.undoCount > 0; }

inline Change undo(State& s) {
  if (!canUndo(s)) return Change::None;
  const Step step = s.undo[--s.undoCount];
  s.bridges.count[step.edge] = step.before;
  s.selected = -1;
  s.message = Message::Help;
  return Change::Move;
}

inline bool canRestart(const State& s) { return s.view == View::Board && bridgeCount(s) > 0; }

// RESTART: every bridge off, and nothing left to undo.
inline Change restart(State& s) {
  if (!canRestart(s)) return Change::None;
  loadPuzzle(s);
  return Change::NewPuzzle;
}

// NEXT, PREVIOUS and the Up and Down buttons: round at the ends of the bank.
inline Change stepPuzzle(State& s, int delta) {
  if (s.view == View::Rules) return Change::None;
  s.place[s.level] = static_cast<uint8_t>(((s.place[s.level] + delta) % kBankPuzzles + kBankPuzzles) % kBankPuzzles);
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

// A level on MORE: its puzzle at your place there. The one you're on goes back to the board.
inline Change chooseLevel(State& s, int lvl) {
  if (s.view != View::More || lvl < 0 || lvl >= kLevels) return Change::None;
  if (lvl == s.level) return closePage(s);
  s.level = static_cast<uint8_t>(lvl);
  loadPuzzle(s);
  return Change::NewPuzzle;
}

}  // namespace hashi
