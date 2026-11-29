#pragma once

#include <cstdint>

#include "reversi_rules.h"

// A game of Reversi as PocketPlay keeps it: who it's against, and the squares played
// from the opening, in order. The board always follows from those moves, so UNDO and
// a save are both just a shorter or longer list, and a save that doesn't replay is
// refused. No screen or card code, so tests/reversi/ can play it.
namespace reversi {

constexpr int kTwoPlayers = kLevels;  // the opponent after the computer's four levels
constexpr int kOpponents = kLevels + 1;
constexpr int kMaxMoves = kMaxCells - 4;  // every square but the four of the opening

struct Match {
  uint8_t opponent = 0;  // a level of the computer, or kTwoPlayers
  uint8_t side = 8;      // 8 or 6
  uint8_t you = Black;   // your colour against the computer; black moves first
  uint8_t moves[kMaxMoves] = {};
  int count = 0;
  Board board;  // where the moves lead
};

inline bool validSide(int side) { return side == 6 || side == 8; }
inline bool twoPlayers(const Match& m) { return m.opponent == kTwoPlayers; }
inline bool finished(const Match& m) { return over(m.board); }
inline bool computerToMove(const Match& m) { return !twoPlayers(m) && !finished(m) && m.board.turn != m.you; }

// Plays the moves again from the opening. False if one of them isn't allowed, or comes
// after the end. With movers, it's given the colour that played each move.
inline bool replay(Match& m, uint8_t* movers = nullptr) {
  if (!validSide(m.side) || m.count < 0 || m.count > m.side * m.side - 4) return false;
  start(m.board, m.side);
  for (int i = 0; i < m.count; ++i) {
    if (over(m.board)) return false;
    if (movers != nullptr) movers[i] = m.board.turn;
    if (play(m.board, m.moves[i]) == Played::No) return false;
  }
  return true;
}

inline void begin(Match& m, int opponent, int side, uint8_t you) {
  m = Match{};
  m.opponent = static_cast<uint8_t>(opponent);
  m.side = static_cast<uint8_t>(side);
  m.you = you;
  start(m.board, side);
}

inline Played record(Match& m, int at) {
  const Played played = play(m.board, at);
  if (played != Played::No) m.moves[m.count++] = static_cast<uint8_t>(at);
  return played;
}

// A square tapped by a player: refused on the computer's turn and after the end.
inline Played playerMove(Match& m, int at) {
  if (finished(m) || computerToMove(m) || m.count >= kMaxMoves) return Played::No;
  return record(m, at);
}

// The computer's move at its level, when it's its turn.
inline Played computerMove(Match& m, Rng& rng) {
  if (!computerToMove(m) || m.count >= kMaxMoves) return Played::No;
  const int at = choose(m.board, m.opponent, rng);
  if (at < 0) return Played::No;
  return record(m, at);
}

// The last move a player made, as CrossPlay's history keeps it: against the computer,
// yours, with the computer's answer taken back too; between two players, the last
// move. -1 for none.
inline int lastPlayerMove(const Match& m) {
  Match copy = m;
  uint8_t movers[kMaxMoves];
  if (!replay(copy, movers)) return -1;
  for (int i = m.count - 1; i >= 0; --i) {
    if (twoPlayers(m) || movers[i] == m.you) return i;
  }
  return -1;
}

// Only on a player's turn of a game still running, as in CrossPlay.
inline bool canUndo(const Match& m) { return !finished(m) && !computerToMove(m) && lastPlayerMove(m) >= 0; }

inline bool undo(Match& m) {
  if (!canUndo(m)) return false;
  m.count = lastPlayerMove(m);
  return replay(m);
}

enum class Result : uint8_t { Won, Lost, Drawn };

// How a finished game against the computer ended, for you.
inline Result resultFor(const Match& m) {
  const int mine = m.board.count(m.you);
  const int theirs = m.board.count(other(m.you));
  return mine > theirs ? Result::Won : mine < theirs ? Result::Lost : Result::Drawn;
}

}  // namespace reversi
