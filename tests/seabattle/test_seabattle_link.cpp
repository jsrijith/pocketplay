// Sea Battle played between two devices over FakeLink (tests/link/), as the game plays
// it nearby: each side sets its fleet down on its turn, then the whole game is sent
// after each shot, and a state that arrives is kept only if it's one move of theirs
// on. Both sides fire with the gunner. Both devices must end on the same game, once
// each.
#include <cstdio>
#include <cstring>

#include "FakeLink.h"
#include "core/link/match.h"
#include "seabattle_link.h"

namespace {

using namespace linkplay;
using namespace linktest;

static_assert(sizeof(bship::Game) == 50, "the state CrossPlay sends for GameId::Battleship");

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
  Device(Medium& medium, uint8_t last, uint32_t seed) : link(medium, addressOf(last)), play(&link), match(play, *this), seed(seed) {
    bship::reset(game);
  }

  void onMatchStart(bool goesFirst) override {
    side = bship::nextSide(game, side, goesFirst);
    bship::reset(game);
    bship::randomFleet(fleet, seed);
    starts++;
  }
  bool takeOpponentState() override {
    bship::Game incoming;
    if (!play.takeOpponent(incoming)) return false;
    if (!bship::isNextMove(game, incoming, side ^ 1)) {
      refused++;
      return false;
    }
    game = incoming;
    return true;
  }
  bool matchGameOver() const override { return bship::over(game); }
  void onMatchEnded() override { ended++; }
  void onLinkEnded() override {}

  // A move, as the game makes it: the fleet once it's this side's turn to set it
  // down, then shots. Only kept if the link takes it.
  void act() {
    if (!match.yourTurn() || bship::over(game) || (game.turn & 1) != side) return;
    bship::Game after = game;
    if (game.side[side].placed == 0) {
      if (!bship::place(after, side, fleet)) return;
    } else if (!bship::fire(after, bship::chooseShot(game.side[side ^ 1], seed))) {
      return;
    }
    if (play.play(after)) game = after;
  }

  FakeTransport link;
  Play<bship::Game> play;
  Match match;
  uint32_t seed;
  bship::Game game;
  bship::Fleet fleet;
  int side = 0;
  int starts = 0;
  int ended = 0;
  int refused = 0;
};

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
  for (int pass = 0; pass < 200000 && !(bship::over(a.game) && bship::over(b.game)); pass++) run(medium, a, b, 1);
  run(medium, a, b, 400);
}

void playMatch(int loss, int duplicate, int jitter, uint32_t seed) {
  Medium medium;
  medium.lossPercent = loss;
  medium.duplicatePercent = duplicate;
  medium.maxJitterMs = jitter;
  medium.random = seed;
  Device a(medium, 1, seed * 7 + 1);
  Device b(medium, 2, seed * 13 + 5);
  CHECK(a.match.enter(GameId::Battleship, "A") && b.match.enter(GameId::Battleship, "B"));
  playToTheEnd(medium, a, b);

  CHECK(a.starts == 1 && b.starts == 1);
  CHECK(a.side != b.side);
  CHECK(bship::over(a.game) && bship::over(b.game));
  CHECK(bship::sameGame(a.game, b.game));
  CHECK(a.ended == 1 && b.ended == 1);
  // Each fleet is what its own device chose.
  CHECK(memcmp(&a.game.side[a.side].fleet, &a.fleet, sizeof(a.fleet)) == 0);
  CHECK(memcmp(&a.game.side[b.side].fleet, &b.fleet, sizeof(b.fleet)) == 0);
  CHECK(a.refused == 0 && b.refused == 0);
}

// A state that isn't one legal move on is refused.
void aForeignStateIsRefused() {
  uint32_t seed = 3;
  bship::Game before;
  bship::Fleet fleet;
  bship::randomFleet(fleet, seed);
  bship::Game placed = before;
  CHECK(bship::place(placed, 0, fleet));
  CHECK(bship::isNextMove(before, placed, 0));
  CHECK(!bship::isNextMove(before, placed, 1));  // not their turn
  CHECK(!bship::isNextMove(before, before, 0));  // nothing done
  bship::Game crooked = placed;
  crooked.side[0].fleet.ships[0].bow = 99;  // off the board
  CHECK(!bship::isNextMove(before, crooked, 0));
  bship::Game peeked = placed;
  bship::markShot(peeked.side[1], 5);  // a shot snuck in with the fleet
  CHECK(!bship::isNextMove(before, peeked, 0));

  bship::Fleet theirs;
  bship::randomFleet(theirs, seed);
  bship::Game playing = placed;
  CHECK(bship::place(playing, 1, theirs));
  bship::Game shot = playing;
  CHECK(bship::fire(shot, 42));
  CHECK(bship::isNextMove(playing, shot, 0));
  bship::Game twice = shot;
  CHECK(bship::fire(twice, 7));
  CHECK(!bship::isNextMove(playing, twice, 0));  // two shots on
  bship::Game moved = shot;
  moved.side[0].fleet.ships[4].horizontal ^= 1;  // their fleet shifted mid-game
  CHECK(!bship::isNextMove(playing, moved, 0));
}

// After each game the loser, whose turn the winning shot passed to, takes side 0 and
// sets up first, and the link agrees.
void theLoserGoesFirstNext() {
  Medium medium;
  medium.random = 5;
  Device a(medium, 1, 3);
  Device b(medium, 2, 4);
  CHECK(a.match.enter(GameId::Battleship, "A") && b.match.enter(GameId::Battleship, "B"));
  for (int game = 0; game < 3; game++) {
    playToTheEnd(medium, a, b);
    CHECK(bship::sameGame(a.game, b.game));
    const int loserSide = bship::winner(a.game) ^ 1;
    Device& loser = a.side == loserSide ? a : b;
    a.match.proposeRematch();
    run(medium, a, b, 100);
    b.match.proposeRematch();
    run(medium, a, b, 2);
    CHECK(a.starts == game + 2 && b.starts == game + 2);
    CHECK(loser.side == 0 && a.side != b.side);
  }
}

}  // namespace

int main() {
  aForeignStateIsRefused();
  for (uint32_t seed = 1; seed <= 4; seed++) playMatch(0, 0, 0, seed);
  for (uint32_t seed = 1; seed <= 4; seed++) playMatch(25, 15, 50, seed);
  theLoserGoesFirstNext();
  printf("seabattle nearby: %d checks, %d failed\n", checks, failed);
  return failed == 0 ? 0 : 1;
}
