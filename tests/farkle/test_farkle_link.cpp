// Farkle played between two devices over FakeLink (tests/link/), as the game plays it nearby: a
// turn's rolls and choices stay on the device taking it, the whole game is sent when the turn
// ends, and a state that arrives is kept only if it's one whole turn of theirs on. Each side plays
// by a simple rule of its own, with its own dice. Both devices must end on the same state, once
// each.
#include <cstdio>
#include <cstring>

#include "FakeLink.h"
#include "core/link/match.h"
#include "core/link/protocol.h"
#include "farkle_flow.h"
#include "farkle_link.h"

namespace {

using namespace linkplay;
using namespace linktest;
namespace fk = farkle;

int checks = 0;
int failed = 0;

void check(bool ok, const char* what, int line) {
  checks++;
  if (ok) return;
  failed++;
  printf("FAIL  line %d: %s\n", line, what);
}
#define CHECK(expr) check((expr), #expr, __LINE__)

bool same(const fk::State& a, const fk::State& b) { return std::memcmp(&a, &b, sizeof(fk::State)) == 0; }

uint64_t splitmix(uint64_t& state) {
  uint64_t z = (state += 0x9E3779B97F4A7C15ull);
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
  return z ^ (z >> 31);
}

// One step of a turn, as a player who sets aside every scoring die and banks once the turn is
// worth `bankAt`, or as soon as it can be banked with three dice or fewer left. Returns the
// change, and whether it banked.
fk::Change step(fk::State& s, uint64_t& rng, int bankAt, bool& banked) {
  banked = false;
  if (fk::turnCanStart(s)) return fk::startTurn(s, splitmix(rng));
  if (fk::phaseOf(s) != fk::Phase::Choose) return fk::Change::None;
  if (!fk::anySelected(s)) {
    for (int i = 0; i < fk::kDice; i++) {
      if (fk::canChoose(s, i)) fk::toggleDie(s, i);
    }
    // A set that doesn't all score, such as three 2s and a lone 2 on four dice, is cut back to
    // the dice that do on their own.
    if (fk::selectionPoints(s) == 0) {
      s.selected = 0;
      for (int i = 0; i < fk::kDice; i++) {
        if (s.dice[i] == 1 || s.dice[i] == 5) {
          fk::toggleDie(s, i);
          break;
        }
      }
    }
    if (fk::selectionPoints(s) == 0) {
      s.selected = 0;
      for (int i = 0; i < fk::kDice && fk::selectionPoints(s) == 0; i++) {
        if (fk::canChoose(s, i)) fk::toggleDie(s, i);
      }
    }
    return fk::Change::Move;
  }
  int left = 0;
  for (int i = 0; i < fk::kDice; i++) left += s.dice[i] != 0 && !(s.selected & (1 << i));
  if (fk::canBank(s) && (fk::turnTotal(s) >= bankAt || left <= 3)) {
    banked = true;
    return fk::bank(s);
  }
  return fk::rollAgain(s, splitmix(rng));
}

// Plays turns, checking each whole turn against the state it started from.
void wholeTurnsAreAccepted(uint64_t seed) {
  fk::State s{};
  fk::newGame(s);
  uint64_t rng = seed;
  fk::State turnStart = s;
  int accepted = 0;
  for (int moves = 0; moves < 100000 && fk::phaseOf(s) != fk::Phase::Over; moves++) {
    const int mover = fk::actor(turnStart);
    bool banked = false;
    const fk::Change change = step(s, rng, 350 + 100 * static_cast<int>(seed % 5), banked);
    if (change != fk::Change::Turn && change != fk::Change::Over) continue;
    CHECK(fk::isNextTurn(turnStart, s, mover));
    CHECK(!fk::isNextTurn(turnStart, s, 1 - mover));
    CHECK(fk::turnBanked(turnStart, s) == banked);
    accepted++;
    turnStart = s;
  }
  CHECK(fk::phaseOf(s) == fk::Phase::Over);
  CHECK(accepted > 2);
}

// States the rules couldn't have made are refused.
void aForeignTurnIsRefused() {
  fk::State start{};
  fk::newGame(start);

  // A first bank of 600 by player 0.
  fk::State banked = start;
  banked.phase = static_cast<uint8_t>(fk::Phase::Banked);
  banked.score[0] = 600;
  banked.onBoard[0] = 1;
  banked.lastTurn = 600;
  for (int i = 0; i < fk::kDice; i++) banked.dice[i] = i < 3 ? 2 : 0;
  banked.kept[0] = 1;
  banked.kept[1] = 5;
  banked.kept[2] = 1;
  banked.keptCount = 3;
  CHECK(fk::valid(banked));
  CHECK(fk::isNextTurn(start, banked, 0));
  CHECK(fk::turnBanked(start, banked));
  CHECK(!fk::isNextTurn(start, banked, 1));  // not their turn

  fk::State bad = banked;
  bad.score[1] = 50;
  bad.onBoard[1] = 1;
  CHECK(!fk::isNextTurn(start, bad, 0));  // the other player's score moved
  bad = banked;
  bad.score[0] = 450;
  bad.lastTurn = 450;
  CHECK(!fk::isNextTurn(start, bad, 0));  // a first bank under 500
  bad = banked;
  bad.score[0] = 700;
  CHECK(!fk::isNextTurn(start, bad, 0));  // the score isn't what the turn banked
  bad = banked;
  bad.phase = static_cast<uint8_t>(fk::Phase::Farkled);
  CHECK(!fk::isNextTurn(start, bad, 0));  // a Farkle that scored
  bad = banked;
  bad.phase = static_cast<uint8_t>(fk::Phase::Choose);
  CHECK(!fk::isNextTurn(start, bad, 0));  // the turn isn't over
  bad = banked;
  bad.selected = 1;
  CHECK(!fk::isNextTurn(start, bad, 0));
  bad = banked;
  bad.turnPoints = 100;
  CHECK(!fk::isNextTurn(start, bad, 0));
  bad = banked;
  bad.finalTurnBy = 0;
  CHECK(!fk::isNextTurn(start, bad, 0));  // 600 isn't 10,000
  CHECK(!fk::isNextTurn(start, start, 0));  // nothing happened

  // Player 1 Farkles.
  fk::State farkled = banked;
  farkled.turn = 1;
  farkled.phase = static_cast<uint8_t>(fk::Phase::Farkled);
  farkled.lastTurn = 0;
  CHECK(fk::isNextTurn(banked, farkled, 1));
  CHECK(!fk::turnBanked(banked, farkled));
  bad = farkled;
  bad.onBoard[1] = 1;
  CHECK(!fk::isNextTurn(banked, bad, 1));  // on the board with nothing banked
  bad = farkled;
  bad.phase = static_cast<uint8_t>(fk::Phase::Banked);
  CHECK(!fk::isNextTurn(banked, bad, 1));  // a bank of nothing

  // The race: player 0 reaches 10,000, and player 1's last turn ends it.
  fk::State nearly = banked;
  nearly.score[0] = 9800;
  nearly.score[1] = 9900;
  nearly.onBoard[1] = 1;
  nearly.turn = 1;
  nearly.phase = static_cast<uint8_t>(fk::Phase::Banked);
  fk::State reached = nearly;
  reached.turn = 0;
  reached.score[0] = 10300;
  reached.lastTurn = 500;
  reached.finalTurnBy = 0;
  CHECK(fk::isNextTurn(nearly, reached, 0));
  bad = reached;
  bad.finalTurnBy = fk::kNobody;
  CHECK(!fk::isNextTurn(nearly, bad, 0));  // 10,000 reached, and no last turn given
  bad = reached;
  bad.phase = static_cast<uint8_t>(fk::Phase::Over);
  bad.winner = 0;
  CHECK(!fk::isNextTurn(nearly, bad, 0));  // over before the last turn

  fk::State over = reached;
  over.turn = 1;
  over.phase = static_cast<uint8_t>(fk::Phase::Over);
  over.score[1] = 10500;
  over.lastTurn = 600;
  over.winner = 1;
  CHECK(fk::isNextTurn(reached, over, 1));
  bad = over;
  bad.winner = 0;
  CHECK(!fk::isNextTurn(reached, bad, 1));  // the wrong winner
  bad = over;
  bad.phase = static_cast<uint8_t>(fk::Phase::Banked);
  bad.winner = fk::kNobody;
  CHECK(!fk::isNextTurn(reached, bad, 1));  // the last turn didn't end the game
  fk::State lost = reached;
  lost.turn = 1;
  lost.phase = static_cast<uint8_t>(fk::Phase::Over);
  lost.lastTurn = 0;
  lost.winner = 0;
  CHECK(fk::isNextTurn(reached, lost, 1));  // a Farkle on the last turn
  CHECK(!fk::isNextTurn(over, over, 0));    // nothing follows the end
}

struct Device final : MatchHost {
  Device(Medium& medium, uint8_t last, uint64_t seed, int bankAt)
      : link(medium, addressOf(last)), play(&link), match(play, *this), rng(seed), bankAt(bankAt) {}

