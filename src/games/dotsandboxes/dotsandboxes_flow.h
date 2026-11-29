#pragma once

#include <cstdint>

#include "dotsandboxes_rules.h"

// A game of Dots and Boxes as PocketPlay keeps it: who it's against, who started, and
// the lines drawn, in order. The board always follows from those lines, so UNDO and a
// save are both just a shorter or longer list, and a save that doesn't replay is
// refused. No screen or card code, so tests/dotsandboxes/ can play it.
//
// Player 1 is you against the computer, which is player 2.
namespace boxes {

constexpr int kTwoPlayers = kLevels;  // the opponent after the computer's three levels
constexpr int kOpponents = kLevels + 1;
constexpr int kMinSide = 3;
constexpr uint8_t kYou = 1;
constexpr uint8_t kComputer = 2;

struct Match {
  uint8_t opponent = 0;  // a level of the computer, or kTwoPlayers
  uint8_t side = 4;      // squares along each side, 3 to 6
  uint8_t first = kYou;  // who drew the first line: 1 or 2
  uint8_t lines[kMaxLines] = {};
  int count = 0;
  Board board;  // where the lines lead
};

inline bool validSide(int side) { return side >= kMinSide && side <= kMaxSide; }
inline bool twoPlayers(const Match& m) { return m.opponent == kTwoPlayers; }
inline bool finished(const Match& m) { return m.board.over(); }
inline bool computerToMove(const Match& m) { return !twoPlayers(m) && !finished(m) && m.board.turn == kComputer; }

// Draws the lines again from an empty board. False if one of them is already drawn,
// off the board, or comes after the end. With movers, it's given who drew each line.
inline bool replay(Match& m, uint8_t* movers = nullptr) {
  if (!validSide(m.side) || (m.first != 1 && m.first != 2)) return false;
  start(m.board, m.side, m.side);
  m.board.turn = m.first;
  if (m.count < 0 || m.count > m.board.lines()) return false;
  for (int i = 0; i < m.count; ++i) {
    if (m.board.over()) return false;
    if (movers != nullptr) movers[i] = m.board.turn;
    if (draw(m.board, m.lines[i]) < 0) return false;
  }
  return true;
}

inline void begin(Match& m, int opponent, int side, uint8_t first) {
  m = Match{};
  m.opponent = static_cast<uint8_t>(opponent);
  m.side = static_cast<uint8_t>(side);
  m.first = first;
  start(m.board, side, side);
  m.board.turn = first;
}

// The squares the line closed, or -1 when it isn't drawn.
inline int record(Match& m, int line) {
  const int closed = draw(m.board, line);
  if (closed >= 0) m.lines[m.count++] = static_cast<uint8_t>(line);
  return closed;
}

// A line tapped by a player: refused on the computer's turn and after the end.
inline int playerMove(Match& m, int line) {
  if (finished(m) || computerToMove(m)) return -1;
  return record(m, line);
}

// The computer's line at its level, when it's its turn.
inline int computerMove(Match& m, Rng& rng) {
  if (!computerToMove(m)) return -1;
  const int line = choose(m.board, m.opponent, rng);
  if (line < 0) return -1;
  return record(m, line);
}

// The last line a player drew, as CrossPlay's history keeps it: against the computer,
// yours, with the computer's lines after it taken back too; between two players, the
// last line. -1 for none.
inline int lastPlayerMove(const Match& m) {
  Match copy = m;
  uint8_t movers[kMaxLines];
  if (!replay(copy, movers)) return -1;
  for (int i = m.count - 1; i >= 0; --i) {
    if (twoPlayers(m) || movers[i] == kYou) return i;
  }
  return -1;
}

// Only on a player's turn of a game still running, as in the source.
inline bool canUndo(const Match& m) { return !finished(m) && !computerToMove(m) && lastPlayerMove(m) >= 0; }

inline bool undo(Match& m) {
  if (!canUndo(m)) return false;
  m.count = lastPlayerMove(m);
  return replay(m);
}

enum class Result : uint8_t { Won, Lost, Drawn };

// How a finished game against the computer ended, for you.
inline Result resultFor(const Match& m) {
  const int mine = m.board.score[kYou];
  const int theirs = m.board.score[kComputer];
  return mine > theirs ? Result::Won : mine < theirs ? Result::Lost : Result::Drawn;
}

}  // namespace boxes
