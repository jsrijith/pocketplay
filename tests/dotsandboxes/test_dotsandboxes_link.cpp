// Dots and Boxes played between two Stickies over FakeLink (tests/link/), as the game
// plays it nearby: a turn's lines are held until SUBMIT, then sent together, and lines
// that arrive are kept only if they're a turn of theirs added to ours. Each side's lines
// come from the computer player. Both devices must end on the same board, once each.
#include <cstdio>
#include <cstring>

#include "FakeLink.h"
#include "core/link/match.h"
#include "dotsandboxes_link.h"

namespace {

using namespace linkplay;
using namespace linktest;
namespace bx = boxes;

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
    bx::waitForFirstLine(game);
  }

  void onMatchStart(bool goesFirst) override {
    seat = bx::nextSeat(game, seat, goesFirst);
    if (seat == 1) {
      bx::startNearby(game, side);
    } else {
      bx::waitForFirstLine(game);
    }
    sent = 0;
    starts++;
  }
  bool takeOpponentState() override {
    bx::LinkState incoming;
    if (!play.takeOpponent(incoming)) return false;
    bx::Match next;
    if (!bx::isNextMove(game, incoming, seat, next)) {
      refused++;
      return false;
    }
    game = next;
    sent = game.count;
    return true;
  }
  bool matchGameOver() const override { return bx::sideKnown(game) && bx::finished(game) && game.count == sent; }
  void onMatchEnded() override { ended++; }
  void onLinkEnded() override {}

  // One tap, as the game takes it: a line while the turn lasts, then SUBMIT. Now and
  // then a line is undone and drawn again, as a player changing their mind would.
  void act() {
    if (!match.yourTurn()) return;
    if (bx::canSubmit(game, sent, seat)) {
      if (rng.below(5) == 0 && bx::undoPending(game, sent)) {
        undos++;
        return;
      }
      if (play.play(bx::toLink(game))) {
        sent = game.count;
        submits++;
        if (game.count - lastSent > 1) multiLineTurns++;
        lastSent = game.count;
      }
      return;
    }
    if (!bx::canDraw(game, seat)) return;
    const int line = bx::choose(game.board, level, rng);
    CHECK(line >= 0 && bx::record(game, line) >= 0);
  }

  FakeTransport link;
  Play<bx::LinkState> play;
  Match match;
  bx::Rng rng;
  int side;
  int level;
  bx::Match game;
  uint8_t seat = 1;
  int sent = 0;
  int lastSent = 0;
  int starts = 0;
  int ended = 0;
  int refused = 0;
  int submits = 0;
  int undos = 0;
  int multiLineTurns = 0;
};