  void onMatchStart(bool goesFirst) override {
    seat = fk::nextSeat(game, seat, goesFirst);
    fk::newGame(game);
    starts++;
  }
  bool takeOpponentState() override {
    if (fk::phaseOf(game) == fk::Phase::Over) return false;
    fk::State incoming{};
    if (!play.takeOpponent(incoming)) return false;
    if (!fk::isNextTurn(game, incoming, 1 - seat)) {
      refused++;
      return false;
    }
    game = incoming;
    return true;
  }
  bool matchGameOver() const override { return fk::phaseOf(game) == fk::Phase::Over; }
  void onMatchEnded() override { ended++; }
  void onLinkEnded() override {}

  // One step of a turn, as the game takes it: only on your turn, and a turn's end only kept if
  // the link takes it.
  void act() {
    if (!match.yourTurn() || fk::actor(game) != seat) return;
    fk::State after = game;
    bool banked = false;
    const fk::Change change = step(after, rng, bankAt, banked);
    if (change == fk::Change::Turn || change == fk::Change::Over) {
      if (play.play(after)) game = after;
      return;
    }
    game = after;
  }

  FakeTransport link;
  Play<fk::State> play;
  Match match;
  uint64_t rng;
  int bankAt;
  fk::State game{};
  int seat = 0;
  int starts = 0;
  int ended = 0;
  int refused = 0;
};

bool over(const Device& d) { return fk::phaseOf(d.game) == fk::Phase::Over; }

void run(Medium& medium, Device& a, Device& b, int passes) {
  for (int pass = 0; pass < passes; pass++) {
    medium.nowMs += 15;
    a.match.update(medium.nowMs);
    b.match.update(medium.nowMs);
    if (pass % 2 == 0) {
      a.act();
      b.act();
    }
    medium.collect();
  }
}

void playToTheEnd(Medium& medium, Device& a, Device& b) {
  for (int pass = 0; pass < 400000 && !(over(a) && over(b)); pass++) run(medium, a, b, 1);
  run(medium, a, b, 500);
}

void playMatch(int loss, int duplicate, int jitter, uint32_t seed) {
  Medium medium;
  medium.lossPercent = loss;
  medium.duplicatePercent = duplicate;
  medium.maxJitterMs = jitter;
  medium.random = seed;
  Device a(medium, 1, seed * 7 + 1, 400);
  Device b(medium, 2, seed * 13 + 5, 1000);
  CHECK(a.match.enter(GameId::Farkle, "A") && b.match.enter(GameId::Farkle, "B"));
  playToTheEnd(medium, a, b);

  CHECK(a.starts == 1 && b.starts == 1);
  CHECK(a.seat != b.seat);
  CHECK(over(a) && over(b));
  CHECK(same(a.game, b.game));
  CHECK(a.ended == 1 && b.ended == 1);
  // Over a link that duplicates and reorders, each state still arrives once, so nothing honest
  // is ever refused.
  CHECK(a.refused == 0 && b.refused == 0);
}

// After each game, whoever didn't take the last turn rolls first in the next, and the link
// agrees it's their turn.
void whoeverDidntPlayLastOpensTheNext() {
  for (uint32_t seed = 1; seed <= 3; seed++) {
    Medium medium;
    medium.random = seed;
    Device a(medium, 1, seed * 3, 500);
    Device b(medium, 2, seed * 4 + 1, 800);
    CHECK(a.match.enter(GameId::Farkle, "A") && b.match.enter(GameId::Farkle, "B"));
    for (int game = 0; game < 3; game++) {
      playToTheEnd(medium, a, b);
      CHECK(over(a) && same(a.game, b.game));
      CHECK(a.ended == game + 1 && b.ended == game + 1);
      Device& opener = a.game.turn == a.seat ? b : a;

      a.match.proposeRematch();
      run(medium, a, b, 100);
      b.match.proposeRematch();
      run(medium, a, b, 2);
      CHECK(a.starts == game + 2 && b.starts == game + 2);
      CHECK(opener.seat == 0);
      CHECK(a.seat != b.seat);
      CHECK(a.refused == 0 && b.refused == 0);
    }
  }
}

}  // namespace

int main() {
  aForeignTurnIsRefused();
  for (uint64_t seed = 1; seed <= 40; seed++) wholeTurnsAreAccepted(seed);
  for (uint32_t seed = 1; seed <= 6; seed++) playMatch(0, 0, 0, seed);
  for (uint32_t seed = 1; seed <= 6; seed++) playMatch(25, 15, 50, seed);
  whoeverDidntPlayLastOpensTheNext();
  printf("farkle nearby: %d checks, %d failed\n", checks, failed);
  return failed == 0 ? 0 : 1;
}
