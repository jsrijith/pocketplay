#pragma once

// Shikaku's rules, copied from davozola's CrossPlay fork (src/apps_local/logic/LogicCore.h and
// .cpp; MIT, LICENSE-davozola-crossplay.txt) with only the Shikaku parts kept: that module also
// holds Slitherlink, Akari and Hashi, which aren't ported. Freestanding, with no screen or card.
// The device never solves a board, it only says whether what has been drawn on it is right; every
// board has one solution, so "right" and "the answer" are the same thing.

#include <cstdint>

namespace shikaku {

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

// ---- Shikaku: cut the grid into rectangles, each holding one number, which
// is its area.
struct Shikaku {
  struct Rect {
    int8_t x, y, w, h;
  };
  Board b;
  Rect rects[kMaxCells] = {};
  int count = 0;
  int8_t anchorX = -1;  // the first corner tapped, waiting for the second
  int8_t anchorY = -1;

  void load(const Board& board);
  int rectAt(int x, int y) const;
  // First tap on a free cell sets a corner, the second closes the rectangle
  // (taking away any it lands on). A tap on a rectangle removes it.
  void tap(int x, int y);
  bool good(int rect) const;
  bool solved() const;
  int save(uint8_t* out, int cap) const;
  bool restore(const uint8_t* in, int len);
};

}  // namespace shikaku
