#include "shikaku_rules.h"

#include "shikaku_bank.h"

// Copied from davozola's CrossPlay fork (src/apps_local/logic/LogicCore.cpp; MIT,
// LICENSE-davozola-crossplay.txt): the Shikaku part unchanged, and boardOf() with the other three
// games' tables taken out.
namespace shikaku {

namespace {

constexpr int kGridSides[kSizes] = {6, 8, 10};

const char* const* tableOf(const int size) {
  static const char* const* const kTables[kSizes] = {kShikaku6, kShikaku8, kShikaku10};
  return kTables[size];
}

int clampSize(const int size) { return size < 0 ? 0 : (size >= kSizes ? kSizes - 1 : size); }

}  // namespace

int sideOf(const int sizeIndex) { return kGridSides[clampSize(sizeIndex)]; }

int boardsPerSize() { return kPerSize; }

Board boardOf(const int sizeIndex, int number) {
  const int size = clampSize(sizeIndex);
  if (number < 0) number = 0;
  if (number >= kPerSize) number = kPerSize - 1;
  Board board;
  board.w = board.h = static_cast<uint8_t>(sideOf(size));
  board.cells = tableOf(size)[number];
  return board;
}

// ---------------- Shikaku ----------------

void Shikaku::load(const Board& board) {
  b = board;
  count = 0;
  anchorX = anchorY = -1;
}

int Shikaku::rectAt(const int x, const int y) const {
  for (int i = 0; i < count; ++i) {
    const Rect& r = rects[i];
    if (x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h) return i;
  }
  return -1;
}

void Shikaku::tap(const int x, const int y) {
  if (x < 0 || y < 0 || x >= b.w || y >= b.h) return;
  if (anchorX < 0) {
    const int hit = rectAt(x, y);
    if (hit >= 0) {
      rects[hit] = rects[--count];
      return;
    }
    anchorX = static_cast<int8_t>(x);
    anchorY = static_cast<int8_t>(y);
    return;
  }
  Rect r;
  r.x = static_cast<int8_t>(x < anchorX ? x : anchorX);
  r.y = static_cast<int8_t>(y < anchorY ? y : anchorY);
  r.w = static_cast<int8_t>((x < anchorX ? anchorX - x : x - anchorX) + 1);
  r.h = static_cast<int8_t>((y < anchorY ? anchorY - y : y - anchorY) + 1);
  anchorX = anchorY = -1;
  for (int i = count - 1; i >= 0; --i) {
    const Rect& o = rects[i];
    const bool apart = o.x >= r.x + r.w || r.x >= o.x + o.w || o.y >= r.y + r.h || r.y >= o.y + o.h;
    if (!apart) rects[i] = rects[--count];
  }
  if (count < kMaxCells) rects[count++] = r;
}

bool Shikaku::good(const int rect) const {
  if (rect < 0 || rect >= count) return false;
  const Rect& r = rects[rect];
  int clues = 0;
  int value = 0;
  for (int y = r.y; y < r.y + r.h; ++y) {
    for (int x = r.x; x < r.x + r.w; ++x) {
      if (b.at(x, y) != '.') {
        ++clues;
        value = b.at(x, y) - '0';
      }
    }
  }
  return clues == 1 && value == r.w * r.h;
}

bool Shikaku::solved() const {
  int covered = 0;
  for (int i = 0; i < count; ++i) {
    if (!good(i)) return false;
    covered += rects[i].w * rects[i].h;
  }
  // tap() never lets two overlap, so covering the area is covering the grid.
  return covered == b.w * b.h;
}

int Shikaku::save(uint8_t* out, const int cap) const {
  if (cap < 1 + count * 4) return 0;
  out[0] = static_cast<uint8_t>(count);
  for (int i = 0; i < count; ++i) {
    out[1 + i * 4] = static_cast<uint8_t>(rects[i].x);
    out[2 + i * 4] = static_cast<uint8_t>(rects[i].y);
    out[3 + i * 4] = static_cast<uint8_t>(rects[i].w);
    out[4 + i * 4] = static_cast<uint8_t>(rects[i].h);
  }
  return 1 + count * 4;
}

bool Shikaku::restore(const uint8_t* in, const int len) {
  if (len < 1 || in[0] > kMaxCells || len != 1 + in[0] * 4) return false;
  count = 0;
  anchorX = anchorY = -1;
  for (int i = 0; i < in[0]; ++i) {
    const uint8_t* r = in + 1 + i * 4;
    if (r[2] == 0 || r[3] == 0 || r[0] + r[2] > b.w || r[1] + r[3] > b.h) {
      count = 0;
      return false;
    }
    // Through tap(), so a damaged file cannot plant overlapping rectangles.
    tap(r[0], r[1]);
    if (anchorX < 0) {
      count = 0;
      return false;
    }
    tap(r[0] + r[2] - 1, r[1] + r[3] - 1);
  }
  return true;
}

}  // namespace shikaku
