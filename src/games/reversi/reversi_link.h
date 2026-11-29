#pragma once

#include <cstdint>
#include <type_traits>

#include "core/link/protocol.h"
#include "reversi_flow.h"

// Reversi between two Stickies, with no screen or radio code, so tests/reversi/ can
// play whole matches. The link passes the turn with every state it sends, but a player
// whose opponent has to pass moves again, so a turn's moves are held on your own board
// and sent together when you SUBMIT. Whoever moves first plays black, and the shared
// state is the moves in order, which the other Sticky replays to check.
namespace reversi {

struct LinkState {
  uint8_t side = 0;  // 8 or 6; 0 until the first move is sent
  uint8_t count = 0;
  uint8_t moves[kMaxMoves] = {};
};
static_assert(std::is_trivially_copyable<LinkState>::value, "the link copies the state as bytes");
static_assert(sizeof(LinkState) <= linkplay::kMaxPayloadBytes, "the state fits one packet");

// A nearby game before anything is known: the side comes with the first move.
inline void waitForFirstMove(Match& m) {
  m = Match{};
  m.opponent = kTwoPlayers;
  m.side = 0;
}

// A nearby game that black starts, on black's own board size.
inline void startNearby(Match& m, int side) { begin(m, kTwoPlayers, side, Black); }

inline bool sideKnown(const Match& m) { return validSide(m.side); }

inline LinkState toLink(const Match& m) {
  LinkState s;
  s.side = m.side;
  s.count = static_cast<uint8_t>(m.count);
  for (int i = 0; i < m.count; ++i) s.moves[i] = m.moves[i];
  return s;
}

// The state as a game, with who played each move. False if it doesn't replay.
inline bool fromLink(const LinkState& s, Match& m, uint8_t* movers) {
  if (s.count > kMaxMoves) return false;
  Match read;
  read.opponent = kTwoPlayers;
  read.side = s.side;
  read.count = s.count;
  for (int i = 0; i < s.count; ++i) read.moves[i] = s.moves[i];
  if (!replay(read, movers)) return false;
  m = read;
  return true;
}

// Kept only if it's our game with a turn of theirs added: the same board, our moves
// unchanged, at least one new move, every new one theirs, and then our turn or the end.
inline bool isNextMove(const Match& current, const LinkState& incoming, uint8_t myColour, Match& out) {
  if (sideKnown(current) && incoming.side != current.side) return false;
  if (incoming.count <= current.count) return false;
  for (int i = 0; i < current.count; ++i) {
    if (incoming.moves[i] != current.moves[i]) return false;
  }
  uint8_t movers[kMaxMoves];
  Match read;
  if (!fromLink(incoming, read, movers)) return false;
  for (int i = current.count; i < read.count; ++i) {
    if (movers[i] == myColour) return false;
  }
  if (!finished(read) && read.board.turn != myColour) return false;
  out = read;
  return true;
}

// The board says it's your move, and the game isn't over: a stone may go down.
inline bool canPlace(const Match& m, uint8_t myColour) {
  return sideKnown(m) && !finished(m) && m.board.turn == myColour;
}

// Your moves since the last SUBMIT can go once the turn has passed to them, or the
// game is over.
inline bool canSubmit(const Match& m, int sent, uint8_t myColour) {
  return m.count > sent && (finished(m) || m.board.turn != myColour);
}

// Only moves not yet sent can be taken back.
inline bool canUndoPending(const Match& m, int sent) { return m.count > sent; }

inline bool undoPending(Match& m, int sent) {
  if (!canUndoPending(m, sent)) return false;
  m.count--;
  return replay(m);
}

// Your colour in a game between two Stickies. The first game takes it from the coin
// toss. The link doesn't reset the turn for another game, so whoever didn't send last
// goes first, as black. At the end the board's turn is left with whoever moved last.
inline uint8_t nextColour(const Match& previous, uint8_t previousColour, bool goesFirst) {
  if (!sideKnown(previous) || !finished(previous)) return goesFirst ? Black : White;
  return previous.board.turn == previousColour ? White : Black;
}

}  // namespace reversi
