#include "slitherlink_rules.h"

#include <cstring>

#include "slitherlink_bank.h"

// Copied from davozola's CrossPlay fork (src/apps_local/logic/LogicCore.cpp; MIT,
// LICENSE-davozola-crossplay.txt): the Slitherlink part unchanged, and boardOf() with the other three
// games' tables taken out.
namespace slitherlink {

namespace {

constexpr int kGridSides[kSizes] = {6, 8, 10};

const char* const* tableOf(const int size) {
  static const char* const* const kTables[kSizes] = {kSlither6, kSlither8, kSlither10};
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

// ---------------- Slitherlink ----------------

void Slither::load(const Board& board) {
  b = board;
  std::memset(hz, 0, sizeof(hz));
  std::memset(vt, 0, sizeof(vt));
}

void Slither::cycleH(const int x, const int y) {
  if (x < 0 || x >= b.w || y < 0 || y > b.h) return;
  uint8_t& e = hz[y * b.w + x];
  e = static_cast<uint8_t>((e + 1) % 3);
}

void Slither::cycleV(const int x, const int y) {
  if (x < 0 || x > b.w || y < 0 || y >= b.h) return;
  uint8_t& e = vt[y * (b.w + 1) + x];
  e = static_cast<uint8_t>((e + 1) % 3);
}

int Slither::linesAround(const int x, const int y) const {
  return (hz[y * b.w + x] == Line) + (hz[(y + 1) * b.w + x] == Line) + (vt[y * (b.w + 1) + x] == Line) +
         (vt[y * (b.w + 1) + x + 1] == Line);
}

bool Slither::solved() const {
  for (int y = 0; y < b.h; ++y) {
    for (int x = 0; x < b.w; ++x) {
      const char ch = b.at(x, y);
      if (ch != '.' && linesAround(x, y) != ch - '0') return false;
    }
  }
  // Every dot has no line or two, and the lines are one ring: walking from any
  // dot on the loop reaches every dot that is on a line.
  const int vw = b.w + 1;
  auto degree = [&](const int vx, const int vy) {
    int d = 0;
    if (vx > 0 && hz[vy * b.w + vx - 1] == Line) ++d;
    if (vx < b.w && hz[vy * b.w + vx] == Line) ++d;
    if (vy > 0 && vt[(vy - 1) * vw + vx] == Line) ++d;
    if (vy < b.h && vt[vy * vw + vx] == Line) ++d;
    return d;
  };
  int onLoop = 0;
  int start = -1;
  for (int vy = 0; vy <= b.h; ++vy) {
    for (int vx = 0; vx <= b.w; ++vx) {
      const int d = degree(vx, vy);
      if (d != 0 && d != 2) return false;
      if (d == 2) {
        ++onLoop;
        if (start < 0) start = vy * vw + vx;
      }
    }
  }
  if (start < 0) return false;
  bool seen[(kMaxSide + 1) * (kMaxSide + 1)] = {};
  int stack[(kMaxSide + 1) * (kMaxSide + 1)];
  int top = 0;
  int reached = 0;
  stack[top++] = start;
  seen[start] = true;
  while (top > 0) {
    const int v = stack[--top];
    ++reached;
    const int vx = v % vw;
    const int vy = v / vw;
    const int next[4] = {
        vx > 0 && hz[vy * b.w + vx - 1] == Line ? v - 1 : -1,
        vx < b.w && hz[vy * b.w + vx] == Line ? v + 1 : -1,
        vy > 0 && vt[(vy - 1) * vw + vx] == Line ? v - vw : -1,
        vy < b.h && vt[vy * vw + vx] == Line ? v + vw : -1,
    };
    for (const int n : next) {
      if (n >= 0 && !seen[n]) {
        seen[n] = true;
        stack[top++] = n;
      }
    }
  }
  return reached == onLoop;
}

int Slither::save(uint8_t* out, const int cap) const {
  const int nh = (b.h + 1) * b.w;
  const int nv = b.h * (b.w + 1);
  if (cap < nh + nv) return 0;
  std::memcpy(out, hz, static_cast<size_t>(nh));
  std::memcpy(out + nh, vt, static_cast<size_t>(nv));
  return nh + nv;
}

bool Slither::restore(const uint8_t* in, const int len) {
  const int nh = (b.h + 1) * b.w;
  const int nv = b.h * (b.w + 1);
  if (len != nh + nv) return false;
  for (int i = 0; i < len; ++i) {
    if (in[i] > Cross) return false;
  }
  std::memcpy(hz, in, static_cast<size_t>(nh));
  std::memcpy(vt, in + nh, static_cast<size_t>(nv));
  return true;
}

}  // namespace slitherlink
