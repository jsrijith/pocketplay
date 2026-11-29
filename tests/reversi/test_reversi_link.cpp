// Reversi played between two Stickies over FakeLink (tests/link/), as the game plays
// it nearby: a turn's moves are held until SUBMIT, then sent together, and moves that
// arrive are kept only if they're a turn of theirs added to ours. Each side's moves
// come from the computer player. Both devices must end on the same board, once each.
#include <cstdio>
#include <cstring>

#include "FakeLink.h"
#include "core/link/match.h"
#include "reversi_link.h"

namespace {

using namespace linkplay;
using namespace linktest;
namespace rv = reversi;

int checks = 0;
int failed = 0;

void check(bool ok, const char* what, int line) {
  checks++;
  if (ok) return;
  failed++;
  printf("FAIL  line %d: %s\n", line, what);
}
#define CHECK(expr) check((expr), #expr, __LINE__)

struct Device final : MatchHost {
  Device(Medium& medium, uint8_t last, uint32_t seed, int side, int level)
      : link(medium, addressOf(last)), play(&link), match(play, *this), side(side), level(level) {
    rng.state = seed;
    rv::waitForFirstMove(game);
  }

  void onMatchStart(bool goesFirst) override {
    colour = rv::nextColour(game, colour, goesFirst);
    if (colour == rv::Black) {
      rv::startNearby(game, side);
    } else {
      rv::waitForFirstMove(game);
    }
    sent = 0;
    lastSent = 0;
    starts++;
  }
  bool takeOpponentState() override {
    rv::LinkState incoming;
    if (!play.takeOpponent(incoming)) return false;
    rv::Match next;
    if (!rv::isNextMove(game, incoming, colour, next)) {
      refused++;
      return false;
    }
    game = next;
    sent = game.count;
    lastSent = game.count;
    return true;
  }
  bool matchGameOver() const override { return rv::sideKnown(game) && rv::finished(game) && game.count == sent; }
  void onMatchEnded() override { ended++; }
  void onLinkEnded() override {}

  // One tap, as the game takes it: a stone while the turn lasts, then SUBMIT. Now and
  // then a stone is taken back and placed again, as a player changing their mind would.
  void act() {
    if (!match.yourTurn()) return;
    if (rv::canSubmit(game, sent, colour)) {
      if (rng.below(5) == 0 && rv::undoPending(game, sent)) {
        undos++;
        return;
      }
      if (play.play(rv::toLink(game))) {
        if (game.count - lastSent > 1) multiMoveTurns++;
        sent = game.count;
        lastSent = game.count;
      }
      return;
    }
    if (!rv::canPlace(game, colour)) return;
    const int at = rv::choose(game.board, level, rng);
    CHECK(at >= 0 && rv::record(game, at) != rv::Played::No);
  }

