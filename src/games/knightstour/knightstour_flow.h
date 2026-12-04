#pragma once

#include <cstdint>

#include "knightstour_rules.h"

// What each tap does to Knight's Tour, with no screen or card, so it can be tested off the device:
// the board, the MORE page and how to play, and each size's record.
namespace knightstour {

enum class View : uint8_t { Board, More, Rules };

enum class Message : uint8_t { Help, CannotJump, Visited, Hint };

// What a tap changed, for the screen to choose its refresh and whether to save.
enum class Change : uint8_t { None, View, Move, NewBoard, Ended };

inline const char* sizeLabel(int size) { return size == 0 ? "6X6" : "8X8"; }

struct State {
  uint8_t size = 1;  // the source starts on 8x8
  Board board;
  uint8_t best[kSizes] = {};    // the most squares visited on each size
  uint16_t tours[kSizes] = {};  // complete tours on each size
  int hintCell = -1;
  Message message = Message::Help;
  View view = View::Board;
};

// reset: an empty board of the size you're on.
inline void newBoard(State& s) {
  clear(s.board, sideOf(s.size));
  s.hintCell = -1;
  s.message = Message::Help;
  s.view = View::Board;
}

inline bool ended(const State& s) { return ended(s.board); }

inline Change say(State& s, Message m) {
  if (s.message == m) return Change::None;
  s.message = m;
  return Change::View;
}

// A tap on a square: places the knight, or jumps it there. Once the board has ended it's left as
// it is for UNDO or NEW.
inline Change tapCell(State& s, int cell) {
  if (s.view != View::Board || ended(s) || cell < 0 || cell >= cells(s.board)) return Change::None;
  if (s.board.order[cell] != 0) return say(s, Message::Visited);
  if (!canGo(s.board, cell)) return say(s, Message::CannotJump);
  go(s.board, cell);
  s.hintCell = -1;
  s.message = Message::Help;
  if (!ended(s)) return Change::Move;
  // finished(): the best so far, and a tour if every square is visited.
  if (s.board.length > s.best[s.size]) s.best[s.size] = static_cast<uint8_t>(s.board.length);
  if (complete(s.board) && s.tours[s.size] < 0xFFFF) s.tours[s.size]++;
  return Change::Ended;
}

inline bool canUndo(const State& s) { return s.view == View::Board && s.board.length > 0; }

inline Change undo(State& s) {
  if (!canUndo(s)) return Change::None;
  undo(s.board);
  s.hintCell = -1;
  s.message = Message::Help;
  return Change::Move;
}

inline bool canHint(const State& s) { return s.view == View::Board && s.board.length > 0 && !ended(s); }

// HINT: frames the square Warnsdorff's rule suggests.
inline Change showHint(State& s) {
  if (!canHint(s)) return Change::None;
  const int cell = hint(s.board);
  if (cell == s.hintCell && s.message == Message::Hint) return Change::None;
  s.hintCell = cell;
  s.message = Message::Hint;
  return Change::View;
}

inline bool canNew(const State& s) { return s.view == View::Board && s.board.length > 0; }

inline Change startNew(State& s) {
  if (!canNew(s)) return Change::None;
  newBoard(s);
  return Change::NewBoard;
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

// A size on MORE starts an empty board of it, as the source's size button does. The size you're on
// goes back to the board as it was.
inline Change chooseSize(State& s, int size) {
  if (s.view != View::More || size < 0 || size >= kSizes) return Change::None;
  if (size == s.size) return closePage(s);
  s.size = static_cast<uint8_t>(size);
  newBoard(s);
  return Change::NewBoard;
}

}  // namespace knightstour
