#pragma once

#include <cstdint>
#include <cstring>
#include <type_traits>

#include "core/link/protocol.h"
#include "fourqueens_rules.h"

// Four Queens between two Stickies, with no screen or radio code, so tests/fourqueens/
// can play whole matches.
//
// A whole game's moves don't fit one packet (402 bytes against 192), and needn't: each
// device sees every move, so each keeps its own list, and only the newest move travels,
// with the move count and the board after it to check against. Both lists are then the
// same, so the repeat and 200-move draws come out the same on both devices. Whoever
// moves first plays white.
namespace fourqueens {

struct LinkState {
  uint8_t plies = 0;  // moves in the game, this one included
  uint8_t from = 0;
  uint8_t to = 0;
  uint8_t cell[kCells] = {};  // the board after it
};
static_assert(std::is_trivially_copyable<LinkState>::value, "the link copies the state as bytes");
static_assert(sizeof(LinkState) == 28, "LinkState is sent over the link: raise GameId::FourQueens if it changes");
static_assert(sizeof(LinkState) <= linkplay::kMaxPayloadBytes, "the state fits one packet");

// A game between two Stickies: white always moves first.
inline void startNearby(Game& game) { start(game, kWhite); }

// The state to send after the game's newest move.
inline LinkState toLink(const Game& game) {
  LinkState state;
  Board board;
  replay(game, board);
  state.plies = game.plies;
  if (game.plies > 0) {
    state.from = game.moves[game.plies - 1].from;
    state.to = game.moves[game.plies - 1].to;
  }
  std::memcpy(state.cell, board.cell, kCells);
  return state;
}

// Plays the other player's move into `game` if `incoming` is exactly one move of
// theirs on: the next move number, a legal move for `theirs` while the game runs, and
// the board it says that move leaves. Anything else is refused, leaving `game` alone,
// so a damaged or foreign packet can't put an impossible board on screen.
inline bool takeTheirMove(Game& game, const LinkState& incoming, uint8_t theirs) {
  if (incoming.plies != game.plies + 1) return false;
  Board board;
  Outcome result = Outcome::Running;
  if (!replay(game, board, &result) || result != Outcome::Running || board.turn != theirs) return false;
  const Move move{incoming.from, incoming.to};
  if (!isLegal(board, move)) return false;
  apply(board, move);
  if (std::memcmp(board.cell, incoming.cell, kCells) != 0) return false;
  return play(game, move);
}

// Your colour in a game between two Stickies. The first game takes it from the coin
// toss. The link doesn't reset the turn for another game: whoever didn't make the last
// move goes first, as white. A finished board's turn is that player's.
inline uint8_t nextColour(const Game& previous, uint8_t previousColour, bool goesFirst) {
  Board board;
  Outcome result = Outcome::Running;
  if (!replay(previous, board, &result) || result == Outcome::Running) return goesFirst ? kWhite : kBlack;
  return board.turn == previousColour ? kWhite : kBlack;
}

}  // namespace fourqueens
