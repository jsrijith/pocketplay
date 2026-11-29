#pragma once

#include <algorithm>
#include <vector>

#include "hashi_rules.h"

// The solver of touch-licorice-apps' apps/hashi/make_bank.py (MIT, LICENSE-licorice.txt beside the
// game), translated for the test: counting solutions, and solving by reasoning up to a level.
//   level 1  bounds: an island needs N more bridges and its neighbours can take at most so many;
//   level 2  isolation: no bridge may close off a finished group from the rest;
//   level 3  one step of trial: a value that leads to a contradiction under levels 1-2 is out.
namespace hashisolve {

using hashi::Puzzle;
using Values = std::vector<int>;

struct Graph {
  int m = 0;                          // islands
  std::vector<int> need;              // per island
  std::vector<int> ea, eb;            // per edge, island indices
  std::vector<std::vector<int>> inc;  // per island, its edges
  std::vector<std::vector<int>> cross;
};

inline Graph graphOf(const Puzzle& p) {
  Graph g;
  g.m = p.islandCount;
  int index[hashi::kMaxCells];
  for (int k = 0; k < p.islandCount; k++) {
    index[p.islands[k]] = k;
    g.need.push_back(p.need[p.islands[k]]);
  }
  g.inc.resize(g.m);
  for (int e = 0; e < p.edgeCount; e++) {
    g.ea.push_back(index[p.edges[e].a]);
    g.eb.push_back(index[p.edges[e].b]);
    g.inc[index[p.edges[e].a]].push_back(e);
    g.inc[index[p.edges[e].b]].push_back(e);
    g.cross.emplace_back(p.cross[e], p.cross[e] + p.crossCount[e]);
  }
  return g;
}

inline int sumOf(const Values& v, const std::vector<int>& ks) {
  int s = 0;
  for (int k : ks) s += v[k];
  return s;
}

// 1 narrowed, 0 not, -1 a contradiction (a closed group already).
inline int isolation(const Graph& g, Values& lo, Values& hi) {
  std::vector<int> parent(g.m);
  for (int i = 0; i < g.m; i++) parent[i] = i;
  auto find = [&](int x) {
    while (parent[x] != x) {
      parent[x] = parent[parent[x]];
      x = parent[x];
    }
    return x;
  };
  const int edges = static_cast<int>(g.ea.size());
  for (int k = 0; k < edges; k++) {
    if (lo[k] > 0) parent[find(g.ea[k])] = find(g.eb[k]);
  }
  std::vector<std::vector<int>> groups(g.m);
  int groupCount = 0;
  for (int i = 0; i < g.m; i++) {
    if (groups[find(i)].empty()) groupCount++;
    groups[find(i)].push_back(i);
  }
  if (groupCount == 1) return 0;
  for (const auto& grp : groups) {
    if (grp.empty()) continue;
    bool full = true;
    for (int i : grp) full = full && sumOf(lo, g.inc[i]) == g.need[i];
    if (full) return -1;
  }
  int changed = 0;
  for (int k = 0; k < edges; k++) {
    if (hi[k] <= lo[k] || find(g.ea[k]) == find(g.eb[k])) continue;
    const auto& gi = groups[find(g.ea[k])];
    const auto& gj = groups[find(g.eb[k])];
    for (int v = hi[k]; v > lo[k]; v--) {
      int room = 0;
      for (const auto* grp : {&gi, &gj}) {
        for (int x : *grp) room += g.need[x] - sumOf(lo, g.inc[x]);
      }
      if (room == 2 * (v - lo[k]) && static_cast<int>(gi.size() + gj.size()) < g.m) {
        hi[k] = v - 1;
        changed = 1;
      } else {
        break;
      }
    }
  }
  return changed;
}

inline bool propagate(const Graph& g, Values& lo, Values& hi, int level) {
  const int edges = static_cast<int>(g.ea.size());
  bool changed = true;
  while (changed) {
    changed = false;
    for (int k = 0; k < edges; k++) {
      if (lo[k] > hi[k]) return false;
      if (lo[k] > 0) {
        for (int x : g.cross[k]) {
          if (hi[x] > 0) {
            if (lo[x] > 0) return false;
            hi[x] = 0;
            changed = true;
          }
        }
      }
    }
    for (int i = 0; i < g.m; i++) {
      const int need = g.need[i];
      const int slo = sumOf(lo, g.inc[i]);
      const int shi = sumOf(hi, g.inc[i]);
      if (slo > need || shi < need) return false;
      for (int k : g.inc[i]) {
        const int nl = std::max(lo[k], need - (shi - hi[k]));
        const int nh = std::min(hi[k], need - (slo - lo[k]));
        if (nl != lo[k] || nh != hi[k]) {
          lo[k] = nl;
          hi[k] = nh;
          changed = true;
          if (nl > nh) return false;
        }
      }
    }
    if (level >= 2 && !changed) {
      const int r = isolation(g, lo, hi);
      if (r < 0) return false;
      changed = r > 0;
    }
  }
  return true;
}

inline bool connected(const Graph& g, const Values& val) {
  std::vector<std::vector<int>> adj(g.m);
  for (size_t k = 0; k < g.ea.size(); k++) {
    if (val[k]) {
      adj[g.ea[k]].push_back(g.eb[k]);
      adj[g.eb[k]].push_back(g.ea[k]);
    }
  }
  std::vector<bool> seen(g.m);
  std::vector<int> stack{0};
  seen[0] = true;
  int n = 1;
  while (!stack.empty()) {
    const int x = stack.back();
    stack.pop_back();
    for (int y : adj[x]) {
      if (!seen[y]) {
        seen[y] = true;
        n++;
        stack.push_back(y);
      }
    }
  }
  return n == g.m;
}

// True when reasoning up to `level` finishes the puzzle.
inline bool solveLogic(const Graph& g, int level) {
  const int edges = static_cast<int>(g.ea.size());
  Values lo(edges, 0), hi(edges, 2);
  if (!propagate(g, lo, hi, std::min(level, 2))) return false;
  while (level >= 3 && lo != hi) {
    bool progress = false;
    for (int k = 0; k < edges; k++) {
      if (lo[k] == hi[k]) continue;
      for (int v = lo[k]; v <= hi[k]; v++) {
        Values tl = lo, th = hi;
        tl[k] = th[k] = v;
        if (!propagate(g, tl, th, 2)) {
          if (v == lo[k]) {
            lo[k]++;
          } else if (v == hi[k]) {
            hi[k]--;
          } else {
            continue;
          }
          progress = true;
          if (!propagate(g, lo, hi, 2)) return false;
          break;
        }
      }
    }
    if (!progress) break;
  }
  return lo == hi && connected(g, lo);
}

// Up to `limit` solutions; each found is kept in `found` (the first is the one in edge order).
inline void search(const Graph& g, Values lo, Values hi, int limit, std::vector<Values>& found, bool firstOpen) {
  if (static_cast<int>(found.size()) >= limit) return;
  if (!propagate(g, lo, hi, 1)) return;
  const int edges = static_cast<int>(g.ea.size());
  int k = -1;
  for (int q = 0; q < edges; q++) {
    if (lo[q] == hi[q]) continue;
    if (k < 0 || (!firstOpen && hi[q] - lo[q] < hi[k] - lo[k])) k = q;
    if (firstOpen) break;
  }
  if (k < 0) {
    if (connected(g, lo)) found.push_back(lo);
    return;
  }
  for (int v = lo[k]; v <= hi[k]; v++) {
    Values tl = lo, th = hi;
    tl[k] = th[k] = v;
    search(g, tl, th, limit, found, firstOpen);
  }
}

inline int countSolutions(const Graph& g, int limit = 2) {
  std::vector<Values> found;
  const int edges = static_cast<int>(g.ea.size());
  search(g, Values(edges, 0), Values(edges, 2), limit, found, false);
  return static_cast<int>(found.size());
}

inline Values solution(const Graph& g) {
  std::vector<Values> found;
  const int edges = static_cast<int>(g.ea.size());
  search(g, Values(edges, 0), Values(edges, 2), 1, found, true);
  return found.empty() ? Values() : found[0];
}

}  // namespace hashisolve
