#pragma once

// The Shikaku solver of davozola's CrossPlay fork (tools_local/logic/logic_solvers.h; MIT,
// src/games/shikaku/LICENSE-davozola-crossplay.txt), for the PC tests only, copied unchanged apart
// from the other three puzzles' solvers being left out. It counts solutions up to a limit and hands
// back the first, so "exactly one" is a number rather than a hope.
//
// A puzzle is a w x h grid of characters: '.' or a clue, the area as char('0' + n).

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace logicsolve {

struct P {
  int w = 0, h = 0;
  std::string c;
  char at(int x, int y) const { return c[y * w + x]; }
};

// ---------------- Shikaku ----------------
struct Rect {
  int x, y, w, h;
};

inline int shikaku(const P& p, std::vector<Rect>* out, int limit = 2) {
  struct Clue {
    int x, y, n;
    std::vector<Rect> cands;
  };
  std::vector<Clue> clues;
  for (int y = 0; y < p.h; ++y)
    for (int x = 0; x < p.w; ++x)
      if (p.at(x, y) != '.') clues.push_back({x, y, p.at(x, y) - '0', {}});
  for (auto& cl : clues) {
    for (int rw = 1; rw <= cl.n; ++rw) {
      if (cl.n % rw) continue;
      const int rh = cl.n / rw;
      for (int rx = cl.x - rw + 1; rx <= cl.x; ++rx)
        for (int ry = cl.y - rh + 1; ry <= cl.y; ++ry) {
          if (rx < 0 || ry < 0 || rx + rw > p.w || ry + rh > p.h) continue;
          int inside = 0;
          for (int y = ry; y < ry + rh; ++y)
            for (int x = rx; x < rx + rw; ++x) inside += p.at(x, y) != '.';
          if (inside == 1) cl.cands.push_back({rx, ry, rw, rh});
        }
    }
  }
  std::vector<int> owner(p.w * p.h, -1);
  std::vector<char> used(clues.size(), 0);
  std::vector<Rect> placed(clues.size());
  int found = 0;
  std::function<void()> go = [&]() {
    if (found >= limit) return;
    int cell = -1;
    for (int i = 0; i < p.w * p.h; ++i)
      if (owner[i] < 0) {
        cell = i;
        break;
      }
    if (cell < 0) {
      if (found == 0 && out) *out = placed;
      ++found;
      return;
    }
    const int cx = cell % p.w, cy = cell / p.w;
    for (size_t k = 0; k < clues.size(); ++k) {
      if (used[k]) continue;
      for (const Rect& r : clues[k].cands) {
        if (cx < r.x || cy < r.y || cx >= r.x + r.w || cy >= r.y + r.h) continue;
        bool free = true;
        for (int y = r.y; y < r.y + r.h && free; ++y)
          for (int x = r.x; x < r.x + r.w; ++x)
            if (owner[y * p.w + x] >= 0) {
              free = false;
              break;
            }
        if (!free) continue;
        for (int y = r.y; y < r.y + r.h; ++y)
          for (int x = r.x; x < r.x + r.w; ++x) owner[y * p.w + x] = static_cast<int>(k);
        used[k] = 1;
        placed[k] = r;
        go();
        used[k] = 0;
        for (int y = r.y; y < r.y + r.h; ++y)
          for (int x = r.x; x < r.x + r.w; ++x) owner[y * p.w + x] = -1;
        if (found >= limit) return;
      }
    }
  };
  go();
  return found;
}

}  // namespace logicsolve
