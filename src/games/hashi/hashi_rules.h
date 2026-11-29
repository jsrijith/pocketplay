#pragma once

#include <cstdint>
#include <cstring>

#include "hashi_bank.h"

// Hashi's rules, translated from touch-licorice-apps' apps/hashi/src/main.lua (MIT,
// LICENSE-licorice.txt), with no screen or card. Each island's number is how many bridges end
// there, two islands share one or two bridges at most, bridges run straight across the water and
// never cross, and in the end every island is reached from every other.
namespace hashi {

constexpr int kLevels = 3;
constexpr int kMaxSide = 11;
constexpr int kMaxCells = kMaxSide * kMaxSide;
// The banks hold at most 32 islands and 46 edges (checked in tests/hashi).
constexpr int kMaxIslands = 48;
constexpr int kMaxEdges = 64;
constexpr int kMaxCrossings = 16;

struct Level {
  const char* const* lines;
  int n;
  const char* label;  // the capsule's and the level page's row
};

inline const Level& level(int k) {
  static const Level kList[kLevels] = {
      {kEasy, 7, "EASY 7X7"},
      {kMedium, 9, "MEDIUM 9X9"},
      {kHard, 11, "HARD 11X11"},
  };
  return kList[k];
}

// A stretch of water between two islands in line, where bridges can go. a is above or left of b.
struct Edge {
  uint8_t a = 0;  // cells, row * n + column
  uint8_t b = 0;
  bool across = false;
};

struct Puzzle {
  int n = 0;
  uint8_t need[kMaxCells] = {};  // 0 for water, else the island's number
  uint8_t islands[kMaxIslands] = {};
  int islandCount = 0;
  Edge edges[kMaxEdges];
  int edgeCount = 0;
  // The edges each edge crosses.
  uint8_t cross[kMaxEdges][kMaxCrossings] = {};
  uint8_t crossCount[kMaxEdges] = {};
};

// A bank line -> the puzzle: its islands, and the edges between islands in line of sight, in the
// source's order (islands by cell, each one's edge to the right, then down). False for a line
// that isn't an n x n board of '.' and '1'-'8', or that has more than fits.
inline bool parse(const char* line, int n, Puzzle& p) {
  p = Puzzle{};
  if (line == nullptr || n < 4 || n > kMaxSide || static_cast<int>(std::strlen(line)) != n * n) return false;
  p.n = n;
  for (int i = 0; i < n * n; i++) {
    const char ch = line[i];
    if (ch == '.') continue;
    if (ch < '1' || ch > '8' || p.islandCount == kMaxIslands) return false;
    p.need[i] = static_cast<uint8_t>(ch - '0');
    p.islands[p.islandCount++] = static_cast<uint8_t>(i);
  }
  for (int k = 0; k < p.islandCount; k++) {
    const int i = p.islands[k];
    const int r = i / n;
    const int c = i % n;
    for (int dir = 0; dir < 2; dir++) {
      const int dr = dir == 0 ? 0 : 1;
      const int dc = dir == 0 ? 1 : 0;
      int rr = r + dr;
      int cc = c + dc;
      int gap = 0;
      while (rr < n && cc < n && p.need[rr * n + cc] == 0) {
        rr += dr;
        cc += dc;
        gap++;
      }
      if (rr < n && cc < n && gap > 0) {
        if (p.edgeCount == kMaxEdges) return false;
        Edge& e = p.edges[p.edgeCount++];
        e.a = static_cast<uint8_t>(i);
        e.b = static_cast<uint8_t>(rr * n + cc);
        e.across = dir == 0;
      }
    }
  }
  // The edges that cross each other: one across, one down, each passing between the other's ends.
  for (int e = 0; e < p.edgeCount; e++) {
    const Edge& x = p.edges[e];
    for (int f = 0; f < p.edgeCount; f++) {
      const Edge& y = p.edges[f];
      if (x.across == y.across) continue;
      const Edge& h = x.across ? x : y;
      const Edge& v = x.across ? y : x;
      const int hr = h.a / n, hc0 = h.a % n, hc1 = h.b % n;
      const int vc = v.a % n, vr0 = v.a / n, vr1 = v.b / n;
      if (vc > hc0 && vc < hc1 && hr > vr0 && hr < vr1) {
        if (p.crossCount[e] == kMaxCrossings) return false;
        p.cross[e][p.crossCount[e]++] = static_cast<uint8_t>(f);
      }
    }
  }
  return true;
}

// The edge between two islands, or -1 when they aren't in line with open water between.
inline int edgeBetween(const Puzzle& p, int i, int j) {
  for (int e = 0; e < p.edgeCount; e++) {
    if ((p.edges[e].a == i && p.edges[e].b == j) || (p.edges[e].a == j && p.edges[e].b == i)) return e;
  }
  return -1;
}

// The bridges on each edge: 0, 1 or 2.
struct Bridges {
  uint8_t count[kMaxEdges] = {};
};

inline int countAt(const Puzzle& p, const Bridges& br, int island) {
  int s = 0;
  for (int e = 0; e < p.edgeCount; e++) {
    if (p.edges[e].a == island || p.edges[e].b == island) s += br.count[e];
  }
  return s;
}

// True when a bridge already crosses where this edge's would go.
inline bool blocked(const Puzzle& p, const Bridges& br, int e) {
  for (int k = 0; k < p.crossCount[e]; k++) {
    if (br.count[p.cross[e][k]] > 0) return true;
  }
  return false;
}

inline bool allConnected(const Puzzle& p, const Bridges& br) {
  if (p.islandCount == 0) return false;
  bool seen[kMaxCells] = {};
  uint8_t stack[kMaxIslands];
  int top = 0;
  int reached = 1;
  seen[p.islands[0]] = true;
  stack[top++] = p.islands[0];
  while (top > 0) {
    const int x = stack[--top];
    for (int e = 0; e < p.edgeCount; e++) {
      if (br.count[e] == 0) continue;
      int y = -1;
      if (p.edges[e].a == x) y = p.edges[e].b;
      if (p.edges[e].b == x) y = p.edges[e].a;
      if (y < 0 || seen[y]) continue;
      seen[y] = true;
      reached++;
      stack[top++] = static_cast<uint8_t>(y);
    }
  }
  return reached == p.islandCount;
}

inline bool solved(const Puzzle& p, const Bridges& br) {
  for (int k = 0; k < p.islandCount; k++) {
    if (countAt(p, br, p.islands[k]) != p.need[p.islands[k]]) return false;
  }
  return allConnected(p, br);
}

}  // namespace hashi
