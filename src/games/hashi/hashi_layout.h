#pragma once

#include "hashi_rules.h"

// Where Hashi's board sits on the 480 x 800 portrait screen, and which island or stretch of water
// a tap lands on. One geometry for the drawing and the taps, with no screen code, so the taps can
// be tested off the device. The hit areas are the source's (edge_at and island_at).
namespace hashi {

constexpr int kScreenWidth = 480;
constexpr int kStatusTop = 108;  // ui::CONTENT_TOP
constexpr int kStatusHeight = 40;
constexpr int kGridTop = kStatusTop + kStatusHeight + 12;
constexpr int kGridSide = 448;

struct Layout {
  int n = 0;
  int cell = 0;
  int left = 0;
  int top = kGridTop;
  int radius = 0;  // an island's
};

inline Layout layoutFor(int n) {
  Layout l;
  l.n = n;
  l.cell = kGridSide / n;
  l.left = (kScreenWidth - l.cell * n) / 2;
  // Islands fill more of a small cell, so the numbers stay clear of the ring on 11 x 11. The
  // source's 38% on the larger cells is 42% here, for this font's taller digits.
  l.radius = l.cell * (l.cell < 50 ? 45 : 42) / 100;
  return l;
}

inline int centerX(const Layout& l, int cell) { return l.left + (cell % l.n) * l.cell + l.cell / 2; }
inline int centerY(const Layout& l, int cell) { return l.top + (cell / l.n) * l.cell + l.cell / 2; }

// The island under a point, a little past its ring, or -1.
inline int islandAt(const Puzzle& p, const Layout& l, int x, int y) {
  const int reach = l.radius + 6;
  for (int k = 0; k < p.islandCount; k++) {
    const int dx = x - centerX(l, p.islands[k]);
    const int dy = y - centerY(l, p.islands[k]);
    if (dx * dx + dy * dy <= reach * reach) return p.islands[k];
  }
  return -1;
}

// The edge whose stretch of water holds the point, within half a cell of its line, or -1.
inline int edgeAt(const Puzzle& p, const Layout& l, int x, int y) {
  int best = -1;
  int bestDistance = l.cell;
  for (int e = 0; e < p.edgeCount; e++) {
    const Edge& ed = p.edges[e];
    const int ax = centerX(l, ed.a), ay = centerY(l, ed.a);
    const int bx = centerX(l, ed.b), by = centerY(l, ed.b);
    int d = -1;
    if (ed.across && x > ax + l.radius / 2 && x < bx - l.radius / 2) d = y > ay ? y - ay : ay - y;
    if (!ed.across && y > ay + l.radius / 2 && y < by - l.radius / 2) d = x > ax ? x - ax : ax - x;
    if (d >= 0 && d < l.cell / 2 && d < bestDistance) {
      best = e;
      bestDistance = d;
    }
  }
  return best;
}

}  // namespace hashi
