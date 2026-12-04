#pragma once

#include "codebreaker_rules.h"

// Where Code Breaker's rows, palette, buttons and menu rows sit on the 480 x 800 portrait screen,
// and what a tap lands on. One geometry for the drawing and the taps, with no screen code, so the
// taps can be tested off the device.
namespace codebreaker {

constexpr int kScreenWidth = 480;
constexpr int kScreenHeight = 800;
constexpr int kContentTop = 108;  // ui::CONTENT_TOP
constexpr int kMargin = 16;
constexpr int kGap = 12;
constexpr int kInnerWidth = kScreenWidth - 2 * kMargin;
constexpr int kPillHeight = 52;  // ui::PILL_HEIGHT
constexpr int kButtonTop = kScreenHeight - kMargin - kPillHeight;
constexpr int kHalfWidth = (kInnerWidth - kGap) / 2;
constexpr int kRightButtonLeft = kMargin + kInnerWidth - kHalfWidth;

// The board: the code's row, then a row a guess, the shapes to choose from, then CLEAR and GUESS.
constexpr int kPaletteHeight = 60;
constexpr int kPaletteGap = 8;
constexpr int kPaletteTop = kButtonTop - kGap - kPaletteHeight;
constexpr int kRowsBottom = kPaletteTop - kGap;
constexpr int kNumberWidth = 42;
constexpr int kSlotGap = 10;
constexpr int kFeedbackGap = 12;

struct Layout {
  int rowHeight = 0;
  int peg = 0;           // a shape's square
  int step = 0;          // from one slot to the next
  int left = 0;          // the row numbers
  int slotLeft = 0;      // the first slot
  int feedbackLeft = 0;  // the answer pegs
  int feedbackRadius = 0;
  int pegs = 0;
  int symbols = 0;
};

// The rows are as tall as the mode's rows (and the code's) allow, and the whole width of a row,
// from its number to its answer pegs, is centred.
inline Layout layoutFor(Mode mode) {
  const Rules r = rulesFor(mode);
  Layout l;
  l.pegs = r.pegs;
  l.symbols = r.symbols;
  l.rowHeight = (kRowsBottom - kContentTop) / (r.rows + 1);
  l.peg = l.rowHeight - 8;
  l.step = l.peg + kSlotGap;
  l.feedbackRadius = l.rowHeight / 5 < 4 ? 4 : l.rowHeight / 5;
  const int perRow = (r.pegs + 1) / 2;
  const int feedbackWidth = perRow * 3 * l.feedbackRadius;
  const int width = kNumberWidth + r.pegs * l.step - kSlotGap + kFeedbackGap + feedbackWidth;
  l.left = (kScreenWidth - width) / 2;
  l.slotLeft = l.left + kNumberWidth;
  l.feedbackLeft = l.slotLeft + r.pegs * l.step - kSlotGap + kFeedbackGap;
  return l;
}

// Row -1 is the code's, at the top; guesses count from 0 below it.
inline int rowTop(const Layout& l, int row) { return kContentTop + l.rowHeight * (row + 1); }
inline int slotX(const Layout& l, int slot) { return l.slotLeft + slot * l.step; }
inline int slotY(const Layout& l, int row) { return rowTop(l, row) + (l.rowHeight - l.peg) / 2; }

// The slot of the row being made under a point, with a little slop round each, or -1.
inline int slotAt(const Layout& l, int row, int x, int y) {
  const int top = slotY(l, row);
  if (y < top - 4 || y >= top + l.peg + 4) return -1;
  for (int i = 0; i < l.pegs; ++i) {
    const int left = slotX(l, i);
    if (x >= left - 4 && x < left + l.peg + 4) return i;
  }
  return -1;
}

inline int paletteWidth(const Layout& l) { return (kInnerWidth - kPaletteGap * (l.symbols - 1)) / l.symbols; }
inline int paletteX(const Layout& l, int symbol) { return kMargin + symbol * (paletteWidth(l) + kPaletteGap); }

// The shape in the palette under a point, or -1.
inline int paletteAt(const Layout& l, int x, int y) {
  if (y < kPaletteTop || y >= kPaletteTop + kPaletteHeight) return -1;
  const int w = paletteWidth(l);
  for (int i = 0; i < l.symbols; ++i) {
    const int left = paletteX(l, i);
    if (x >= left && x < left + w) return i;
  }
  return -1;
}

inline bool inBox(int x, int y, int left, int top, int width, int height) {
  return x >= left && x < left + width && y >= top && y < top + height;
}

// The board's two buttons: CLEAR and GUESS, or MENU and NEW GAME once the game is over.
inline bool onLeftButton(int x, int y) { return inBox(x, y, kMargin, kButtonTop, kHalfWidth, kPillHeight); }
inline bool onRightButton(int x, int y) { return inBox(x, y, kRightButtonLeft, kButtonTop, kHalfWidth, kPillHeight); }
inline bool onWideButton(int x, int y) { return inBox(x, y, kMargin, kButtonTop, kInnerWidth, kPillHeight); }

// The menu: a row a mode, with CONTINUE above them while a game is open, anchored above HOW TO
// PLAY at the bottom, so the modes never move.
constexpr int kMenuRowHeight = 62;  // ui::ROW_HEIGHT
constexpr int kMenuRowStep = kMenuRowHeight + 8;
constexpr int kMenuRowLeft = 12;  // ui::MARGIN, as drawRow() draws
constexpr int kMenuRowWidth = kScreenWidth - 2 * kMenuRowLeft;
constexpr int kMenuRows = kModeCount + 1;  // CONTINUE, then the modes
constexpr int kMenuFirstTop = kButtonTop - kGap - kMenuRows * kMenuRowStep + 8;

// Row 0 is CONTINUE, 1 + mode for a mode.
inline int menuRowTop(int row) { return kMenuFirstTop + row * kMenuRowStep; }

// The menu row under a point, or -1. CONTINUE answers only while it's drawn.
inline int menuRowAt(bool canContinue, int x, int y) {
  for (int row = canContinue ? 0 : 1; row < kMenuRows; ++row) {
    if (inBox(x, y, kMenuRowLeft, menuRowTop(row), kMenuRowWidth, kMenuRowHeight)) return row;
  }
  return -1;
}

}  // namespace codebreaker
