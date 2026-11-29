#pragma once

#include <cstdint>

#include "senseiduel_cards.h"

// Sensei Duel's card deck, with no screen or card code, so it can be tested off the device. Five
// different cards are dealt from both decks: two to each player and one common card. The players
// say who has the red pieces, and the one whose colour matches the common card goes first. On a
// turn the player to move picks one of their two cards and swaps it for the common card, and the
// turn passes. The board and pieces stay on the table; this only keeps the cards.
namespace senseiduel {

enum class Phase : uint8_t { Start, Choosing, Playing };

// What a tap changed, for the screen to choose its refresh and whether to save.
enum class Change : uint8_t { None, View, Move, NewGame };

constexpr int kPlayers = 2;
constexpr int kHand = 2;
constexpr int kHistory = 200;  // swaps kept for UNDO

struct State {
  Phase phase = Phase::Start;
  uint8_t hand[kPlayers][kHand] = {};  // card ids; player 0 is PLAYER 1, at the bottom
  uint8_t common = 0;
  uint8_t red = 0;    // the player with the red pieces; the other has blue
  uint8_t mover = 0;  // the player to move
  // Who moved first, counted from the oldest swap still kept, so the mover is always
  // first ^ (historyCount odd).
  uint8_t first = 0;
  int8_t selected = -1;  // a slot of the mover's hand, or -1
  uint8_t history[kHistory] = {};  // the slot each swap used, oldest first
  int historyCount = 0;
};

// splitmix64, and rejection sampling so every index below n is equally likely.
struct Rng {
  uint64_t state;
  uint64_t next() {
    uint64_t z = (state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
  }
  int below(int n) {
    const uint64_t limit = UINT64_MAX - UINT64_MAX % static_cast<uint64_t>(n);
    uint64_t r = next();
    while (r >= limit) r = next();
    return static_cast<int>(r % static_cast<uint64_t>(n));
  }
};

// Shuffles the 32 cards and deals the first five: two to PLAYER 1, two to PLAYER 2, then the
// common card. Then the players say who has which colour.
inline Change deal(State& s, uint64_t seed) {
  uint8_t deck[kCards];
  for (int i = 0; i < kCards; i++) deck[i] = static_cast<uint8_t>(i);
  Rng rng{seed};
  for (int i = 0; i < 5; i++) {
    const int j = i + rng.below(kCards - i);
    const uint8_t t = deck[i];
    deck[i] = deck[j];
    deck[j] = t;
  }
  s = State{};
  s.hand[0][0] = deck[0];
  s.hand[0][1] = deck[1];
  s.hand[1][0] = deck[2];
  s.hand[1][1] = deck[3];
  s.common = deck[4];
  s.phase = Phase::Choosing;
  return Change::NewGame;
}

inline Colour colourOf(const State& s, int player) { return player == s.red ? Colour::Red : Colour::Blue; }

// A player says the colour of their pieces, and the other player has the other. The player whose
// colour matches the common card goes first.
inline Change chooseColour(State& s, int player, Colour colour) {
  if (s.phase != Phase::Choosing || player < 0 || player >= kPlayers) return Change::None;
  s.red = static_cast<uint8_t>(colour == Colour::Red ? player : 1 - player);
  s.phase = Phase::Playing;
  s.mover = kDeck[s.common].colour == Colour::Red ? s.red : static_cast<uint8_t>(1 - s.red);
  s.first = s.mover;
  return Change::Move;
}

// A tap on a card in a hand: only the player to move can pick one, and picking it again lets it go.
inline Change select(State& s, int player, int slot) {
  if (s.phase != Phase::Playing || player != s.mover || slot < 0 || slot >= kHand) return Change::None;
  s.selected = static_cast<int8_t>(s.selected == slot ? -1 : slot);
  return Change::View;
}

inline bool canSwap(const State& s, int player) { return s.phase == Phase::Playing && player == s.mover && s.selected >= 0; }

// The picked card and the common card change places, and the turn passes.
inline Change swap(State& s, int player) {
  if (!canSwap(s, player)) return Change::None;
  const int slot = s.selected;
  const uint8_t card = s.hand[s.mover][slot];
  s.hand[s.mover][slot] = s.common;
  s.common = card;
  // Past the limit the oldest swap goes, and the first mover moves on with it.
  if (s.historyCount == kHistory) {
    for (int k = 1; k < kHistory; k++) s.history[k - 1] = s.history[k];
    s.historyCount--;
    s.first ^= 1;
  }
  s.history[s.historyCount++] = static_cast<uint8_t>(slot);
  s.mover ^= 1;
  s.selected = -1;
  return Change::Move;
}

inline bool canUndo(const State& s) { return s.phase == Phase::Playing; }

// The last swap taken back: the cards go back, and so does the turn. Before the first swap, the
// colours are asked again, in case a player tapped the wrong one. (After 200 swaps the oldest are
// gone, and that reaches the question with later cards; no game runs that long.)
inline Change undo(State& s) {
  if (!canUndo(s)) return Change::None;
  if (s.historyCount == 0) {
    s.phase = Phase::Choosing;
    s.red = 0;
    s.mover = 0;
    s.first = 0;
    s.selected = -1;
    return Change::Move;
  }
  const int slot = s.history[--s.historyCount];
  s.mover ^= 1;
  const uint8_t card = s.hand[s.mover][slot];
  s.hand[s.mover][slot] = s.common;
  s.common = card;
  s.selected = -1;
  return Change::Move;
}

// END: back to the start screen, to deal again.
inline Change endGame(State& s) {
  if (s.phase == Phase::Start) return Change::None;
  s = State{};
  return Change::NewGame;
}

}  // namespace senseiduel
