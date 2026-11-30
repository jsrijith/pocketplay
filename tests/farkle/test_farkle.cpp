// Farkle: scoring, the turn, the race to 10,000 and save packing, on the PC with fixed entropy.
#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "farkle_flow.h"
#include "farkle_rules.h"
#include "farkle_save.h"

namespace fk = farkle;

static int failures = 0;
static int checks = 0;

#define CHECK(cond)                                              \
  do {                                                           \
    checks++;                                                    \
    if (!(cond)) {                                               \
      failures++;                                                \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
    }                                                            \
  } while (0)

static int score(std::initializer_list<int> faces) {
  uint8_t d[6];
  int n = 0;
  for (int f : faces) d[n++] = static_cast<uint8_t>(f);
  return fk::scoreSelection(d, n);
}

static bool scores(std::initializer_list<int> faces) {
  uint8_t d[6];
  int n = 0;
  for (int f : faces) d[n++] = static_cast<uint8_t>(f);
  return fk::rollScores(d, n);
}

static void testScoring() {
  CHECK(score({1}) == 100);
  CHECK(score({5}) == 50);
  CHECK(score({1, 5}) == 150);
  CHECK(score({1, 1}) == 200);
  // Three of a kind: 100 x the face, and three 1s 300.
  CHECK(score({1, 1, 1}) == 300);
  CHECK(score({2, 2, 2}) == 200);
  CHECK(score({5, 5, 5}) == 500);
  CHECK(score({6, 6, 6}) == 600);
  // Four, five and six of a kind are flat, whatever the face.
  CHECK(score({4, 4, 4, 4}) == 1000);
  CHECK(score({1, 1, 1, 1}) == 1000);
  CHECK(score({4, 4, 4, 4, 4}) == 2000);
  CHECK(score({4, 4, 4, 4, 4, 4}) == 3000);
  CHECK(score({1, 1, 1, 1, 1, 1}) == 3000);
  CHECK(score({1, 1, 1, 5}) == 350);
  CHECK(score({2, 2, 2, 2, 1}) == 1100);
  CHECK(score({3, 3, 3, 3, 3, 5}) == 2050);
  // Six-dice hands.
  CHECK(score({1, 2, 3, 4, 5, 6}) == 1500);
  CHECK(score({6, 4, 2, 1, 3, 5}) == 1500);
  CHECK(score({2, 2, 3, 3, 4, 4}) == 1500);  // three pairs
  CHECK(score({1, 1, 5, 5, 6, 6}) == 1500);
  CHECK(score({3, 3, 3, 3, 6, 6}) == 1500);  // four of a kind and a pair
  CHECK(score({1, 1, 1, 1, 5, 5}) == 1500);  // better than 1,000 and two 5s
  CHECK(score({2, 2, 2, 3, 3, 3}) == 2500);  // two triplets
  CHECK(score({1, 1, 1, 5, 5, 5}) == 2500);  // better than 300 and 500
  CHECK(score({6, 6, 6, 6, 1, 1}) == 1500);  // better than 1,000 and two 1s
  CHECK(score({6, 6, 6, 6, 1, 5}) == 1150);  // four alike and two singles, not a pair
  // A die that doesn't score spoils the set.
  CHECK(score({1, 2}) == 0);
  CHECK(score({2, 2}) == 0);
  CHECK(score({3, 3, 3, 4}) == 0);
  CHECK(score({1, 2, 3, 4, 5}) == 0);  // five in a row isn't a straight
  CHECK(score({}) == 0);
  CHECK(score({0}) == 0);
  CHECK(score({7}) == 0);

  // A Farkle: nothing to set aside.
  CHECK(!scores({2, 3, 4, 6, 6, 3}));
  CHECK(!scores({2}));
  CHECK(!scores({2, 2, 3, 3}));  // two pairs, and not six dice
  CHECK(scores({2, 3, 4, 6, 6, 1}));
  CHECK(scores({2, 2, 2}));
  CHECK(scores({2, 2, 3, 3, 4, 4}));
  CHECK(scores({1, 2, 3, 4, 5, 6}));

  // Which dice can be tapped.
  const uint8_t roll[6] = {2, 2, 3, 2, 5, 6};
  CHECK(fk::canScore(roll, 6, 0) && fk::canScore(roll, 6, 3) && fk::canScore(roll, 6, 4));
  CHECK(!fk::canScore(roll, 6, 2) && !fk::canScore(roll, 6, 5));
  const uint8_t pairs[6] = {2, 2, 3, 3, 4, 4};
  for (int i = 0; i < 6; i++) CHECK(fk::canScore(pairs, 6, i));
  // The pair in four of a kind and a pair can be chosen, though 6s alone don't score.
  const uint8_t fourPair[6] = {3, 3, 6, 3, 3, 6};
  CHECK(fk::canScore(fourPair, 6, 2) && fk::canScore(fourPair, 6, 5));
  const uint8_t triplets[6] = {2, 4, 2, 4, 2, 4};
  for (int i = 0; i < 6; i++) CHECK(fk::canScore(triplets, 6, i));
}

