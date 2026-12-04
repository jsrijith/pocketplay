#pragma once

// Where Slitherlink's board sits on the 480 x 800 portrait screen, and which edge a tap lands on.
// One geometry for the drawing and the taps, with no screen code, so the taps can be tested off the
// device. The board's place is Shikaku's and Akari's.
namespace slitherlink {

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
};

inline Layout layoutFor(int n) {
  Layout l;
  l.n = n;
  l.cell = kGridSide / n;
  l.left = (kScreenWidth - l.cell * n) / 2;
  return l;
}

inline int absolute(int v) { return v < 0 ? -v : v; }

// The edge under a point, numbered as slitherlink_flow.h numbers them, or -1. As the source finds
// it: the nearest side of the square under the finger, within 0.36 of a square; the middle of a
// square is nobody's edge, and a tap up to 0.35 of a square outside the board still finds its
// outer edge. Worked in hundredths of a square, so it's whole pixels.
inline int edgeAt(const Layout& l, int x, int y) {
  const int px = x - l.left;  // from the board's corner
  const int py = y - l.top;
  const int side = l.n * l.cell;
  if (px * 100 < -35 * l.cell || py * 100 < -35 * l.cell) return -1;
  if ((px - side) * 100 > 35 * l.cell || (py - side) * 100 > 35 * l.cell) return -1;
  int cx = px < 0 ? 0 : px / l.cell;
  int cy = py < 0 ? 0 : py / l.cell;
  if (cx >= l.n) cx = l.n - 1;
  if (cy >= l.n) cy = l.n - 1;
  const int u = px - cx * l.cell;  // within the square, may run past it at the board's edge
  const int v = py - cy * l.cell;
  const int toLeft = absolute(u);
  const int toRight = absolute(l.cell - u);
  const int toTop = absolute(v);
  const int toBottom = absolute(l.cell - v);
  int best = toLeft;
  int which = 0;
  if (toRight < best) {
    best = toRight;
    which = 1;
  }
  if (toTop < best) {
    best = toTop;
    which = 2;
  }
  if (toBottom < best) {
    best = toBottom;
    which = 3;
  }
  if (best * 100 > 36 * l.cell) return -1;
  const int horizontal = (l.n + 1) * l.n;
  switch (which) {
    case 0:
      return horizontal + cy * (l.n + 1) + cx;
    case 1:
      return horizontal + cy * (l.n + 1) + cx + 1;
    case 2:
      return cy * l.n + cx;
    default:
      return (cy + 1) * l.n + cx;
  }
}

}  // namespace slitherlink
