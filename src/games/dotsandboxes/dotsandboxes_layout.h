#pragma once

#include "dotsandboxes_rules.h"

// Where Dots and Boxes' pieces sit on the 480 x 800 portrait screen, with no screen
// code, so the draw code and the taps read the same numbers.
namespace boxes {

struct Rect {
  int x, y, w, h;
  bool contains(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

namespace layout {

constexpr int kScreenWidth = 480;
constexpr int kContentTop = 108;  // ui::CONTENT_TOP
constexpr int kSide = 16;
constexpr int kBodyWidth = kScreenWidth - 2 * kSide;
constexpr int kGap = 12;
constexpr int kPillHeight = 52;  // ui::PILL_HEIGHT
constexpr int kBottom = 800 - 16;
constexpr int kPillTop = kBottom - kPillHeight;

// --- The menu: the record, the three choices, the rule, then PLAY at the bottom ---

constexpr int kRowMargin = 12;  // ui::MARGIN, where ui::drawRow() puts a row
constexpr int kRowHeight = 62;  // ui::ROW_HEIGHT
constexpr int kRowGap = 4;      // ui::ROW_GAP
constexpr int kRecordHeight = 26;
constexpr int kRecordRuleTop = kContentTop + kRecordHeight + 6;
constexpr int kChoicesTop = kRecordRuleTop + 3 + 16;
constexpr int kChoices = 3;
constexpr int kRuleTop = kChoicesTop + kChoices * (kRowHeight + kRowGap) + 12;

inline Rect choiceRow(int i) {
  return {kRowMargin, kChoicesTop + i * (kRowHeight + kRowGap), kScreenWidth - 2 * kRowMargin, kRowHeight};
}
// PLAY alone, or RESUME above NEW GAME, anchored at the bottom.
inline Rect lowerRow() { return {kRowMargin, kBottom - kRowHeight, kScreenWidth - 2 * kRowMargin, kRowHeight}; }
inline Rect upperRow() {
  return {kRowMargin, kBottom - 2 * kRowHeight - kRowGap, kScreenWidth - 2 * kRowMargin, kRowHeight};
}

// PLAY NEARBY, above PLAY, or above RESUME and NEW GAME; a notice above it says why
// the radio didn't start.
inline Rect nearbyRow(bool resumeShown) {
  const int rowsBelow = resumeShown ? 2 : 1;
  return {kRowMargin, kBottom - (rowsBelow + 1) * kRowHeight - rowsBelow * kRowGap, kScreenWidth - 2 * kRowMargin,
          kRowHeight};
}
constexpr int kNoticeHeight = 26;

// --- The board: the dots under the warning line, the score, the status, then UNDO and NEW GAME ---

constexpr int kDotRadius = 7;
constexpr int kDotMargin = 12;                          // room for the outer dots
constexpr int kRoom = kBodyWidth - 2 * kDotMargin;      // 424
constexpr int kRoomTop = kContentTop + 8 + kDotMargin;  // 128

struct Grid {
  int left, top, cell, side;
  int span() const { return cell * side; }
  int dotX(int col) const { return left + col * cell; }
  int dotY(int row) const { return top + row * cell; }

  // The middle of a line, numbered as the rules number them: the rows across first,
  // then the uprights.
  void lineMiddle(int line, int& x, int& y) const {
    const int across = (side + 1) * side;
    if (line < across) {
      x = dotX(line % side) + cell / 2;
      y = dotY(line / side);
    } else {
      const int k = line - across;
      x = dotX(k % (side + 1));
      y = dotY(k / (side + 1)) + cell / 2;
    }
  }

  // The undrawn line whose middle is nearest a point, within a little over half a
  // square, as the source finds it; -1 for none.
  int lineAt(const Board& board, int x, int y) const {
    int best = -1;
    long bestD = static_cast<long>(cell) * cell * 3 / 10;
    for (int line = 0; line < board.lines(); ++line) {
      if (board.line[line]) continue;
      int mx = 0;
      int my = 0;
      lineMiddle(line, mx, my);
      const long d = static_cast<long>(x - mx) * (x - mx) + static_cast<long>(y - my) * (y - my);
      if (d < bestD) {
        bestD = d;
        best = line;
      }
    }
    return best;
  }
};

// 106 px squares for 4 by 4, down to 70 for 6 by 6, centred in the same room.
inline Grid grid(int side) {
  const int cell = kRoom / side;
  const int span = cell * side;
  return {(kScreenWidth - span) / 2, kRoomTop + (kRoom - span) / 2, cell, side};
}

constexpr int kGridBottom = kRoomTop + kRoom + kDotMargin;  // 564
constexpr int kStatusTop = kPillTop - kGap - kPillHeight;   // 668
constexpr int kScoreTop = kGridBottom + 12;                 // 576
constexpr int kScoreHeight = 56;
constexpr int kHalfWidth = (kBodyWidth - kGap) / 2;

inline Rect scoreHalf(int i) { return {kSide + i * (kHalfWidth + kGap), kScoreTop, kHalfWidth, kScoreHeight}; }
inline Rect statusBox() { return {kSide, kStatusTop, kBodyWidth, kPillHeight}; }
inline Rect undoPill() { return {kSide, kPillTop, kHalfWidth, kPillHeight}; }
inline Rect newGamePill() { return {kSide + kHalfWidth + kGap, kPillTop, kHalfWidth, kPillHeight}; }

}  // namespace layout
}  // namespace boxes