// A game in the Choose phase with these dice on the table for this player.
static fk::State choosing(std::initializer_list<int> faces, int turn = 0) {
  fk::State s;
  fk::newGame(s);
  s.turn = static_cast<uint8_t>(turn);
  s.phase = static_cast<uint8_t>(fk::Phase::Choose);
  int i = 0;
  for (int f : faces) s.dice[i++] = static_cast<uint8_t>(f);
  // Dice not given were set aside earlier in the turn, as 5s.
  for (; i < 6; i++) s.kept[s.keptCount++] = 5;
  return s;
}

static void select(fk::State& s, std::initializer_list<int> places) {
  for (int i : places) CHECK(fk::toggleDie(s, i) == fk::Change::Move);
}

// Entropy whose roll of the dice on the table does, or doesn't, score.
static uint64_t entropyFor(const fk::State& from, bool wantScore, bool startTurn) {
  for (uint64_t e = 1; e < 100000; e++) {
    fk::State t = from;
    const fk::Change c = startTurn ? fk::startTurn(t, e) : fk::rollAgain(t, e);
    const bool scored = fk::phaseOf(t) == fk::Phase::Choose;
    if (c != fk::Change::None && scored == wantScore) return e;
  }
  return 0;
}

static void testTurn() {
  fk::State s;
  fk::newGame(s);
  CHECK(fk::valid(s));
  CHECK(fk::nextPlayer(s) == 0);
  // Nothing can be done before the first roll but ROLL.
  CHECK(fk::toggleDie(s, 0) == fk::Change::None);
  CHECK(fk::rollAgain(s, 1) == fk::Change::None);
  CHECK(fk::bank(s) == fk::Change::None);
  const uint64_t e = entropyFor(s, true, true);
  CHECK(e != 0);
  CHECK(fk::startTurn(s, e) == fk::Change::Move);
  CHECK(fk::phaseOf(s) == fk::Phase::Choose && s.turn == 0 && fk::valid(s));
  for (int i = 0; i < 6; i++) CHECK(s.dice[i] >= 1 && s.dice[i] <= 6);
  CHECK(fk::startTurn(s, e) == fk::Change::None);  // mid-turn

  // A choice: dice that can't score can't be tapped; an invalid set can't roll.
  fk::State c = choosing({1, 2, 3, 5, 6, 6});
  CHECK(fk::toggleDie(c, 1) == fk::Change::None);
  CHECK(!fk::canRoll(c) && !fk::canBank(c));
  select(c, {0, 3});
  CHECK(fk::selectionPoints(c) == 150 && fk::canRoll(c));
  // Not on the board: 150 isn't enough to bank.
  CHECK(!fk::canBank(c));
  CHECK(fk::bank(c) == fk::Change::None);
  c.onBoard[0] = 1;
  c.score[0] = 1000;
  CHECK(fk::canBank(c));
  CHECK(fk::bank(c) == fk::Change::Turn);
  CHECK(fk::phaseOf(c) == fk::Phase::Banked && c.score[0] == 1150 && c.lastTurn == 150 && fk::valid(c));
  // The next ROLL is the other player's.
  CHECK(fk::nextPlayer(c) == 1);
  CHECK(fk::startTurn(c, 7) != fk::Change::None && c.turn == 1 && c.keptCount == 0 && c.turnPoints == 0);

  // The entry rule: 500 in one turn.
  fk::State entry = choosing({5, 5, 5, 1, 3, 4});
  select(entry, {0, 1, 2, 3});
  CHECK(fk::canBank(entry));  // 600
  fk::State low = choosing({5, 5, 5, 2, 3, 4});
  select(low, {0, 1, 2});
  CHECK(fk::canBank(low));  // exactly 500
  fk::State under = choosing({1, 5, 2, 3, 4, 6});
  under.turnPoints = 300;
  select(under, {0, 1});
  // 300 + 150 is under 500, so it can't bank yet.
  CHECK(fk::turnTotal(under) == 450 && fk::canRoll(under) && !fk::canBank(under));

  // ROLL sets the choice aside and keeps its points.
  fk::State r = choosing({1, 2, 3, 5, 6, 6});
  select(r, {0});
  const uint64_t keep = entropyFor(r, true, false);
  CHECK(fk::rollAgain(r, keep) == fk::Change::Move);
  CHECK(r.turnPoints == 100 && r.keptCount == 1 && r.kept[0] == 1 && r.dice[0] == 0 && r.selected == 0 && fk::valid(r));

  // Hot dice: all six set aside, so all six roll again, and banking must wait for that roll.
  fk::State hot = choosing({1, 5}, 0);  // four 5s kept already
  hot.turnPoints = 200;
  select(hot, {0, 1});
  CHECK(fk::canRoll(hot) && !fk::canBank(hot));
  const uint64_t hotRoll = entropyFor(hot, true, false);
  CHECK(fk::rollAgain(hot, hotRoll) == fk::Change::Move);
  CHECK(hot.hotDice == 1 && hot.keptCount == 0 && hot.turnPoints == 350);
  for (int i = 0; i < 6; i++) CHECK(hot.dice[i] >= 1);

  // A Farkle loses the turn's points.
  fk::State lose = choosing({1, 2, 3, 4, 6, 6});
  lose.turnPoints = 400;
  select(lose, {0});
  const uint64_t bad = entropyFor(lose, false, false);
  CHECK(bad != 0);
  CHECK(fk::rollAgain(lose, bad) == fk::Change::Turn);
  CHECK(fk::phaseOf(lose) == fk::Phase::Farkled && lose.turnPoints == 0 && lose.lastTurn == 500 && lose.score[0] == 0);
  CHECK(fk::valid(lose));
}

