// Knucklebones played between two devices over FakeLink (tests/link/), as the game
// plays it nearby: the whole match is sent after each placement, and a state that
// arrives is kept only if it's one placement of theirs on. Each side's placements
// come from the computer player, with some random ones mixed in so matches differ.
// Both devices must end on the same state, once each.
#include <cstdio>
#include <cstring>

#include "FakeLink.h"
#include "core/link/match.h"
#include "core/link/protocol.h"
#include "knucklebones_brain.h"
#include "knucklebones_link.h"

namespace {

using namespace linkplay;
using namespace linktest;
namespace kb = knucklebones;

static_assert(sizeof(kb::Game) == 24, "the state CrossPlay sends for GameId::Knucklebones");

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
      : link(medium, addressOf(last)), play(&link), match(play, *this), rng(seed), randomPercent(randomPercent) {}

  void onMatchStart(bool goesFirst) override {
    seat = kb::nextSeat(game, seat, goesFirst);
    game = kb::Game{};
    if (seat == 0) kb::start(game, next());
    starts++;
  }
  bool takeOpponentState() override {
    if (kb::over(game)) return false;
    kb::Game incoming{};
    if (!play.takeOpponent(incoming)) return false;
    if (!kb::isNextMove(game, incoming, 1 - seat)) {
      refused++;
      return false;
    }
    game = incoming;
    return true;
  }
  bool matchGameOver() const override { return kb::over(game); }
  void onMatchEnded() override { ended++; }
  void onLinkEnded() override {}

  uint32_t next() { return kb::nextRandom(rng); }

  // A placement on the board, as the game makes it: only on your turn, and only kept
  // if the link takes it.
  void act() {
    if (!match.yourTurn() || kb::over(game) || game.turn != seat) return;
    const int column = static_cast<int>(next() % 100) < randomPercent ? static_cast<int>(next() % kb::kColumns) : kb::chooseColumn(game);
    kb::Game after = game;
    if (!kb::place(after, column)) return;
    if (play.play(after)) game = after;
  }

  FakeTransport link;
  Play<kb::Game> play;
  Match match;
  uint32_t rng;
  int randomPercent;
  kb::Game game{};
  int seat = 0;
  int starts = 0;
  int ended = 0;
  int refused = 0;
};

// Drops every PLAY AGAIN note on its way from `from`.
void dropNotes(Medium& medium, const Address& from) {
  for (auto& packet : medium.queue) {
    PacketView view;
    if (packet.from == from && decode(packet.data, packet.length, view) && view.type == PacketType::Say) packet.taken = true;
  }
}

void run(Medium& medium, Device& a, Device& b, int passes, const Device* notesLostFrom = nullptr) {
  for (int pass = 0; pass < passes; pass++) {
    medium.nowMs += 15;
    if (notesLostFrom != nullptr) dropNotes(medium, notesLostFrom->link.localAddress());
    a.match.update(medium.nowMs);
    if (notesLostFrom != nullptr) dropNotes(medium, notesLostFrom->link.localAddress());
    b.match.update(medium.nowMs);
    if (pass % 4 == 0) {
      a.act();
      b.act();
    }
    medium.collect();
  }
}

void playToTheEnd(Medium& medium, Device& a, Device& b) {
  for (int pass = 0; pass < 200000 && !(kb::over(a.game) && kb::over(b.game)); pass++) run(medium, a, b, 1);
  // A little longer, for the last acknowledgement and the endgame.
  run(medium, a, b, 500);
}

void playMatch(int loss, int duplicate, int jitter, uint32_t seed) {
  Medium medium;
  medium.lossPercent = loss;
  medium.duplicatePercent = duplicate;
  medium.maxJitterMs = jitter;
  medium.random = seed;
  Device a(medium, 1, seed * 7 + 1, 30);
  Device b(medium, 2, seed * 13 + 5, 60);
  CHECK(a.match.enter(GameId::Knucklebones, "A") && b.match.enter(GameId::Knucklebones, "B"));
  playToTheEnd(medium, a, b);

  CHECK(a.starts == 1 && b.starts == 1);
  CHECK(a.seat != b.seat);
  CHECK(kb::over(a.game) && kb::over(b.game));
  CHECK(kb::sameGame(a.game, b.game));
  CHECK(a.ended == 1 && b.ended == 1);
  // Over a link that duplicates and reorders, the protocol still hands each state
  // over once, so nothing honest is ever refused.
  CHECK(a.refused == 0 && b.refused == 0);
}

// A state that isn't one legal placement on is refused.
void aForeignStateIsRefused() {
  kb::Game before{};
  kb::start(before, 12345);
  kb::Game after = before;
  CHECK(kb::place(after, 1));
  CHECK(kb::isNextMove(before, after, 0));
  CHECK(!kb::isNextMove(before, after, 1));   // not their turn
  CHECK(!kb::isNextMove(before, before, 0));  // nothing placed
  kb::Game twice = after;
  CHECK(kb::place(twice, 0));
  CHECK(!kb::isNextMove(before, twice, 0));  // two placements on
  CHECK(kb::isNextMove(after, twice, 1));
  kb::Game die = after;
  die.die = static_cast<uint8_t>(die.die % kb::kFaces + 1);
  CHECK(!kb::isNextMove(before, die, 0));  // a different next die
  kb::Game rng = after;
  rng.rng ^= 1;
  CHECK(!kb::isNextMove(before, rng, 0));  // different dice to come
  kb::Game extra = after;
  extra.grid[0].cell[2][0] = 6;
  CHECK(!kb::isNextMove(before, extra, 0));  // a die from nowhere
  kb::Game turn = after;
  turn.turn = 2;
  CHECK(!kb::isNextMove(before, turn, 0));  // a seat that doesn't exist
}