bool sameGame(const bx::Match& a, const bx::Match& b) {
  return a.side == b.side && a.count == b.count && memcmp(a.lines, b.lines, sizeof(a.lines)) == 0 &&
         a.board.score[1] == b.board.score[1] && a.board.score[2] == b.board.score[2];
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

void playMatch(int loss, int duplicate, int jitter, uint32_t seed, int sideA, int sideB) {
  Medium medium;
  medium.lossPercent = loss;
  medium.duplicatePercent = duplicate;
  medium.maxJitterMs = jitter;
  medium.random = seed;
  Device a(medium, 1, seed * 7 + 1, sideA, 2);
  Device b(medium, 2, seed * 13 + 5, sideB, 0);
  CHECK(a.match.enter(GameId::DotsAndBoxes, "A") && b.match.enter(GameId::DotsAndBoxes, "B"));

  for (int pass = 0; pass < 60000 && !bothOver(a, b); pass++) run(medium, a, b, 1);
  run(medium, a, b, 400);

  CHECK(a.starts == 1 && b.starts == 1);
  CHECK(a.seat != b.seat);
  CHECK(bothOver(a, b));
  CHECK(sameGame(a.game, b.game));
  // The board size is the first player's.
  const Device& first = a.seat == 1 ? a : b;
  CHECK(a.game.side == first.side);
  CHECK(a.game.board.score[1] + a.game.board.score[2] == a.game.side * a.game.side);
  CHECK(a.ended == 1 && b.ended == 1);
  CHECK(a.refused == 0 && b.refused == 0);
  CHECK(a.multiLineTurns + b.multiLineTurns > 0);  // squares kept a turn going, sent as one
}

// Another game: the player who didn't draw the last line goes first, on their board.
void rematches() {
  Medium medium;
  medium.random = 42;
  Device a(medium, 1, 11, 3, 2);
  Device b(medium, 2, 23, 5, 1);
  CHECK(a.match.enter(GameId::DotsAndBoxes, "A") && b.match.enter(GameId::DotsAndBoxes, "B"));
  for (int game = 0; game < 4; game++) {
    for (int pass = 0; pass < 60000 && !bothOver(a, b); pass++) run(medium, a, b, 1);
    run(medium, a, b, 400);
    CHECK(bothOver(a, b) && sameGame(a.game, b.game));
    CHECK(a.ended == game + 1 && b.ended == game + 1);
    const uint8_t lastDrawer = a.game.board.turn;  // the seat that drew the last line
    Device& lastDevice = a.seat == lastDrawer ? a : b;
    Device& other = a.seat == lastDrawer ? b : a;

    a.match.proposeRematch();
    run(medium, a, b, 100);
    b.match.proposeRematch();
    run(medium, a, b, 2);
    CHECK(a.starts == game + 2 && b.starts == game + 2);
    CHECK(other.seat == 1 && lastDevice.seat == 2);
    CHECK(other.match.yourTurn() || !lastDevice.match.yourTurn());
    CHECK(other.game.side == other.side && !bx::sideKnown(lastDevice.game));
  }
  CHECK(a.undos + b.undos > 0);
}

// What arrives is checked against our own game before it's kept.
void refusals() {
  bx::Match ours;
  bx::startNearby(ours, 3);
  bx::record(ours, ours.board.top(0));  // seat 1's line, sent
  bx::LinkState theirs = bx::toLink(ours);
  bx::Match two = ours;
  bx::record(two, two.board.top(1));  // seat 2 answers
  bx::LinkState good = bx::toLink(two);
  bx::Match out;
  CHECK(bx::isNextMove(ours, good, 1, out) && out.count == 2 && out.board.turn == 1);

  bx::LinkState bad = good;
  bad.lines[0] = static_cast<uint8_t>(ours.board.bottom(0));
  CHECK(!bx::isNextMove(ours, bad, 1, out));  // an earlier line changed
  CHECK(!bx::isNextMove(ours, theirs, 1, out));  // nothing new
  bad = good;
  bad.side = 4;
  CHECK(!bx::isNextMove(ours, bad, 1, out));  // another board
  bad = good;
  bad.lines[1] = bad.lines[0];
  CHECK(!bx::isNextMove(ours, bad, 1, out));  // a line drawn twice
  bad = good;
  bad.count = 200;
  CHECK(!bx::isNextMove(ours, bad, 1, out));  // a count past the board
  CHECK(!bx::isNextMove(ours, good, 2, out));  // the new line is ours, not theirs

  // Seat 2 learns the board from the first line.
  bx::Match waiting;
  bx::waitForFirstLine(waiting);
  CHECK(!bx::sideKnown(waiting));
  CHECK(bx::isNextMove(waiting, theirs, 2, out) && out.side == 3 && out.board.turn == 2);
}

// Held lines: nothing goes before SUBMIT, a square obliges another line, and UNDO
// never reaches what was sent.
void pending() {
  bx::Match m;
  bx::startNearby(m, 3);
  const bx::Board& b = m.board;
  CHECK(bx::canDraw(m, 1) && !bx::canSubmit(m, 0, 1) && !bx::canUndoPending(m, 0));
  bx::record(m, b.top(0));
  CHECK(bx::canSubmit(m, 0, 1) && !bx::canDraw(m, 1));  // a line that closed nothing ends the turn
  CHECK(bx::undoPending(m, 0) && m.count == 0 && bx::canDraw(m, 1));

  // Three sides by seat 1, sent one at a time between seat 2's lines elsewhere.
  bx::Match g;
  bx::startNearby(g, 3);
  const int lines[] = {g.board.top(0), g.board.bottom(8), g.board.left(0), g.board.right(8), g.board.bottom(0)};
  for (const int line : lines) bx::record(g, line);
  CHECK(g.board.turn == 2);
  bx::record(g, g.board.top(4));  // seat 2
  const int sent = g.count;
  CHECK(g.board.turn == 1);
  CHECK(bx::record(g, g.board.right(0)) == 1);  // seat 1 closes square 0
  CHECK(!bx::canSubmit(g, sent, 1) && bx::canDraw(g, 1));  // and must draw again
  bx::record(g, g.board.right(4));
  CHECK(bx::canSubmit(g, sent, 1));
  CHECK(bx::undoPending(g, sent) && bx::undoPending(g, sent));
  CHECK(g.count == sent && g.board.score[1] == 0 && !bx::undoPending(g, sent));  // the square is back, and no further
}

// nextSeat: the coin toss first, then whoever didn't draw the last line.
void seats() {
  bx::Match none;
  bx::waitForFirstLine(none);
  CHECK(bx::nextSeat(none, 1, true) == 1 && bx::nextSeat(none, 2, false) == 2);
  bx::Match unfinished;
  bx::startNearby(unfinished, 3);
  CHECK(bx::nextSeat(unfinished, 2, true) == 1);
}

}  // namespace

int main() {
  for (uint32_t seed = 1; seed <= 4; seed++) playMatch(0, 0, 0, seed, 3 + seed % 4, 4);
  for (uint32_t seed = 5; seed <= 9; seed++) playMatch(25, 15, 50, seed, 3 + seed % 4, 6);
  rematches();
  refusals();
  pending();
  seats();
  printf("dotsandboxes nearby: %d checks, %d failed\n", checks, failed);
  return failed == 0 ? 0 : 1;
}