static void testRace() {
  // Player 1 reaches 10,000: player 2 gets one last turn, then the higher score wins.
  fk::State s = choosing({1, 2, 3, 4, 6, 6}, 0);
  s.onBoard[0] = s.onBoard[1] = 1;
  s.score[0] = 9950;
  s.score[1] = 9000;
  select(s, {0});
  CHECK(fk::bank(s) == fk::Change::Turn);
  CHECK(s.score[0] == 10050 && s.finalTurnBy == 0 && s.winner == fk::kNobody);
  CHECK(fk::lastTurnFor(s, 1) && !fk::lastTurnFor(s, 0));
  const uint64_t last = entropyFor(s, true, true);
  CHECK(fk::startTurn(s, last) == fk::Change::Move && s.turn == 1);
  // Player 2 banks 1,500 and wins.
  fk::State win = s;
  for (int i = 0; i < 6; i++) win.dice[i] = static_cast<uint8_t>(i + 1);
  win.phase = static_cast<uint8_t>(fk::Phase::Choose);
  win.keptCount = 0;
  win.turnPoints = 0;
  win.selected = 0;
  select(win, {0, 1, 2, 3, 4, 5});
  win.turnPoints = 0;
  // A straight clears the table, which is hot dice: roll first, then bank.
  CHECK(!fk::canBank(win));
  win.selected = 0;
  select(win, {0, 4});  // 1 and 5
  win.turnPoints = 1000;
  CHECK(fk::bank(win) == fk::Change::Over);
  CHECK(fk::phaseOf(win) == fk::Phase::Over && win.winner == 1 && win.score[1] == 10150 && fk::valid(win));
  CHECK(fk::startTurn(win, 1) == fk::Change::None);
  // Or player 2 Farkles, and player 1 wins.
  fk::State farkled = s;
  for (int i = 0; i < 6; i++) farkled.dice[i] = static_cast<uint8_t>(i + 1);
  farkled.phase = static_cast<uint8_t>(fk::Phase::Choose);
  farkled.selected = 0;
  select(farkled, {0});
  const uint64_t bad = entropyFor(farkled, false, false);
  CHECK(fk::rollAgain(farkled, bad) == fk::Change::Over);
  CHECK(farkled.winner == 0 && fk::valid(farkled));
  // An equal score is a draw.
  fk::State tie = s;
  for (int i = 0; i < 6; i++) tie.dice[i] = static_cast<uint8_t>(i == 0 ? 1 : 2);
  tie.dice[1] = 3;
  tie.phase = static_cast<uint8_t>(fk::Phase::Choose);
  tie.selected = 0;
  tie.turnPoints = 950;
  select(tie, {0});
  CHECK(fk::bank(tie) == fk::Change::Over && tie.score[1] == 10050 && tie.winner == fk::kDraw);
}

