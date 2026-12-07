#pragma once

#include <cstdint>

#include "patchworkdoodle_cards.h"

// The decks, the eight cards on the table and the marker. Two rows of four, counted in reading
// order: a roll moves the marker that many cards on, skipping empty places and wrapping from the
// eighth to the first, and the card it lands on is the one everyone draws. No screen or card, so
// it can be tested off the device.
namespace patchworkdoodle {

constexpr int kSlots = 8;
constexpr int kNewPerRound = 6;  // rounds 2 and 3 keep the last round's two cards
constexpr int kRounds = 3;
constexpr uint8_t kEmpty = 0xFF;
constexpr int8_t kBeforeFirst = -1;

struct Deck {
  uint32_t seed = 1;  // never 0: xorshift never leaves 0
  uint8_t drawn = 0;  // cards turned over so far
};

enum class Phase : uint8_t { Starter, Play };

struct State {
  Phase phase = Phase::Starter;
  Deck starter;
  Deck play;
  uint8_t round = 0;  // 1..3 in play, 0 before
  uint8_t slots[kSlots] = {kEmpty, kEmpty, kEmpty, kEmpty, kEmpty, kEmpty, kEmpty, kEmpty};
  int8_t marker = kBeforeFirst;  // the place the marker is in, or before the first card
  bool picked = false;           // the marker's card is the one to draw, until REMOVE
  uint8_t die = 0;               // the last roll, 1..3, or 0 before one this round
};

// What an action changed, so the screen knows how much to refresh.
enum class Change { None, Redraw, Full };

inline Deck shuffled(uint32_t seed) {
  Deck deck;
  deck.seed = seed != 0 ? seed : 0x9E3779B9u;
  return deck;
}

// Fisher-Yates with xorshift32, so a seed always gives the same order. out holds count cards.
inline void order(const Deck& deck, int count, uint8_t* out) {
  for (int i = 0; i < count; i++) out[i] = static_cast<uint8_t>(i);
  uint32_t state = deck.seed;
  for (int i = count - 1; i > 0; i--) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    const int j = static_cast<int>(state % static_cast<uint32_t>(i + 1));
    const uint8_t swap = out[i];
    out[i] = out[j];
    out[j] = swap;
  }
}

inline int cardAt(const Deck& deck, int count, int n) {
  uint8_t cards[kPlayCount > kStarterCount ? kPlayCount : kStarterCount];
  order(deck, count, cards);
  return cards[n];
}

// The die has six faces, two each of 1, 2 and 3. Takes 32 random bits and gives the face's
// number, or 0 for bits that would favour some faces: the caller draws again, so every face is
// equally likely.
inline int dieFace(uint32_t bits) {
  constexpr uint32_t kLimit = 0xFFFFFFFFu - (0xFFFFFFFFu % 6u) - 1u;  // a multiple of 6, less one
  if (bits > kLimit) return 0;
  return static_cast<int>(bits % 6u) / 2 + 1;
}

inline int cardsOnTable(const State& s) {
  int n = 0;
  for (uint8_t card : s.slots) {
    if (card != kEmpty) n++;
  }
  return n;
}

// Rounds 1 and 2 end with two cards left, round 3 with three.
inline int roundEndsAt(int round) { return round >= kRounds ? 3 : 2; }

inline bool roundOver(const State& s) {
  return s.phase == Phase::Play && !s.picked && cardsOnTable(s) <= roundEndsAt(s.round);
}
inline bool gameOver(const State& s) { return roundOver(s) && s.round >= kRounds; }
inline bool starterEmpty(const State& s) { return s.starter.drawn >= kStarterCount; }

// The starter card on show, or -1 before the first deal.
inline int starterCard(const State& s) {
  if (s.starter.drawn == 0) return -1;
  return cardAt(s.starter, kStarterCount, s.starter.drawn - 1);
}

// The card picked by the last roll, or -1.
inline int pickedSlot(const State& s) { return s.picked ? s.marker : -1; }

inline Change newGame(State& s, uint32_t starterSeed, uint32_t playSeed) {
  s = State{};
  s.starter = shuffled(starterSeed);
  s.play = shuffled(playSeed);
  return Change::Full;
}

inline Change deal(State& s) {
  if (s.phase != Phase::Starter || starterEmpty(s)) return Change::None;
  s.starter.drawn++;
  return Change::Redraw;
}

// Puts every starter card back in a new order, for a new set of players.
inline Change shuffleStarter(State& s, uint32_t seed) {
  if (s.phase != Phase::Starter || s.starter.drawn == 0) return Change::None;
  s.starter = shuffled(seed);
  return Change::Redraw;
}

// Fills the places from `from` on with the next cards of the play deck, the marker back before
// the first card.
inline void fill(State& s, int from) {
  uint8_t cards[kPlayCount];
  order(s.play, kPlayCount, cards);
  for (int i = from; i < kSlots; i++) s.slots[i] = cards[s.play.drawn++];
  s.marker = kBeforeFirst;
  s.picked = false;
  s.die = 0;
}

inline Change startPlay(State& s) {
  if (s.phase != Phase::Starter) return Change::None;
  s.phase = Phase::Play;
  s.round = 1;
  fill(s, 0);
  return Change::Full;
}

// Rolls with a face from dieFace() and moves the marker that many cards on.
inline Change roll(State& s, int face) {
  if (s.phase != Phase::Play || s.picked || roundOver(s) || face < 1 || face > 3) return Change::None;
  int at = s.marker;
  for (int step = 0; step < face; step++) {
    do {
      at = (at + 1) % kSlots;
    } while (s.slots[at] == kEmpty);
  }
  s.marker = static_cast<int8_t>(at);
  s.picked = true;
  s.die = static_cast<uint8_t>(face);
  return Change::Redraw;
}

// Takes the picked card off the table. The marker stays in its place, where the next count starts.
inline Change remove(State& s) {
  if (s.phase != Phase::Play || !s.picked) return Change::None;
  s.slots[s.marker] = kEmpty;
  s.picked = false;
  return gameOver(s) ? Change::Full : Change::Redraw;
}

// The cards left move to the first places, in order, and six new ones fill the rest.
inline Change nextRound(State& s) {
  if (!roundOver(s) || s.round >= kRounds) return Change::None;
  int kept = 0;
  for (int i = 0; i < kSlots; i++) {
    if (s.slots[i] != kEmpty) s.slots[kept++] = s.slots[i];
  }
  for (int i = kept; i < kSlots; i++) s.slots[i] = kEmpty;
  s.round++;
  fill(s, kSlots - kNewPerRound);
  return Change::Full;
}

}  // namespace patchworkdoodle
