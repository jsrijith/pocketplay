// Checkers played between two devices over FakeLink (tests/link/), as the game plays
// it nearby: the whole board is sent after each move, and a board that arrives is
// kept only if it's one move of theirs on. Each side's moves come from the computer
// player, with some random ones mixed in so games differ. Both devices must end on
// the same board, once each.
#include <cstdio>
#include <cstring>

#include "FakeLink.h"
#include "checkers_brain.h"
#include "checkers_link.h"
#include "core/link/match.h"

namespace {

using namespace linkplay;
using namespace linktest;
namespace ck = checkers;

static_assert(sizeof(ck::Game) == 67, "the state CrossPlay sends for GameId::Checkers");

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
  Device(Medium& medium, uint8_t last, uint32_t seed, int randomPercent)
      : link(medium, addressOf(last)), play(&link), match(play, *this), rng(seed), randomPercent(randomPercent) {
    ck::start(game);
  }

  void onMatchStart(bool goesFirst) override {
    seat = ck::nextSeat(game, seat, goesFirst);
    ck::start(game);
    starts++;
  }
  bool takeOpponentState() override {
    ck::Game incoming{};
    if (!play.takeOpponent(incoming)) return false;
    if (!ck::isNextMove(game, incoming, ck::otherSeat(seat))) {
      refused++;
      return false;
    }
    game = incoming;
    return true;
  }
  bool matchGameOver() const override { return ck::over(game); }
  void onMatchEnded() override { ended++; }
  void onLinkEnded() override {}

  uint32_t next() {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
  }

  // A move on the board, as the game makes it: only on your turn, and only kept if
  // the link takes it.
  void act() {
    if (!match.yourTurn() || ck::over(game) || game.turn != seat) return;
    ck::Move move{};
    if (static_cast<int>(next() % 100) < randomPercent) {
      ck::Move list[ck::kMaxMoves];
      const int count = ck::moves(game, list);
      if (count == 0) return;
      move = list[next() % count];
    } else if (!ck::chooseMove(game, move)) {
      return;
    }
    ck::Game after = game;
    if (!ck::play(after, move)) return;
    if (play.play(after)) game = after;
  }

  FakeTransport link;
  Play<ck::Game> play;
  Match match;
  uint32_t rng;
  int randomPercent;
  ck::Game game{};
  uint8_t seat = ck::kLight;
  int starts = 0;
  int ended = 0;
  int refused = 0;
};

bool sameGame(const ck::Game& a, const ck::Game& b) { return memcmp(&a, &b, sizeof(a)) == 0; }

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

void playToTheEnd(Medium& medium, Device& a, Device& b) {
  for (int pass = 0; pass < 200000 && !(ck::over(a.game) && ck::over(b.game)); pass++) run(medium, a, b, 1);
  // A little longer, for the last acknowledgement and the endgame.
  run(medium, a, b, 400);
}

void playMatch(int loss, int duplicate, int jitter, uint32_t seed) {
  Medium medium;
  medium.lossPercent = loss;
  medium.duplicatePercent = duplicate;
  medium.maxJitterMs = jitter;
  medium.random = seed;
  Device a(medium, 1, seed * 7 + 1, 30);
  Device b(medium, 2, seed * 13 + 5, 60);
  CHECK(a.match.enter(GameId::Checkers, "A") && b.match.enter(GameId::Checkers, "B"));
  playToTheEnd(medium, a, b);

  CHECK(a.starts == 1 && b.starts == 1);
  CHECK(a.seat != b.seat);
  CHECK(ck::over(a.game) && ck::over(b.game));
  CHECK(sameGame(a.game, b.game));
  CHECK(a.ended == 1 && b.ended == 1);
  // Over a link that duplicates and reorders, the protocol still hands each board
  // over once, so nothing honest is ever refused.
  CHECK(a.refused == 0 && b.refused == 0);
}

// A board that isn't one legal move on is refused, and leaves the game alone.
void aForeignBoardIsRefused() {
  ck::Game before{};
  ck::start(before);
  ck::Move list[ck::kMaxMoves];
  CHECK(ck::moves(before, list) > 0);
  ck::Game after = before;
  CHECK(ck::play(after, list[0]));
  CHECK(ck::isNextMove(before, after, ck::kLight));
  CHECK(!ck::isNextMove(before, after, ck::kDarkSeat));  // not their turn
  CHECK(!ck::isNextMove(before, before, ck::kLight));    // no move made
  ck::Game twice = after;
  ck::Move replies[ck::kMaxMoves];
  CHECK(ck::moves(twice, replies) > 0 && ck::play(twice, replies[0]));
  CHECK(!ck::isNextMove(before, twice, ck::kLight));  // two moves on
  ck::Game extra = after;
  extra.cell[ck::indexOf(0, 3)] = ck::kPiece | ck::kKing;
  CHECK(!ck::isNextMove(before, extra, ck::kLight));  // a king from nowhere
  ck::Game reset = after;
  reset.idlePlies = 5;
  CHECK(!ck::isNextMove(before, reset, ck::kLight));  // the draw counter moved
}

// After each game, whoever didn't move last plays light and opens the next, and the
// link agrees it's their turn.
void whoeverDidntMoveLastOpensTheNext() {
  Medium medium;
  medium.random = 5;
  Device a(medium, 1, 3, 0);
  Device b(medium, 2, 4, 70);
  CHECK(a.match.enter(GameId::Checkers, "A") && b.match.enter(GameId::Checkers, "B"));
  int decided = 0;
  for (int game = 0; game < 4; game++) {
    playToTheEnd(medium, a, b);
    CHECK(sameGame(a.game, b.game));
    CHECK(a.ended == game + 1 && b.ended == game + 1);
    if (ck::outcome(a.game) != ck::Outcome::Draw) decided++;
    Device& opener = a.game.turn == a.seat ? a : b;

    a.match.proposeRematch();
    run(medium, a, b, 100);
    b.match.proposeRematch();
    run(medium, a, b, 2);
    CHECK(a.starts == game + 2 && b.starts == game + 2);
    CHECK(opener.seat == ck::kLight);
    CHECK(a.seat != b.seat);
    run(medium, a, b, 20);
    CHECK(opener.match.yourTurn() || opener.game.turn != opener.seat);  // it may already have moved
  }
  CHECK(decided > 0);
}

}  // namespace

int main() {
  aForeignBoardIsRefused();
  for (uint32_t seed = 1; seed <= 4; seed++) playMatch(0, 0, 0, seed);
  for (uint32_t seed = 1; seed <= 4; seed++) playMatch(25, 15, 50, seed);
  whoeverDidntMoveLastOpensTheNext();
  printf("checkers nearby: %d checks, %d failed\n", checks, failed);
  return failed == 0 ? 0 : 1;
}
