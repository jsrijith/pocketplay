#pragma once

#include "core/graphics.h"
#include "settlerdice_rules.h"
#include "ui/ui.h"

// Where everything on Settler Dice's screen sits. The drawing and the taps both read it, so
// a die or a row answers exactly where it's drawn.
namespace sdlayout {

constexpr int SIDE = 16;
constexpr int BODY_WIDTH = SCREEN_WIDTH - 2 * SIDE;
constexpr int BOTTOM = SCREEN_HEIGHT - 16;

// The roll capsule, and a caption line under it.
constexpr int STATUS_TOP = ui::CONTENT_TOP;
constexpr int STATUS_HEIGHT = ui::PILL_HEIGHT;
constexpr int CAPTION_TOP = STATUS_TOP + STATUS_HEIGHT + 8;
constexpr int CAPTION_HEIGHT = 26;

// The tray: the six dice in a row, each keeping its place.
constexpr int DIE = 64;
constexpr int DIE_GAP = 12;
constexpr int TRAY_TOP = CAPTION_TOP + CAPTION_HEIGHT + 12;
constexpr int TRAY_LEFT = (SCREEN_WIDTH - settlerdice::kDice * DIE - (settlerdice::kDice - 1) * DIE_GAP) / 2;
inline int trayDieLeft(int die) { return TRAY_LEFT + die * (DIE + DIE_GAP); }

// The table: a row a build and the gold row under them, each an icon cell and up to six
// slots.
constexpr int TABLE_TOP = TRAY_TOP + DIE + 20;
constexpr int ROW_HEIGHT = 86;
constexpr int ICON_WIDTH = 64;
constexpr int SLOT_WIDTH = (BODY_WIDTH - ICON_WIDTH) / settlerdice::kSlots;  // 64
constexpr int SLOT_DIE = 56;
constexpr int TABLE_HEIGHT = settlerdice::kRows * ROW_HEIGHT;
inline int rowTop(int row) { return TABLE_TOP + row * ROW_HEIGHT; }
inline int slotLeft(int slot) { return SIDE + ICON_WIDTH + slot * SLOT_WIDTH; }

// ROLL and NEW TURN along the bottom.
constexpr int PILL_TOP = BOTTOM - ui::PILL_HEIGHT;
constexpr int HALF_WIDTH = (BODY_WIDTH - ui::GAP) / 2;
constexpr int RIGHT_LEFT = SIDE + HALF_WIDTH + ui::GAP;
static_assert(TABLE_TOP + TABLE_HEIGHT + 12 <= PILL_TOP, "the table clears the pills");

inline bool isOnRoll(int x, int y) { return ui::isInBox(x, y, SIDE, PILL_TOP, HALF_WIDTH, ui::PILL_HEIGHT); }
inline bool isOnNewTurn(int x, int y) { return ui::isInBox(x, y, RIGHT_LEFT, PILL_TOP, HALF_WIDTH, ui::PILL_HEIGHT); }

// The tray die under (x, y), or -1. The gaps between dice count for the nearer one.
inline int trayDieAt(int x, int y) {
  if (y < TRAY_TOP - DIE_GAP / 2 || y >= TRAY_TOP + DIE + DIE_GAP / 2) return -1;
  for (int d = 0; d < settlerdice::kDice; d++) {
    const int left = trayDieLeft(d) - DIE_GAP / 2;
    if (x >= left && x < left + DIE + DIE_GAP) return d;
  }
  return -1;
}

// The table row under (x, y), or -1.
inline int rowAt(int x, int y) {
  if (x < SIDE || x >= SIDE + BODY_WIDTH || y < TABLE_TOP || y >= TABLE_TOP + TABLE_HEIGHT) return -1;
  return (y - TABLE_TOP) / ROW_HEIGHT;
}

// The slot under (x, y) in its row, or -1 on the icon cell.
inline int slotAt(int x) {
  if (x < SIDE + ICON_WIDTH || x >= SIDE + BODY_WIDTH) return -1;
  return (x - SIDE - ICON_WIDTH) / SLOT_WIDTH;
}

}  // namespace sdlayout
