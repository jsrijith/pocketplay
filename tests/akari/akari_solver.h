#pragma once

// The Akari solver of davozola's CrossPlay fork (tools_local/logic/logic_solvers.h; MIT,
// src/games/akari/LICENSE-davozola-crossplay.txt), for the PC tests only, copied unchanged apart
// from the other three puzzles' solvers being left out. It counts solutions up to a limit and hands
// back the first, so "exactly one" is a number rather than a hope.
//
// A puzzle is a w x h grid of characters: '.' white, '#' black, '0'..'4' black with a count.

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

// ---------------- Akari ----------------
inline bool akariWhite(char ch) { return ch == '.'; }

// `out` gets '1' where a bulb stands. With `rng`, branches are tried in a
// random order, which is how the generator finds a lighting to number.
inline int akari(const P& p, std::string* out, int limit = 2, std::mt19937* rng = nullptr) {
  const int n = p.w * p.h;
  std::vector<std::vector<int>> vis(n);
  for (int y = 0; y < p.h; ++y)
    for (int x = 0; x < p.w; ++x) {
      if (!akariWhite(p.at(x, y))) continue;
      static const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
      for (int d = 0; d < 4; ++d) {
        int nx = x + dx[d], ny = y + dy[d];
        while (nx >= 0 && ny >= 0 && nx < p.w && ny < p.h && akariWhite(p.at(nx, ny))) {
          vis[y * p.w + x].push_back(ny * p.w + nx);
          nx += dx[d];
          ny += dy[d];
        }
      }
    }
  auto neighbours = [&](int i) {
    std::vector<int> v;
    const int x = i % p.w, y = i / p.w;
    if (x > 0 && akariWhite(p.at(x - 1, y))) v.push_back(i - 1);
    if (x + 1 < p.w && akariWhite(p.at(x + 1, y))) v.push_back(i + 1);
    if (y > 0 && akariWhite(p.at(x, y - 1))) v.push_back(i - p.w);
    if (y + 1 < p.h && akariWhite(p.at(x, y + 1))) v.push_back(i + p.w);
    return v;
  };
  int found = 0;
  // 0 unknown, 1 bulb, 2 no bulb
  std::function<bool(std::vector<int8_t>&)> propagate = [&](std::vector<int8_t>& s) {
    bool changed = true;
    while (changed) {
      changed = false;
      for (int i = 0; i < n; ++i) {
        const char ch = p.c[i];
        if (akariWhite(ch)) {
          if (s[i] == 1) {
            for (int v : vis[i]) {
              if (s[v] == 1) return false;
              if (s[v] == 0) {
                s[v] = 2;
                changed = true;
              }
            }
          }
          bool lit = s[i] == 1;
          for (int v : vis[i]) lit = lit || s[v] == 1;
          if (!lit) {
            int cands = s[i] == 0, last = s[i] == 0 ? i : -1;
            for (int v : vis[i])
              if (s[v] == 0) {
                ++cands;
                last = v;
              }
            if (cands == 0) return false;
            if (cands == 1) {
              s[last] = 1;
              changed = true;
            }
          }
        } else if (ch >= '0' && ch <= '4') {
          const int want = ch - '0';
          int b = 0, u = 0;
          const auto nb = neighbours(i);
          for (int v : nb) {
            b += s[v] == 1;
            u += s[v] == 0;
          }
          if (b > want || b + u < want) return false;
          if (u > 0 && (b == want || b + u == want)) {
            for (int v : nb)
              if (s[v] == 0) s[v] = b == want ? 2 : 1;
            changed = true;
          }
        }
      }
    }
    return true;
  };
  std::function<void(std::vector<int8_t>)> go = [&](std::vector<int8_t> s) {
    if (found >= limit || !propagate(s)) return;
    int pick = -1;
    for (int i = 0; i < n; ++i)
      if (akariWhite(p.c[i]) && s[i] == 0) {
        pick = i;
        break;
      }
    if (pick < 0) {
      if (found == 0 && out) {
        out->assign(n, '0');
        for (int i = 0; i < n; ++i)
          if (s[i] == 1) (*out)[i] = '1';
      }
      ++found;
      return;
    }
    int first = 1;
    if (rng) first = ((*rng)() & 3) == 0 ? 1 : 2;
    for (int k = 0; k < 2; ++k) {
      std::vector<int8_t> t = s;
      t[pick] = static_cast<int8_t>(k == 0 ? first : 3 - first);
      go(t);
      if (found >= limit) return;
    }
  };
  go(std::vector<int8_t>(n, 0));
  return found;
}

}  // namespace logicsolve
