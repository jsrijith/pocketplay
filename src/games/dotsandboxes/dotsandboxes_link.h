#pragma once

#include <cstdint>
#include <type_traits>

#include "core/link/protocol.h"
#include "dotsandboxes_flow.h"

// Dots and Boxes between two Stickies, with no screen or radio code, so
// tests/dotsandboxes/ can play whole matches. The link passes the turn with every
// state it sends, but a closed square keeps yours, so a turn's lines are held on your
// own board and sent together when you SUBMIT. Seat 1 is whoever draws first, and the
// shared state is the lines in order, which the other Sticky replays to check.
namespace boxes {

struct LinkState {
  uint8_t side = 0;  // squares along each side; 0 until the first line is sent
  uint8_t count = 0;
  uint8_t lines[kMaxLines] = {};
};
static_assert(std::is_trivially_copyable<LinkState>::value, "the link copies the state as bytes");
static_assert(sizeof(LinkState) <= linkplay::kMaxPayloadBytes, "the state fits one packet");

// A nearby game before anything is known: the side comes with the first line.
inline void waitForFirstLine(Match& m) {
  m = Match{};
  m.opponent = kTwoPlayers;
  m.side = 0;
}

// A nearby game seat 1 starts, on its own board size.
inline void startNearby(Match& m, int side) { begin(m, kTwoPlayers, side, 1); }

inline bool sideKnown(const Match& m) { return validSide(m.side); }

inline LinkState toLink(const Match& m) {
  LinkState s;
  s.side = m.side;
  s.count = static_cast<uint8_t>(m.count);
  for (int i = 0; i < m.count; ++i) s.lines[i] = m.lines[i];
  return s;
}

// The state as a game, with who drew each line. False if it doesn't replay.
inline bool fromLink(const LinkState& s, Match& m, uint8_t* movers) {
  Match read;
  read.opponent = kTwoPlayers;
  read.side = s.side;
  read.first = 1;
  read.count = s.count;
  if (s.count > kMaxLines) return false;
  for (int i = 0; i < s.count; ++i) read.lines[i] = s.lines[i];
  if (!replay(read, movers)) return false;
  m = read;
  return true;
}

// Kept only if it's our game with a turn of theirs added: the same board, our lines
// unchanged, at least one new line, every new one theirs, and then our turn or the end.
inline bool isNextMove(const Match& current, const LinkState& incoming, uint8_t mySeat, Match& out) {
  if (sideKnown(current) && incoming.side != current.side) return false;
  if (incoming.count <= current.count) return false;
  for (int i = 0; i < current.count; ++i) {
    if (incoming.lines[i] != current.lines[i]) return false;
  }
  uint8_t movers[kMaxLines];
  Match read;
  if (!fromLink(incoming, read, movers)) return false;
  for (int i = current.count; i < read.count; ++i) {
    if (movers[i] == mySeat) return false;
  }
  if (!finished(read) && read.board.turn != mySeat) return false;
  out = read;
  return true;
}

// Whose turn it is on the board is yours, and it isn't over: a line may be drawn.
inline bool canDraw(const Match& m, uint8_t mySeat) { return sideKnown(m) && !finished(m) && m.board.turn == mySeat; }

// Your lines since the last SUBMIT can go once the turn is done: the last one closed
// nothing, so the board's turn has passed, or the game is over.
inline bool canSubmit(const Match& m, int sent, uint8_t mySeat) {
  return m.count > sent && (finished(m) || m.board.turn != mySeat);
}

// Only lines not yet sent can be taken back.
inline bool canUndoPending(const Match& m, int sent) { return m.count > sent; }

inline bool undoPending(Match& m, int sent) {
  if (!canUndoPending(m, sent)) return false;
  m.count--;
  return replay(m);
}

// Your seat in a game between two Stickies. The first game takes it from the coin
// toss. The link doesn't reset the turn for another game, so whoever didn't send last
// goes first, and the last line of a game always closes a square, so its drawer is
// the board's turn at the end.
inline uint8_t nextSeat(const Match& previous, uint8_t previousSeat, bool goesFirst) {
  if (!sideKnown(previous) || !finished(previous)) return goesFirst ? 1 : 2;
  return previous.board.turn == previousSeat ? 2 : 1;
}

}  // namespace boxes
