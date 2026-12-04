#pragma once

// Where Knight's Tour's board sits on the 480 x 800 portrait screen, and which square a tap lands
// on. One geometry for the drawing and the taps, with no screen code, so the taps can be tested
// off the device.
namespace knightstour {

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

// The square under a point, row * n + column, or -1 off the board.
inline int cellAt(const Layout& l, int x, int y) {
  if (x < l.left || y < l.top) return -1;
  const int cx = (x - l.left) / l.cell;
  const int cy = (y - l.top) / l.cell;
  if (cx >= l.n || cy >= l.n) return -1;
  return cy * l.n + cx;
}

}  // namespace knightstour