// The device that didn't deal has only empty grids to check the first state against.
void aForeignOpeningIsRefused() {
  const kb::Game waiting{};
  kb::Game opening{};
  kb::start(opening, 777);
  CHECK(!kb::isNextMove(waiting, opening, 0));  // dealt, but nothing placed
  CHECK(kb::place(opening, 2));
  CHECK(kb::isNextMove(waiting, opening, 0));
  CHECK(!kb::isNextMove(waiting, opening, 1));
  kb::Game bad = opening;
  bad.turn = 0;
  CHECK(!kb::isNextMove(waiting, bad, 0));
  bad = opening;
  bad.turn = 7;
  CHECK(!kb::isNextMove(waiting, bad, 0));
  bad = opening;
  bad.die = kb::kEmpty;
  CHECK(!kb::isNextMove(waiting, bad, 0));
  bad = opening;
  bad.die = 7;
  CHECK(!kb::isNextMove(waiting, bad, 0));
  bad = opening;
  bad.rng = 0;
  CHECK(!kb::isNextMove(waiting, bad, 0));
  bad = opening;
  bad.grid[1].cell[0][0] = 3;
  CHECK(!kb::isNextMove(waiting, bad, 0));
  bad = opening;
  bad.grid[0].cell[0][0] = 3;
  CHECK(!kb::isNextMove(waiting, bad, 0));  // two dice
  bad = waiting;
  bad.turn = 1;
  bad.die = 4;
  bad.rng = 9;
  bad.grid[0].cell[0][2] = 3;
  CHECK(!kb::isNextMove(waiting, bad, 0));  // above a gap
}

// After each match, whoever didn't place last deals and opens the next, and the link
// agrees it's their turn.
void whoeverDidntPlaceLastOpensTheNext() {
  int sameOpener = 0;
  int otherOpener = 0;
  for (uint32_t seed = 1; seed <= 4; seed++) {
    Medium medium;
    medium.random = seed;
    Device a(medium, 1, seed * 3, 0);
    Device b(medium, 2, seed * 4 + 1, 70);
    CHECK(a.match.enter(GameId::Knucklebones, "A") && b.match.enter(GameId::Knucklebones, "B"));
    for (int game = 0; game < 4; game++) {
      playToTheEnd(medium, a, b);
      CHECK(kb::over(a.game) && kb::sameGame(a.game, b.game));
      CHECK(a.ended == game + 1 && b.ended == game + 1);
      Device& opener = a.game.turn == a.seat ? b : a;
      (opener.seat == 0 ? sameOpener : otherOpener)++;

      a.match.proposeRematch();
      run(medium, a, b, 100);
      b.match.proposeRematch();
      run(medium, a, b, 2);
      CHECK(a.starts == game + 2 && b.starts == game + 2);
      CHECK(opener.seat == 0);
      CHECK(a.seat != b.seat);
      CHECK(opener.match.yourTurn() || opener.game.turn != 0);  // it may already have placed
      CHECK(a.refused == 0 && b.refused == 0);
    }
  }
  // Both cases have come up: the same device opening again, and the other one.
  CHECK(sameOpener > 0 && otherOpener > 0);
}

// The opener starts the next match and places before the other device has heard that
// they agreed to it. The placement waits, rather than being lost.
void aPlacementThatBeatsTheNoteIsKept() {
  for (uint32_t seed = 1; seed <= 6; seed++) {
    Medium medium;
    medium.random = seed;
    Device a(medium, 1, seed * 5, 0);
    Device b(medium, 2, seed * 9 + 2, 50);
    CHECK(a.match.enter(GameId::Knucklebones, "A") && b.match.enter(GameId::Knucklebones, "B"));
    playToTheEnd(medium, a, b);
    Device& opener = a.game.turn == a.seat ? b : a;
    Device& other = &opener == &a ? b : a;

    other.match.proposeRematch();
    run(medium, a, b, 100);
    opener.match.proposeRematch();
    run(medium, a, b, 100, &opener);
    CHECK(opener.starts == 2 && kb::diceOn(opener.game.grid[0]) == 1);
    CHECK(other.starts == 1 && kb::over(other.game));

    run(medium, a, b, 100);
    CHECK(other.starts == 2);
    playToTheEnd(medium, a, b);
    CHECK(kb::over(a.game) && kb::sameGame(a.game, b.game));
    CHECK(a.ended == 2 && b.ended == 2);
    CHECK(a.refused == 0 && b.refused == 0);
  }
}

}  // namespace

int main() {
  aForeignStateIsRefused();
  aForeignOpeningIsRefused();
  for (uint32_t seed = 1; seed <= 6; seed++) playMatch(0, 0, 0, seed);
  for (uint32_t seed = 1; seed <= 6; seed++) playMatch(25, 15, 50, seed);
  whoeverDidntPlaceLastOpensTheNext();
  aPlacementThatBeatsTheNoteIsKept();
  printf("knucklebones nearby: %d checks, %d failed\n", checks, failed);
  return failed == 0 ? 0 : 1;
}
