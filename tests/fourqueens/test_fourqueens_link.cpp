// Four Queens played between two devices over FakeLink (tests/link/), as the game plays
// it nearby: only the newest move travels, with the board after it, and each device adds
// it to its own list of moves. Both devices must end with the same list, once each.
#include <cstdio>
#include <cstring>

#include "FakeLink.h"
#include "core/link/match.h"
#include "fourqueens_link.h"

namespace {

using namespace linkplay;
using namespace linktest;
namespace fq = fourqueens;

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
  Device(Medium& medium, uint8_t last, uint32_t seed) : link(medium, addressOf(last)), play(&link), match(play, *this) {
    random = seed;
    fq::startNearby(game);
  }

  void onMatchStart(bool goesFirst) override {
    mine = fq::nextColour(game, mine, goesFirst);
    fq::startNearby(game);
    starts++;
  }
  bool takeOpponentState() override {
    fq::LinkState incoming;
    if (!play.takeOpponent(incoming)) return false;
    if (!fq::takeTheirMove(game, incoming, fq::other(mine))) {
      refused++;
      return false;
    }
    return true;
  }
  bool matchGameOver() const override { return fq::over(game); }
  void onMatchEnded() override { ended++; }
  void onLinkEnded() override {}

  // A move, as a player makes one: only on your turn, and only kept if the link takes
  // it. A winning move if there is one, or else any legal move.
  void act() {
    if (!match.yourTurn() || fq::over(game)) return;
    fq::Board board;
    fq::replay(game, board);
    if (board.turn != mine) return;
    fq::Move moves[fq::kQueens * fq::kMaxTargets];
    int count = 0;
    for (int from = 0; from < fq::kCells; ++from) {
      if (board.cell[from] != mine) continue;
      uint8_t targets[fq::kMaxTargets];
      const int n = fq::slideTargets(board, from, targets);
      for (int i = 0; i < n; ++i) moves[count++] = fq::Move{static_cast<uint8_t>(from), targets[i]};
    }
    if (count == 0) return;
    fq::Move chosen = moves[nextRandom(random) % count];
    for (int i = 0; i < count; ++i) {
      fq::Board after = board;
      fq::apply(after, moves[i]);
      if (fq::winningLine(after, mine, nullptr)) chosen = moves[i];
    }
    fq::Game next = game;
    if (!fq::play(next, chosen)) return;
    if (play.play(fq::toLink(next))) game = next;
  }

  FakeTransport link;
  Play<fq::LinkState> play;
  Match match;
  uint32_t random = 1;
  fq::Game game{};
  uint8_t mine = fq::kWhite;
  int starts = 0;
  int ended = 0;
  int refused = 0;
};

bool sameGame(const fq::Game& a, const fq::Game& b) {
  if (a.first != b.first || a.plies != b.plies) return false;
  for (int i = 0; i < a.plies; ++i) {
    if (a.moves[i].from != b.moves[i].from || a.moves[i].to != b.moves[i].to) return false;
  }
  return true;
}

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

void playToEnd(Medium& medium, Device& a, Device& b) {
  for (int pass = 0; pass < 60000 && !(fq::over(a.game) && fq::over(b.game)); pass++) run(medium, a, b, 1);
  // A little longer, for the last acknowledgement and the endgame.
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
  CHECK(a.match.enter(GameId::FourQueens, "A") && b.match.enter(GameId::FourQueens, "B"));
  playToEnd(medium, a, b);

  CHECK(a.starts == 1 && b.starts == 1);
  CHECK(a.mine != b.mine);
  CHECK(fq::over(a.game) && fq::over(b.game));
  CHECK(sameGame(a.game, b.game));
  CHECK(fq::outcome(a.game) == fq::outcome(b.game));
  CHECK(a.ended == 1 && b.ended == 1);
  // Over a link that duplicates and reorders, the protocol still hands each move over
  // once, so nothing honest is ever refused.
  CHECK(a.refused == 0 && b.refused == 0);
}

// Whoever didn't make the last move starts the next game, as white, and every game
// ends the same on both.
void whoStartsTheNext() {
  Medium medium;
  medium.random = 5;
  Device a(medium, 1, 3);
  Device b(medium, 2, 4);
  CHECK(a.match.enter(GameId::FourQueens, "A") && b.match.enter(GameId::FourQueens, "B"));
  for (int game = 0; game < 4; game++) {
    playToEnd(medium, a, b);
    CHECK(sameGame(a.game, b.game));
    CHECK(a.ended == game + 1 && b.ended == game + 1);
    fq::Board board;
    fq::replay(a.game, board);
    // The final board's turn belongs to the one who didn't move last.
    Device& next = board.turn == a.mine ? a : b;

    a.match.proposeRematch();
    run(medium, a, b, 100);
    CHECK(a.starts == game + 1 && b.starts == game + 1);  // B hasn't answered
    b.match.proposeRematch();
    run(medium, a, b, 2);
    CHECK(a.starts == game + 2 && b.starts == game + 2);
    CHECK(next.mine == fq::kWhite);
    CHECK(a.mine != b.mine);
    // A fresh game: at most white's opening move, which the run above may have made.
    CHECK(a.game.plies <= 1 && b.game.plies <= 1 && !fq::over(a.game));
  }
  CHECK(a.refused == 0 && b.refused == 0);
}

// Only exactly one legal move of theirs on is taken.
void refusesWhatCantBe() {
  fq::Game game;
  fq::startNearby(game);
  fq::Game moved = game;
  CHECK(fq::play(moved, fq::Move{20, 15}));  // white's move
  const fq::LinkState good = fq::toLink(moved);
  CHECK(good.plies == 1 && good.from == 20 && good.to == 15);

  fq::Game copy = game;
  CHECK(!fq::takeTheirMove(copy, good, fq::kBlack));  // white moved, not black
  CHECK(copy.plies == 0);

  fq::LinkState bad = good;
  bad.plies = 2;  // a move missed
  CHECK(!fq::takeTheirMove(copy, bad, fq::kWhite));
  bad = good;
  bad.to = 10;  // onto a queen
  CHECK(!fq::takeTheirMove(copy, bad, fq::kWhite));
  bad = good;
  bad.cell[7] = fq::kBlack;  // a board that doesn't follow from the move
  CHECK(!fq::takeTheirMove(copy, bad, fq::kWhite));
  CHECK(copy.plies == 0);

  CHECK(fq::takeTheirMove(copy, good, fq::kWhite));
  CHECK(sameGame(copy, moved));
  CHECK(!fq::takeTheirMove(copy, good, fq::kWhite));  // the same move twice

  // The first game's colour comes from the coin toss.
  fq::Game fresh;
  fq::startNearby(fresh);
  CHECK(fq::nextColour(fresh, fq::kBlack, true) == fq::kWhite);
  CHECK(fq::nextColour(fresh, fq::kWhite, false) == fq::kBlack);
}

}  // namespace

int main() {
  refusesWhatCantBe();
  for (uint32_t seed = 1; seed <= 5; seed++) playMatch(0, 0, 0, seed);
  for (uint32_t seed = 1; seed <= 5; seed++) playMatch(25, 15, 50, seed);
  whoStartsTheNext();
  printf("fourqueens nearby: %d checks, %d failed\n", checks, failed);
  return failed == 0 ? 0 : 1;
}
