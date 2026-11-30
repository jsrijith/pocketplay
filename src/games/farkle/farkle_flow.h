#pragma once

#include <cstdint>
#include <type_traits>

#include "farkle_rules.h"

// A game of Farkle for two players, with no screen or card: the scores, whose turn it is, the
// dice, and what each action does. The screen hands each roll its entropy, so nothing here
// reaches for hardware and the tests are repeatable.
//
// The whole game is one plain struct, so a later version can send it to a second Sticky as it is.
namespace farkle {

constexpr int kPlayers = 2;
constexpr int kTarget = 10000;  // the first to bank this gives the other one last turn
constexpr int kEntry = 500;     // the least a first bank can be
constexpr int kMaxScore = 65000;
constexpr uint8_t kNobody = 0xFF;
constexpr uint8_t kDraw = 2;

enum class Phase : uint8_t {
  Start,    // a new game: the first player hasn't rolled
  Choose,   // dice on the table, at least one of them scoring
  Farkled,  // the last roll scored nothing, and the turn's points went with it
  Banked,   // the turn's points were banked
  Over,     // the game has a winner, or is a draw
};

struct State {
  uint16_t score[kPlayers];
  uint8_t onBoard[kPlayers];  // 1 once a first bank of 500 or more is made
  uint8_t turn;               // whose turn, 0 or 1
  uint8_t dice[kDice];        // the dice on the table, 1..6, or 0 for one set aside this turn
  uint8_t kept[kDice];        // the faces set aside this turn, in order, for the tray
  uint8_t keptCount;
  uint8_t selected;           // a bit for each die on the table chosen to set aside
  uint8_t phase;              // a Phase
  uint8_t finalTurnBy;        // the player who reached 10,000, or kNobody
  uint8_t winner;             // 0, 1, kDraw, or kNobody while playing
  uint8_t hotDice;            // the last roll was all six again, after all six were set aside
  uint16_t turnPoints;        // banked into the turn so far, before this roll's selection
  uint16_t lastTurn;          // what the turn that just ended banked, or lost to a Farkle
};

static_assert(std::is_trivially_copyable<State>::value, "the state is sent whole to a second device");
static_assert(sizeof(State) <= 192, "a state sent over the link is at most 192 bytes");

enum class Change { None, View, Move, Turn, Over };

inline Phase phaseOf(const State& s) { return static_cast<Phase>(s.phase); }

// --- Random dice -----------------------------------------------------------------------------

// SplitMix64: every bit of the entropy stirs every bit of the output.
struct Rng {
  uint64_t state;
  uint64_t next() {
    uint64_t z = (state += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
  }
  // 1..6, every face equally likely: values at the top that would favour some faces are thrown
  // back.
  uint8_t face() {
    constexpr uint64_t limit = UINT64_MAX - UINT64_MAX % kFaces;
    uint64_t v;
    do {
      v = next();
    } while (v >= limit);
    return static_cast<uint8_t>(v % kFaces + 1);
  }
};

// --- Reading the state -----------------------------------------------------------------------

// The dice on the table, packed together, and their places in State::dice.
inline int tableDice(const State& s, uint8_t* faces, int* places) {
  int n = 0;
  for (int i = 0; i < kDice; i++) {
    if (s.dice[i] == 0) continue;
    faces[n] = s.dice[i];
    if (places) places[n] = i;
    n++;
  }
  return n;
}

// What the chosen dice are worth, or 0 if any of them doesn't score or none are chosen.
inline int selectionPoints(const State& s) {
  uint8_t faces[kDice];
  int n = 0;
  for (int i = 0; i < kDice; i++) {
    if ((s.selected & (1 << i)) && s.dice[i] != 0) faces[n++] = s.dice[i];
  }
  return n == 0 ? 0 : scoreSelection(faces, n);
}

inline bool anySelected(const State& s) { return s.selected != 0; }

// The chosen dice are all the dice left on the table, so rolling again rolls all six.
inline bool selectionClearsTable(const State& s) {
  for (int i = 0; i < kDice; i++) {
    if (s.dice[i] != 0 && !(s.selected & (1 << i))) return false;
  }
  return anySelected(s);
}

// The turn's points if banked now.
inline int turnTotal(const State& s) { return s.turnPoints + selectionPoints(s); }

inline bool canRoll(const State& s) { return phaseOf(s) == Phase::Choose && selectionPoints(s) > 0; }

// Banking needs a scoring choice from this roll, 500 in the turn before a player's first bank, and
// can't happen with all six set aside: hot dice must be rolled.
inline bool canBank(const State& s) {
  if (!canRoll(s) || selectionClearsTable(s)) return false;
  return s.onBoard[s.turn] || turnTotal(s) >= kEntry;
}

// Whether the die at place i can be tapped: it's on the table and could be part of a scoring set.
inline bool canChoose(const State& s, int i) {
  if (phaseOf(s) != Phase::Choose || i < 0 || i >= kDice || s.dice[i] == 0) return false;
  uint8_t faces[kDice];
  int places[kDice];
  const int n = tableDice(s, faces, places);
  for (int k = 0; k < n; k++) {
    if (places[k] == i) return canScore(faces, n, k);
  }
  return false;
}

inline bool turnCanStart(const State& s) {
  const Phase p = phaseOf(s);
  return p == Phase::Start || p == Phase::Farkled || p == Phase::Banked;
}

// --- Actions ---------------------------------------------------------------------------------

inline void newGame(State& s) {
  s = State{};
  s.phase = static_cast<uint8_t>(Phase::Start);
  s.finalTurnBy = kNobody;
  s.winner = kNobody;
}

namespace detail {

inline void rollTable(State& s, Rng& rng) {
  for (int i = 0; i < kDice; i++) {
    if (s.dice[i] != 0) s.dice[i] = rng.face();
  }
  s.selected = 0;
}

// The turn has ended, banked or lost: someone may have reached 10,000, or the last turn is over.
inline Change endTurn(State& s, Phase how) {
  s.phase = static_cast<uint8_t>(how);
  s.selected = 0;
  if (s.finalTurnBy == kNobody) {
    if (s.score[s.turn] >= kTarget) s.finalTurnBy = s.turn;
    return Change::Turn;
  }
  if (s.turn == s.finalTurnBy) return Change::Turn;
  // The other player's last turn is done.
  s.phase = static_cast<uint8_t>(Phase::Over);
  s.winner = s.score[0] > s.score[1] ? 0 : s.score[1] > s.score[0] ? 1 : kDraw;
  return Change::Over;
}

// After a roll: a Farkle ends the turn, and the turn's points go with it.
inline Change afterRoll(State& s) {
  uint8_t faces[kDice];
  const int n = tableDice(s, faces, nullptr);
  if (rollScores(faces, n)) {
    s.phase = static_cast<uint8_t>(Phase::Choose);
    return Change::Move;
  }
  s.lastTurn = s.turnPoints;
  s.turnPoints = 0;
  return endTurn(s, Phase::Farkled);
}

}  // namespace detail

// ROLL at the start of a turn: the next player, after a bank or a Farkle, rolls all six.
inline Change startTurn(State& s, uint64_t entropy) {
  if (!turnCanStart(s)) return Change::None;
  if (phaseOf(s) != Phase::Start) s.turn = static_cast<uint8_t>(1 - s.turn);
  for (int i = 0; i < kDice; i++) {
    s.dice[i] = 1;
    s.kept[i] = 0;
  }
  s.keptCount = 0;
  s.turnPoints = 0;
  s.hotDice = 0;
  Rng rng{entropy};
  detail::rollTable(s, rng);
  return detail::afterRoll(s);
}

inline Change toggleDie(State& s, int i) {
  if (!canChoose(s, i)) return Change::None;
  s.selected = static_cast<uint8_t>(s.selected ^ (1 << i));
  return Change::Move;
}

// ROLL during a turn: the chosen dice are set aside and their points kept, and the rest are
// rolled. With all six set aside, all six are rolled again: hot dice.
inline Change rollAgain(State& s, uint64_t entropy) {
  if (!canRoll(s)) return Change::None;
  const int points = selectionPoints(s);
  int total = s.turnPoints + points;
  if (total > kMaxScore) total = kMaxScore;
  s.turnPoints = static_cast<uint16_t>(total);
  for (int i = 0; i < kDice; i++) {
    if (!(s.selected & (1 << i)) || s.dice[i] == 0) continue;
    if (s.keptCount < kDice) s.kept[s.keptCount++] = s.dice[i];
    s.dice[i] = 0;
  }
  s.hotDice = 0;
  bool empty = true;
  for (int i = 0; i < kDice; i++) empty = empty && s.dice[i] == 0;
  if (empty) {
    for (int i = 0; i < kDice; i++) {
      s.dice[i] = 1;
      s.kept[i] = 0;
    }
    s.keptCount = 0;
    s.hotDice = 1;
  }
  Rng rng{entropy};
  detail::rollTable(s, rng);
  return detail::afterRoll(s);
}

// BANK: the turn's points, with this roll's choice, go on the player's score.
inline Change bank(State& s) {
  if (!canBank(s)) return Change::None;
  int total = turnTotal(s);
  int score = s.score[s.turn] + total;
  if (score > kMaxScore) score = kMaxScore;
  s.score[s.turn] = static_cast<uint16_t>(score);
  s.onBoard[s.turn] = 1;
  s.lastTurn = static_cast<uint16_t>(total > kMaxScore ? kMaxScore : total);
  s.turnPoints = 0;
  s.hotDice = 0;
  return detail::endTurn(s, Phase::Banked);
}

// Whose turn the next ROLL starts: the same player at a new game's start, else the other one.
inline int nextPlayer(const State& s) { return phaseOf(s) == Phase::Start ? s.turn : 1 - s.turn; }

// Whether the turn about to start, or being played, is the last one.
inline bool lastTurnFor(const State& s, int player) { return s.finalTurnBy != kNobody && player != s.finalTurnBy; }

// Checks every value is one the game could have made. A state from a save, or later from a
// second device, is used only if this passes.
inline bool valid(const State& s) {
  if (s.turn >= kPlayers || s.phase > static_cast<uint8_t>(Phase::Over)) return false;
  if (s.keptCount > kDice || s.hotDice > 1) return false;
  if (s.finalTurnBy != kNobody && s.finalTurnBy >= kPlayers) return false;
  if (s.winner != kNobody && s.winner > kDraw) return false;
  if ((s.winner == kNobody) != (phaseOf(s) != Phase::Over)) return false;
  int onTable = 0;
  for (int p = 0; p < kPlayers; p++) {
    if (s.onBoard[p] > 1 || s.score[p] > kMaxScore) return false;
    if (!s.onBoard[p] && s.score[p] != 0) return false;
  }
  for (int i = 0; i < kDice; i++) {
    if (s.dice[i] > kFaces) return false;
    if (s.dice[i] != 0) onTable++;
    if ((s.selected & (1 << i)) && s.dice[i] == 0) return false;
  }
  if (s.selected >> kDice) return false;
  for (int k = 0; k < kDice; k++) {
    if (k < s.keptCount ? (s.kept[k] < 1 || s.kept[k] > kFaces) : s.kept[k] != 0) return false;
  }
  if (phaseOf(s) == Phase::Choose && (onTable == 0 || onTable + s.keptCount > kDice)) return false;
  return s.turnPoints <= kMaxScore && s.lastTurn <= kMaxScore;
}

}  // namespace farkle
