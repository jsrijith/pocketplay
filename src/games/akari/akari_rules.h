#pragma once

// Akari's rules, copied from davozola's CrossPlay fork (src/apps_local/logic/LogicCore.h and .cpp;
// MIT, LICENSE-davozola-crossplay.txt) with only the Akari parts kept: that module also holds
// Slitherlink, Shikaku and Hashi, which are ported on their own. Freestanding, with no screen or
// card. The device never solves a board, it only says whether what has been drawn on it is right;
// every board has one solution, so "right" and "the answer" are the same thing.

#include <cstdint>

namespace akari {

constexpr int kMaxSide = 11;
constexpr int kMaxCells = kMaxSide * kMaxSide;
constexpr int kSizes = 3;

int sideOf(int sizeIndex);
int boardsPerSize();

struct Board {
  uint8_t w = 0;
  uint8_t h = 0;
  const char* cells = nullptr;
  char at(int x, int y) const { return cells[y * w + x]; }
};
Board boardOf(int sizeIndex, int number);

// ---- Akari: light every white cell; bulbs must not shine on each other; a
// numbered wall has that many bulbs against it.
struct Akari {
  enum : uint8_t { Empty = 0, Bulb = 1, Dot = 2 };
  Board b;
  uint8_t mark[kMaxCells] = {};

  void load(const Board& board);
  bool white(int x, int y) const { return b.at(x, y) == '.'; }
  void tap(int x, int y);
  bool lit(int x, int y) const;
  // True for a bulb another bulb can see.
  bool clash(int x, int y) const;
  int bulbsAround(int x, int y) const;
  bool solved() const;
  int save(uint8_t* out, int cap) const;
  bool restore(const uint8_t* in, int len);
};

}  // namespace akari
