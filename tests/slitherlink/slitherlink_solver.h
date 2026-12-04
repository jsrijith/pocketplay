#pragma once

// The Slitherlink solver of davozola's CrossPlay fork (tools_local/logic/logic_solvers.h; MIT,
// src/games/slitherlink/LICENSE-davozola-crossplay.txt), for the PC tests only, copied unchanged
// apart from the other three puzzles' solvers being left out. It counts solutions up to a limit and
// hands back the first, so "exactly one" is a number rather than a hope.
//
// A puzzle is a w x h grid of characters: '.' no clue, '0'..'3' lines around the cell.

#include <cstdint>
#include <functional>
#include <random>
#include <string>
#include <vector>

namespace logicsolve {

struct P {
  int w = 0, h = 0;
  std::string c;
  char at(int x, int y) const { return c[y * w + x]; }
};

// ---------------- Slitherlink ----------------
// Solved over cells: the loop is the edge of a set of "inside" cells that is
// connected, whose outside reaches the border, and that never touches itself
// corner to corner. `out` gets '1' for inside.
inline bool slitherShapeOk(int w, int h, const std::string& in) {
  // No 2x2 checkerboard, inside connected, outside connected to the border.
  for (int y = 0; y + 1 < h; ++y)
    for (int x = 0; x + 1 < w; ++x) {
      const char a = in[y * w + x], b = in[y * w + x + 1], c = in[(y + 1) * w + x], d = in[(y + 1) * w + x + 1];
      if (a == d && b == c && a != b) return false;
    }
  auto flood = [&](char want, bool fromBorder) {
    std::vector<char> seen(w * h, 0);
    std::vector<int> stack;
    int total = 0;
    for (int i = 0; i < w * h; ++i) total += in[i] == want;
    if (total == 0) return !fromBorder ? false : true;
    for (int i = 0; i < w * h; ++i) {
      if (in[i] != want) continue;
      const int x = i % w, y = i / w;
      if (fromBorder && !(x == 0 || y == 0 || x == w - 1 || y == h - 1)) continue;
      seen[i] = 1;
      stack.push_back(i);
      if (!fromBorder) break;
    }
    int got = 0;
    while (!stack.empty()) {
      const int i = stack.back();
      stack.pop_back();
      ++got;
      const int x = i % w, y = i / w;
      const int nb[4] = {x > 0 ? i - 1 : -1, x + 1 < w ? i + 1 : -1, y > 0 ? i - w : -1, y + 1 < h ? i + w : -1};
      for (int v : nb)
        if (v >= 0 && !seen[v] && in[v] == want) {
          seen[v] = 1;
          stack.push_back(v);
        }
    }
    return got == total;
  };
  return flood('1', false) && flood('0', true);
}

inline int slitherClue(int w, int h, const std::string& in, int x, int y) {
  const char me = in[y * w + x];
  int n = 0;
  n += (x > 0 ? in[y * w + x - 1] : '0') != me;
  n += (x + 1 < w ? in[y * w + x + 1] : '0') != me;
  n += (y > 0 ? in[(y - 1) * w + x] : '0') != me;
  n += (y + 1 < h ? in[(y + 1) * w + x] : '0') != me;
  return n;
}

inline int slither(const P& p, std::string* out, int limit = 2, long budget = 3000000) {
  const int w = p.w, h = p.h;
  std::string in(w * h, '0');
  int found = 0;
  long nodes = 0;
  auto clueOk = [&](int x, int y) {
    const char ch = p.at(x, y);
    return ch == '.' || slitherClue(w, h, in, x, y) == ch - '0';
  };
  std::function<void(int)> go = [&](int i) {
    if (found >= limit || ++nodes > budget) return;
    if (i == w * h) {
      for (int x = 0; x < w; ++x)
        if (!clueOk(x, h - 1)) return;
      if (!slitherShapeOk(w, h, in)) return;
      if (found == 0 && out) *out = in;
      ++found;
      return;
    }
    const int x = i % w, y = i / w;
    for (char v = '0'; v <= '1'; ++v) {
      in[i] = v;
      bool ok = true;
      if (x > 0 && y > 0) {
        const char a = in[i - w - 1], b = in[i - w], c = in[i - 1];
        if (a == v && b == c && a != b) ok = false;
      }
      // The cell above-left has all four neighbours now; so does the one
      // above once the row's last cell is placed.
      if (ok && y > 0 && x > 0 && !clueOk(x - 1, y - 1)) ok = false;
      if (ok && y > 0 && x == w - 1 && !clueOk(x, y - 1)) ok = false;
      if (ok) go(i + 1);
      if (found >= limit) break;
    }
    in[i] = '0';
  };
  go(0);
  return nodes > budget ? limit : found;
}

}  // namespace logicsolve