static void testSave() {
  fk::State s = choosing({1, 2, 3}, 1);
  s.score[0] = 4350;
  s.score[1] = 2900;
  s.onBoard[0] = s.onBoard[1] = 1;
  s.turnPoints = 650;
  s.finalTurnBy = fk::kNobody;
  select(s, {0});
  CHECK(fk::valid(s));
  uint8_t data[fk::GAME_BYTES];
  CHECK(fk::packGame(s, data) == fk::GAME_BYTES);
  fk::State back;
  CHECK(fk::unpackGame(fk::GAME_VERSION, data, sizeof(data), back));
  CHECK(std::memcmp(&back, &s, sizeof(s)) == 0);

  auto refused = [&](size_t at, uint8_t value) {
    uint8_t bad[fk::GAME_BYTES];
    std::memcpy(bad, data, sizeof(bad));
    bad[at] = value;
    fk::State out;
    fk::newGame(out);
    const bool ok = fk::unpackGame(fk::GAME_VERSION, bad, sizeof(bad), out);
    return !ok && out.score[0] == 0;
  };
  CHECK(refused(1, 0xFF));  // a score over 65,000
  CHECK(refused(4, 2));     // onBoard not 0 or 1
  CHECK(refused(6, 2));     // a third player's turn
  CHECK(refused(7, 7));     // a face of 7
  CHECK(refused(19, 6));    // six kept, but only three faces
  CHECK(refused(20, 0x08)); // a die chosen that isn't on the table
  CHECK(refused(21, 9));    // no such phase
  CHECK(refused(22, 5));    // no such player reached 10,000
  CHECK(refused(23, 1));    // a winner while still playing
  CHECK(refused(24, 2));    // hot dice not 0 or 1
  fk::State out;
  CHECK(!fk::unpackGame(fk::GAME_VERSION + 1, data, sizeof(data), out));
  CHECK(!fk::unpackGame(fk::GAME_VERSION, data, sizeof(data) - 1, out));
  // A player not on the board can't have points.
  fk::State off = s;
  off.onBoard[0] = 0;
  CHECK(!fk::valid(off));

  // The record.
  fk::Record r;
  fk::State over = s;
  over.phase = static_cast<uint8_t>(fk::Phase::Over);
  over.winner = 0;
  over.selected = 0;
  fk::addGame(r, over);
  over.winner = fk::kDraw;
  fk::addGame(r, over);
  CHECK(r.games == 2 && r.wins[0] == 1 && r.wins[1] == 0 && r.draws == 1 && r.bestWin == 4350);
  CHECK(fk::addTurn(r, 1200) && !fk::addTurn(r, 900) && r.bestTurn == 1200);
  uint8_t rec[fk::RECORD_BYTES];
  CHECK(fk::packRecord(r, rec) == fk::RECORD_BYTES);
  fk::Record again;
  CHECK(fk::unpackRecord(fk::RECORD_VERSION, rec, sizeof(rec), again));
  CHECK(again.games == 2 && again.wins[0] == 1 && again.draws == 1 && again.bestTurn == 1200 && again.bestWin == 4350);
  rec[0] = 1;  // fewer games than wins and draws
  CHECK(!fk::unpackRecord(fk::RECORD_VERSION, rec, sizeof(rec), again));
}

static void testDiceAreFair() {
  // Over many rolls every face comes up about a sixth of the time.
  fk::Rng rng{12345};
  int counts[7] = {};
  constexpr int kRolls = 600000;
  for (int k = 0; k < kRolls; k++) counts[rng.face()]++;
  CHECK(counts[0] == 0);
  for (int f = 1; f <= 6; f++) CHECK(counts[f] > kRolls / 6 - 2000 && counts[f] < kRolls / 6 + 2000);
}

int main() {
  testScoring();
  testTurn();
  testRace();
  testSave();
  testDiceAreFair();
  std::printf("farkle: %d checks, %d failed\n", checks, failures);
  return failures == 0 ? 0 : 1;
}
