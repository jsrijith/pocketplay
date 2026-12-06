#pragma once

#include "core/graphics.h"
#include "fourqueens_rules.h"
#include "ui/ui.h"

// Where everything on Four Queens' screens sits. The drawing and the taps both read it,
// so a button answers exactly where it's drawn.
namespace fqlayout {

constexpr int SIDE = 16;
constexpr int BODY_WIDTH = SCREEN_WIDTH - 2 * SIDE;
constexpr int BOTTOM = SCREEN_HEIGHT - 16;
constexpr int PILL_TOP = BOTTOM - ui::PILL_HEIGHT;
constexpr int HALF_WIDTH = (BODY_WIDTH - ui::GAP) / 2;
constexpr int RIGHT_LEFT = SIDE + HALF_WIDTH + ui::GAP;

// The board: five 86 px squares fill the 448 px between the margins, inside a 9 px frame
// that starts under the warning line.
constexpr int CELL = 86;
constexpr int BOARD_SIDE = CELL * fourqueens::kSize;
constexpr int BOARD_LEFT = (SCREEN_WIDTH - BOARD_SIDE) / 2;
constexpr int BOARD_TOP = ui::CONTENT_TOP + ui::BOARD_FRAME;
constexpr int BOARD_BOTTOM = BOARD_TOP + BOARD_SIDE + ui::BOARD_FRAME;

// The status capsule under the board, and a caption line under that.
constexpr int STATUS_TOP = BOARD_BOTTOM + ui::GAP;
constexpr int STATUS_HEIGHT = ui::PILL_HEIGHT;
constexpr int CAPTION_TOP = STATUS_TOP + STATUS_HEIGHT + 8;
constexpr int CAPTION_HEIGHT = 26;

inline int squareLeft(int square) { return BOARD_LEFT + (square % fourqueens::kSize) * CELL; }
inline int squareTop(int square) { return BOARD_TOP + (square / fourqueens::kSize) * CELL; }

// The square under (x, y), or -1.
inline int squareAt(int x, int y) {
  const int dx = x - BOARD_LEFT;
  const int dy = y - BOARD_TOP;
  if (dx < 0 || dy < 0 || dx >= BOARD_SIDE || dy >= BOARD_SIDE) return -1;
  return (dy / CELL) * fourqueens::kSize + dx / CELL;
}

// The two pills along the bottom: SWAP, UNDO, KEEP PLAYING or DONE on the left, and NEW
// GAME or PLAY AGAIN on the right.
inline bool isOnLeftPill(int x, int y) { return ui::isInBox(x, y, SIDE, PILL_TOP, HALF_WIDTH, ui::PILL_HEIGHT); }
inline bool isOnRightPill(int x, int y) { return ui::isInBox(x, y, RIGHT_LEFT, PILL_TOP, HALF_WIDTH, ui::PILL_HEIGHT); }

// How to play's NEXT, the width of the screen.
inline bool isOnWidePill(int x, int y) { return ui::isInBox(x, y, SIDE, PILL_TOP, BODY_WIDTH, ui::PILL_HEIGHT); }

// The menu's rows, anchored to the bottom.
enum class MenuTap : uint8_t { Nothing, Play, Resume, NewGame, Nearby, HowTo };

struct MenuRows {
  static constexpr int MAX = 4;
  int count = 0;
  const char* labels[MAX] = {};
  MenuTap taps[MAX] = {};
  int topOf(int i) const { return BOTTOM - ui::ROW_HEIGHT - (count - 1 - i) * (ui::ROW_HEIGHT + ui::ROW_GAP); }
  void add(const char* label, MenuTap tap) {
    labels[count] = label;
    taps[count] = tap;
    ++count;
  }
};

inline MenuRows menuRows(bool inProgress) {
  MenuRows rows;
  if (inProgress) {
    rows.add("RESUME", MenuTap::Resume);
    rows.add("NEW GAME", MenuTap::NewGame);
  } else {
    rows.add("PLAY", MenuTap::Play);
  }
  rows.add("PLAY NEARBY", MenuTap::Nearby);
  rows.add("HOW TO PLAY", MenuTap::HowTo);
  return rows;
}

inline MenuTap menuTapAt(bool inProgress, int x, int y) {
  const MenuRows rows = menuRows(inProgress);
  for (int i = 0; i < rows.count; ++i) {
    if (ui::isInBox(x, y, ui::MARGIN, rows.topOf(i), SCREEN_WIDTH - 2 * ui::MARGIN, ui::ROW_HEIGHT)) return rows.taps[i];
  }
  return MenuTap::Nothing;
}

}  // namespace fqlayout