  FakeTransport link;
  Play<rv::LinkState> play;
  Match match;
  rv::Rng rng;
  int side;
  int level;
  rv::Match game;
  uint8_t colour = rv::Black;
  int sent = 0;
  int lastSent = 0;
  int starts = 0;
  int ended = 0;
  int refused = 0;
  int undos = 0;
  int multiMoveTurns = 0;
};

bool sameGame(const rv::Match& a, const rv::Match& b) {
  return a.side == b.side && a.count == b.count && memcmp(a.moves, b.moves, sizeof(a.moves)) == 0 &&
         memcmp(a.board.cell, b.board.cell, sizeof(a.board.cell)) == 0;
}

bool bothOver(const Device& a, const Device& b) { return a.matchGameOver() && b.matchGameOver(); }

void run(Medium& medium, Device& a, Device& b, int passes) {
  for (int pass = 0; pass < passes; pass++) {
    medium.nowMs += 15;
    a.match.update(medium.nowMs);
    b.match.update(medium.nowMs);
    if (pass % 4 == 0) {
      a.act();
      b.act();
    }
    medium.collect();
  }
}

int playMatch(int loss, int duplicate, int jitter, uint32_t seed, int sideA, int sideB) {
  Medium medium;
  medium.lossPercent = loss;
  medium.duplicatePercent = duplicate;
  medium.maxJitterMs = jitter;
  medium.random = seed;
  Device a(medium, 1, seed * 7 + 1, sideA, 1);
  Device b(medium, 2, seed * 13 + 5, sideB, 0);
  CHECK(a.match.enter(GameId::Reversi, "A") && b.match.enter(GameId::Reversi, "B"));

  for (int pass = 0; pass < 80000 && !bothOver(a, b); pass++) run(medium, a, b, 1);
  run(medium, a, b, 400);

  CHECK(a.starts == 1 && b.starts == 1);
  CHECK(a.colour != b.colour);
  CHECK(bothOver(a, b));
  CHECK(sameGame(a.game, b.game));
  const Device& black = a.colour == rv::Black ? a : b;
  CHECK(a.game.side == black.side);  // black's board size
  CHECK(a.ended == 1 && b.ended == 1);
  CHECK(a.refused == 0 && b.refused == 0);
  return a.multiMoveTurns + b.multiMoveTurns;
}

// Another game: whoever didn't move last goes first, as black, on their board.
void rematches() {
  Medium medium;
  medium.random = 42;
  Device a(medium, 1, 11, 6, 1);
  Device b(medium, 2, 23, 8, 0);
  CHECK(a.match.enter(GameId::Reversi, "A") && b.match.enter(GameId::Reversi, "B"));
  for (int game = 0; game < 3; game++) {
    for (int pass = 0; pass < 80000 && !bothOver(a, b); pass++) run(medium, a, b, 1);
    run(medium, a, b, 400);
    CHECK(bothOver(a, b) && sameGame(a.game, b.game));
    CHECK(a.ended == game + 1 && b.ended == game + 1);
    const uint8_t lastMover = a.game.board.turn;
    Device& lastDevice = a.colour == lastMover ? a : b;
    Device& other = a.colour == lastMover ? b : a;

    a.match.proposeRematch();
    run(medium, a, b, 100);
    b.match.proposeRematch();
    run(medium, a, b, 2);
    CHECK(a.starts == game + 2 && b.starts == game + 2);
    CHECK(other.colour == rv::Black && lastDevice.colour == rv::White);
    CHECK(other.game.side == other.side && !rv::sideKnown(lastDevice.game));
  }
  CHECK(a.undos + b.undos > 0);
}

// What arrives is checked against our own game before it's kept.
void refusals() {
  rv::Match ours;
  rv::startNearby(ours, 6);
  int first = -1;
  for (int i = 0; i < 36 && first < 0; ++i) {
    if (rv::legal(ours.board, i, rv::Black)) first = i;
  }
  rv::record(ours, first);  // black's move, sent
  const rv::LinkState sentByUs = rv::toLink(ours);
  rv::Match two = ours;
  int reply = -1;
  for (int i = 0; i < 36 && reply < 0; ++i) {
    if (rv::legal(two.board, i, rv::White)) reply = i;
  }
  rv::record(two, reply);
  const rv::LinkState good = rv::toLink(two);
  rv::Match out;
  CHECK(rv::isNextMove(ours, good, rv::Black, out) && out.count == 2 && out.board.turn == rv::Black);

  rv::LinkState bad = good;
  bad.moves[0] = static_cast<uint8_t>(reply);
  CHECK(!rv::isNextMove(ours, bad, rv::Black, out));  // an earlier move changed
  CHECK(!rv::isNextMove(ours, sentByUs, rv::Black, out));  // nothing new
  bad = good;
  bad.side = 8;
  CHECK(!rv::isNextMove(ours, bad, rv::Black, out));  // another board
  bad = good;
  bad.moves[1] = 0;  // a corner, never allowed this early
  CHECK(!rv::isNextMove(ours, bad, rv::Black, out));
  bad = good;
  bad.count = 200;
  CHECK(!rv::isNextMove(ours, bad, rv::Black, out));
  CHECK(!rv::isNextMove(ours, good, rv::White, out));  // the new move is ours, not theirs

  rv::Match waiting;
  rv::waitForFirstMove(waiting);
  CHECK(!rv::sideKnown(waiting));
  CHECK(rv::isNextMove(waiting, sentByUs, rv::White, out) && out.side == 6 && out.board.turn == rv::White);
}

// Held moves: nothing goes before SUBMIT, and UNDO never reaches what was sent.
void pending() {
  rv::Match m;
  rv::startNearby(m, 8);
  CHECK(rv::canPlace(m, rv::Black) && !rv::canSubmit(m, 0, rv::Black) && !rv::canUndoPending(m, 0));
  CHECK(rv::record(m, 2 * 8 + 3) == rv::Played::Yes);
  CHECK(rv::canSubmit(m, 0, rv::Black) && !rv::canPlace(m, rv::Black));
  CHECK(rv::undoPending(m, 0) && m.count == 0 && m.board.count(rv::Black) == 2 && rv::canPlace(m, rv::Black));
  CHECK(!rv::undoPending(m, 0));

  // White has to pass: black moves again before the turn is done.
  rv::Match p;
  p.opponent = rv::kTwoPlayers;
  p.side = 8;
  rv::start(p.board, 8);
  for (int i = 0; i < 64; ++i) p.board.cell[i] = rv::Empty;
  p.board.cell[0] = rv::Black;
  p.board.cell[1] = rv::White;
  p.board.cell[8] = rv::White;
  p.board.cell[16] = rv::White;
  p.board.turn = rv::Black;
  CHECK(rv::play(p.board, 2) == rv::Played::YesAndOtherPasses && p.board.turn == rv::Black);
  CHECK(rv::canPlace(p, rv::Black));  // count 0, so canSubmit's "moves since" is what stops it
}

void colours() {
  rv::Match none;
  rv::waitForFirstMove(none);
  CHECK(rv::nextColour(none, rv::Black, true) == rv::Black && rv::nextColour(none, rv::White, false) == rv::White);
  rv::Match unfinished;
  rv::startNearby(unfinished, 6);
  CHECK(rv::nextColour(unfinished, rv::White, true) == rv::Black);
}

}  // namespace

int main() {
  int multi = 0;
  for (uint32_t seed = 1; seed <= 3; seed++) multi += playMatch(0, 0, 0, seed, seed % 2 ? 6 : 8, 8);
  for (uint32_t seed = 4; seed <= 7; seed++) multi += playMatch(25, 15, 50, seed, 6, seed % 2 ? 6 : 8);
  // Passes are rare, so across all the matches at least one turn of two moves.
  printf("reversi nearby: %d turns of more than one move\n", multi);
  CHECK(multi > 0);
  rematches();
  refusals();
  pending();
  colours();
  printf("reversi nearby: %d checks, %d failed\n", checks, failed);
  return failed == 0 ? 0 : 1;
}
