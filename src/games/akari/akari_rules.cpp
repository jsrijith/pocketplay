#include "akari_rules.h"

#include <cstring>

#include "akari_bank.h"

// Copied from davozola's CrossPlay fork (src/apps_local/logic/LogicCore.cpp; MIT,
// LICENSE-davozola-crossplay.txt): the Akari part unchanged, and boardOf() with the other three
// games' tables taken out.
namespace akari {

namespace {

constexpr int kGridSides[kSizes] = {6, 8, 10};

const char* const* tableOf(const int size) {
  static const char* const* const kTables[kSizes] = {kAkari6, kAkari8, kAkari10};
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

// ---------------- Akari ----------------

void Akari::load(const Board& board) {
  b = board;
  std::memset(mark, 0, sizeof(mark));
}

void Akari::tap(const int x, const int y) {
  if (x < 0 || y < 0 || x >= b.w || y >= b.h || !white(x, y)) return;
  uint8_t& m = mark[y * b.w + x];
  m = static_cast<uint8_t>((m + 1) % 3);
}

namespace {
// True when a bulb stands somewhere along the four rays from (x, y), walls
// stopping each.
bool bulbInSight(const Akari& a, const int x, const int y) {
  static const int dx[4] = {1, -1, 0, 0};
  static const int dy[4] = {0, 0, 1, -1};
  for (int d = 0; d < 4; ++d) {
    int nx = x + dx[d];
    int ny = y + dy[d];
    while (nx >= 0 && ny >= 0 && nx < a.b.w && ny < a.b.h && a.white(nx, ny)) {
      if (a.mark[ny * a.b.w + nx] == Akari::Bulb) return true;
      nx += dx[d];
      ny += dy[d];
    }
  }
  return false;
}
}  // namespace

bool Akari::lit(const int x, const int y) const {
  return white(x, y) && (mark[y * b.w + x] == Bulb || bulbInSight(*this, x, y));
}

bool Akari::clash(const int x, const int y) const {
  return white(x, y) && mark[y * b.w + x] == Bulb && bulbInSight(*this, x, y);
}

int Akari::bulbsAround(const int x, const int y) const {
  int n = 0;
  if (x > 0 && mark[y * b.w + x - 1] == Bulb) ++n;
  if (x + 1 < b.w && mark[y * b.w + x + 1] == Bulb) ++n;
  if (y > 0 && mark[(y - 1) * b.w + x] == Bulb) ++n;
  if (y + 1 < b.h && mark[(y + 1) * b.w + x] == Bulb) ++n;
  return n;
}

bool Akari::solved() const {
  for (int y = 0; y < b.h; ++y) {
    for (int x = 0; x < b.w; ++x) {
      const char ch = b.at(x, y);
      if (ch == '.') {
        if (!lit(x, y) || clash(x, y)) return false;
      } else if (ch != '#' && bulbsAround(x, y) != ch - '0') {
        return false;
      }
    }
  }
  return true;
}

int Akari::save(uint8_t* out, const int cap) const {
  const int n = b.w * b.h;
  if (cap < n) return 0;
  std::memcpy(out, mark, static_cast<size_t>(n));
  return n;
}

bool Akari::restore(const uint8_t* in, const int len) {
  if (len != b.w * b.h) return false;
  for (int i = 0; i < len; ++i) {
    if (in[i] > Dot || (in[i] != Empty && b.cells[i] != '.')) return false;
  }
  std::memcpy(mark, in, static_cast<size_t>(len));
  return true;
}

}  // namespace akari
