#pragma once

// Slitherlink's rules, copied from davozola's CrossPlay fork (src/apps_local/logic/LogicCore.h and
// .cpp; MIT, LICENSE-davozola-crossplay.txt) with only the Slitherlink parts kept: that module also
// holds Shikaku, Akari and Hashi, which are ported on their own. Freestanding, with no screen or
// card. The device never solves a board, it only says whether what has been drawn on it is right;
// every board has one solution, so "right" and "the answer" are the same thing.

#include <cstdint>

namespace slitherlink {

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

// ---- Slitherlink: one closed loop along the dots; a number is how many of
// its cell's four sides the loop uses.
struct Slither {
  enum : uint8_t { None = 0, Line = 1, Cross = 2 };
  Board b;
  uint8_t hz[(kMaxSide + 1) * kMaxSide] = {};  // [y * w + x], y in 0..h
  uint8_t vt[kMaxSide * (kMaxSide + 1)] = {};  // [y * (w + 1) + x], x in 0..w

  void load(const Board& board);
  void cycleH(int x, int y);
  void cycleV(int x, int y);
  int linesAround(int x, int y) const;
  bool solved() const;
  int save(uint8_t* out, int cap) const;
  bool restore(const uint8_t* in, int len);
};

}  // namespace slitherlink
