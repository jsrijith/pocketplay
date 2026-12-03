#pragma once

// Farkle between two devices: whether a state from the other device is one whole turn of theirs
// on from ours, and which seat this device takes in another match. Standard library only, so it's
// tested on the PC.
//
// Nearby, a turn's rolls and choices stay on the device of the player taking it, and the whole
// state goes to the other device only when the turn ends: banked, lost to a Farkle, or the last
// one of the game. Each side rolls only its own dice, so only one device's random numbers count
// for any turn.

#include <cstdint>

#include "farkle_flow.h"

namespace farkle {

// Whose move it is: the player who starts the next turn, or the one taking this one. kNobody
// once the game is over.
inline int actor(const State& s) {
  if (phaseOf(s) == Phase::Over) return kNobody;
  return turnCanStart(s) ? nextPlayer(s) : s.turn;
}

// Whether `after` is `before` with one whole turn by `mover` added. The dice can't be checked,
// as in every dice game, but everything they led to can: the other player's score is untouched,
// a bank adds exactly the turn's points and gets on the board only with 500 or more, a Farkle
// adds nothing, and the race to 10,000 ends where the rules end it. A state that isn't is from
// a damaged or foreign packet, and isn't put on screen.
inline bool isNextTurn(const State& before, const State& after, int mover) {
  if (mover < 0 || mover >= kPlayers) return false;
  if (!valid(before) || !turnCanStart(before) || nextPlayer(before) != mover) return false;
  if (!valid(after) || after.turn != mover || after.selected != 0 || after.turnPoints != 0) return false;
  const Phase phase = phaseOf(after);
  if (phase != Phase::Banked && phase != Phase::Farkled && phase != Phase::Over) return false;

  const int other = 1 - mover;
  if (after.score[other] != before.score[other] || after.onBoard[other] != before.onBoard[other]) return false;

  // A bank always adds points, so a score that didn't move is a Farkle.
  const bool banked = after.score[mover] != before.score[mover];
  if (banked) {
    if (phase == Phase::Farkled || after.lastTurn == 0 || !after.onBoard[mover]) return false;
    if (!before.onBoard[mover] && after.lastTurn < kEntry) return false;
    int expected = before.score[mover] + after.lastTurn;
    if (expected > kMaxScore) expected = kMaxScore;
    if (after.score[mover] != expected) return false;
  } else {
    if (phase == Phase::Banked || after.onBoard[mover] != before.onBoard[mover]) return false;
  }

  // The race: whoever first ends a turn on 10,000 or more gives the other one last turn, and the
  // game is over when that turn ends.
  if (before.finalTurnBy == kNobody) {
    if (phase == Phase::Over) return false;
    const uint8_t reached = after.score[mover] >= kTarget ? static_cast<uint8_t>(mover) : kNobody;
    return after.finalTurnBy == reached;
  }
  if (phase != Phase::Over || after.finalTurnBy != before.finalTurnBy) return false;
  const uint8_t winner = after.score[0] > after.score[1] ? 0 : after.score[1] > after.score[0] ? 1 : kDraw;
  return after.winner == winner;
}

// Whether the turn that ended `after` was banked: a bank always adds points.
inline bool turnBanked(const State& before, const State& after) {
  return after.score[after.turn] != before.score[after.turn];
}

// This device's seat in a match between two devices. Seat 0 rolls first. The first match takes
// it from the coin toss. The link doesn't reset the turn for another match: whoever didn't send
// the last turn goes next, and a finished game is left on the turn of whoever took the last one.
inline int nextSeat(const State& previous, int previousSeat, bool goesFirst) {
  if (phaseOf(previous) != Phase::Over) return goesFirst ? 0 : 1;
  return previous.turn == previousSeat ? 1 : 0;
}

}  // namespace farkle
