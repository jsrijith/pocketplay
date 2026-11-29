#include "seabattle_screens.h"

#include <cstdio>

#include "core/graphics.h"
#include "core/text.h"
#include "ui/ui.h"

namespace seaui {

namespace {

constexpr const char* TITLE = "SEA BATTLE";
constexpr int SIDE = 16;
constexpr int BODY_WIDTH = SCREEN_WIDTH - 2 * SIDE;
constexpr int BOTTOM = SCREEN_HEIGHT - 16;
constexpr int PILL_TOP = BOTTOM - ui::PILL_HEIGHT;
constexpr int HALF_WIDTH = (BODY_WIDTH - ui::GAP) / 2;

// The line under the band that says what just happened, or what to do.
constexpr int REPORT_TOP = ui::CONTENT_TOP;
constexpr int REPORT_HEIGHT = 30;
constexpr int GRID_TOP = REPORT_TOP + REPORT_HEIGHT + ui::GAP + ui::BOARD_FRAME;
constexpr int CORNER = 24;  // the brackets round a big grid, as CrossPlay's chess board wears

struct Grid {
  int left;
  int top;
  int cell;
  int side() const { return cell * bship::kSize; }
  int cellLeft(int c) const { return left + bship::colOf(c) * cell; }
  int cellTop(int c) const { return top + bship::rowOf(c) * cell; }
  int cellAt(int x, int y) const {
    if (x < left || y < top || x >= left + side() || y >= top + side()) return -1;
    return bship::cellOf((y - top) / cell, (x - left) / cell);
  }
};

// Playing: their water as big as the room above your fleet allows, and your fleet at
// 16 px under it, a readout beside the roster of their ships.
constexpr int FLEET_CELL = 16;
constexpr Grid TARGET{(SCREEN_WIDTH - 37 * bship::kSize) / 2, GRID_TOP, 37};
constexpr Grid FLEET{SIDE + ui::FRAME, GRID_TOP + 37 * bship::kSize + ui::BOARD_FRAME + ui::GAP, FLEET_CELL};
constexpr int ROSTER_LEFT = FLEET.left + FLEET_CELL * bship::kSize + 2 * ui::GAP;

// Setting up: one bigger grid, and the five ships by name under it.
constexpr Grid PLACE{(SCREEN_WIDTH - 40 * bship::kSize) / 2, GRID_TOP, 40};
constexpr int PLACE_ROSTER_TOP = PLACE.top + 40 * bship::kSize + ui::BOARD_FRAME + ui::GAP;
constexpr int PLACE_ROSTER_ROW = (PILL_TOP - ui::GAP - PLACE_ROSTER_TOP) / bship::kShipCount;

static_assert(FLEET.top + FLEET_CELL * bship::kSize < PILL_TOP - ui::GAP, "the fleet grid must clear the capsule");
static_assert(PLACE_ROSTER_ROW >= 24, "the roster rows need room for their names");

void lightGrey(uint8_t* frame, int left, int top, int width, int height) {
  for (int y = top; y < top + height; y++) {
    for (int x = left; x < left + width; x++) {
      if (x % 2 == 0 && y % 2 == 0) setPixel(frame, x, y, true);
    }
  }
}

void disc(uint8_t* frame, int cx, int cy, int radius, bool black) { drawRing(frame, cx, cy, radius, radius + 1, black); }

// L-shaped brackets at a box's four corners.
void corners(uint8_t* frame, int left, int top, int width, int height, int length, int weight) {
  const int right = left + width;
  const int bottom = top + height;
  fillRect(frame, left, top, length, weight, true);
  fillRect(frame, left, top, weight, length, true);
  fillRect(frame, right - length, top, length, weight, true);
  fillRect(frame, right - weight, top, weight, length, true);
  fillRect(frame, left, bottom - weight, length, weight, true);
  fillRect(frame, left, bottom - length, weight, length, true);
  fillRect(frame, right - length, bottom - weight, length, weight, true);
  fillRect(frame, right - weight, bottom - length, weight, length, true);
}

// Hairlines between the cells: a surface the marks sit on. A big grid carries a
// frame and corner brackets; a small one a hairline round it.
void lattice(uint8_t* frame, const Grid& grid, bool heavy) {
  const int side = grid.side();
  for (int i = 1; i < bship::kSize; ++i) {
    fillRect(frame, grid.left + i * grid.cell, grid.top, ui::HAIRLINE, side, true);
    fillRect(frame, grid.left, grid.top + i * grid.cell, side, ui::HAIRLINE, true);
  }
  if (!heavy) {
    drawRectOutline(frame, grid.left - 1, grid.top - 1, side + 2, side + 2, ui::HAIRLINE);
    return;
  }
  const int w = ui::FRAME;
  drawRectOutline(frame, grid.left - w, grid.top - w, side + 2 * w, side + 2 * w, w);
  const int f = ui::BOARD_FRAME;
  corners(frame, grid.left - f, grid.top - f, side + 2 * f, side + 2 * f, CORNER, w);
}

// A miss is a ring: a dot alone would read as a small hit.
void missRing(uint8_t* frame, int left, int top, int cell) {
  const int outer = cell / 3 > 10 ? cell / 3 : 10;
  drawRing(frame, left + cell / 2, top + cell / 2, outer / 2, 3, true);
}

// Size20, stepping down to Size14 for a line too long for it.
void reportLine(uint8_t* frame, const char* text) {
  const Font font = textWidth(Font::Size20, text) <= BODY_WIDTH ? Font::Size20 : Font::Size14;
  ui::drawTextLeft(frame, font, SIDE, REPORT_TOP, REPORT_HEIGHT, text);
}

// Their water. The opposing fleet is in memory the whole time; it's only asked about
// a cell already fired at, where a hit is public, or once the game is over.
void drawTarget(uint8_t* frame, const BoardModel& model) {
  const bship::Game& game = *model.game;
  const bool reveal = bship::over(game);
  const bship::Side& theirs = game.side[model.side ^ 1];
  const Grid& g = TARGET;
  lattice(frame, g, true);
  for (int cell = 0; cell < bship::kCells; ++cell) {
    const int x = g.cellLeft(cell);
    const int y = g.cellTop(cell);
    const int ship = bship::shotAt(theirs, cell) || reveal ? bship::shipAt(theirs.fleet, cell) : -1;
    if (!bship::shotAt(theirs, cell)) {
      if (ship >= 0) lightGrey(frame, x + 2, y + 2, g.cell - 3, g.cell - 3);
      continue;
    }
    if (ship < 0) {
      missRing(frame, x, y, g.cell);
    } else if (bship::sunk(theirs, ship)) {
      // A sunk ship goes solid, so you see the shape of what you sank. It happens
      // five times a game and never changes back.
      fillRect(frame, x, y, g.cell + 1, g.cell + 1, true);
    } else {
      const int peg = g.cell / 2 > 12 ? g.cell / 2 : 12;
      fillRoundRect(frame, x + (g.cell - peg) / 2 + 1, y + (g.cell - peg) / 2 + 1, peg, peg, 3, true);
    }
  }
  // The aim, in the corners rather than the middle, where the marks are.
  if (model.aim >= 0 && !reveal) {
    const int length = g.cell / 3 > 10 ? g.cell / 3 : 10;
    corners(frame, g.cellLeft(model.aim) + 2, g.cellTop(model.aim) + 2, g.cell - 3, g.cell - 3, length, ui::FRAME);
  }
}

// Your fleet, small: grey ships, black where they've been hit, a dot for a miss.
void drawFleet(uint8_t* frame, const bship::Side& mine) {
  const Grid& g = FLEET;
  for (int cell = 0; cell < bship::kCells; ++cell) {
    const int x = g.cellLeft(cell);
    const int y = g.cellTop(cell);
    const int ship = bship::shipAt(mine.fleet, cell);
    if (ship >= 0) lightGrey(frame, x, y, g.cell, g.cell);
    if (!bship::shotAt(mine, cell)) continue;
    if (ship >= 0) {
      fillRect(frame, x + 1, y + 1, g.cell - 1, g.cell - 1, true);
    } else {
      disc(frame, x + g.cell / 2, y + g.cell / 2, 2, true);
    }
  }
  lattice(frame, g, false);
}

// Which of their ships have gone down. Names only, never damage: you're told "you
// sank my cruiser" and nothing else.
void drawRoster(uint8_t* frame, const bship::Side& theirs) {
  const int width = SCREEN_WIDTH - SIDE - ROSTER_LEFT;
  const int height = FLEET_CELL * bship::kSize;
  const int row = height / (bship::kShipCount + 1);
  ui::drawTextLeft(frame, Font::Size14, ROSTER_LEFT, FLEET.top, row, "THEIR FLEET");
  for (int i = 0; i < bship::kShipCount; ++i) {
    const int top = FLEET.top + (i + 1) * row;
    const bool down = bship::sunk(theirs, i);
    if (down) fillRect(frame, ROSTER_LEFT, top, width, row - 2, true);
    ui::drawTextLeft(frame, Font::Size14, ROSTER_LEFT + 8, top, row - 2, bship::shipName(i), !down);
  }
}

// --- The menu ---

struct MenuRows {
  static constexpr int MAX = 3;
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

MenuRows menuRows(const MenuModel& model) {
  MenuRows rows;
  if (model.inProgress) {
    rows.add("RESUME", MenuTap::Resume);
    rows.add("NEW GAME", MenuTap::NewGame);
  } else {
    rows.add("PLAY", MenuTap::Play);
  }
  rows.add("PLAY NEARBY", MenuTap::Nearby);
  return rows;
}

// The first row reads selected, as CrossPlay's does: the likeliest tap is also the
// loudest thing below the rule.
void drawSelectedRow(uint8_t* frame, int top, const char* label) {
  fillRect(frame, ui::MARGIN, top, SCREEN_WIDTH - 2 * ui::MARGIN, ui::ROW_HEIGHT, true);
  ui::drawTextLeft(frame, Font::Size20, ui::MARGIN + 14, top, ui::ROW_HEIGHT, label, false);
}

// Your shots at them, from the game you'd go back to or the last one: different every
// game, and on nobody else's device. Under it, the shots fired and the ships sunk, in
// the marks the board itself uses.
void drawPicture(uint8_t* frame, const bship::Side& theirs, int top, int bottom) {
  constexpr int LEGEND = 26;
  constexpr int MARK = 14;
  const int room = bottom - top - LEGEND - 4 * ui::GAP;
  int cell = room / bship::kSize;
  if (cell > 30) cell = 30;
  if (cell < 8) return;
  const Grid g{(SCREEN_WIDTH - cell * bship::kSize) / 2, 0, cell};
  const int block = g.side() + 2 * ui::GAP + LEGEND;
  const Grid grid{g.left, top + (bottom - top - block) / 2 + ui::GAP, cell};

  corners(frame, grid.left - ui::GAP, grid.top - ui::GAP, grid.side() + 2 * ui::GAP, grid.side() + 2 * ui::GAP, CORNER, ui::FRAME);
  for (int c = 0; c < bship::kCells; ++c) {
    if (!bship::shotAt(theirs, c)) continue;
    const int x = grid.cellLeft(c);
    const int y = grid.cellTop(c);
    if (bship::shipAt(theirs.fleet, c) >= 0) {
      fillRect(frame, x + 1, y + 1, cell - 1, cell - 1, true);
    } else {
      disc(frame, x + cell / 2, y + cell / 2, cell / 8 > 2 ? cell / 8 : 2, true);
    }
  }
  lattice(frame, grid, false);

  char shots[8];
  char sunk[8];
  snprintf(shots, sizeof(shots), "%d", bship::shotsTaken(theirs));
  snprintf(sunk, sizeof(sunk), "%d", bship::sunkCount(theirs));
  const int gap = 6;
  const int span = 2 * ui::GAP;
  const int total = MARK + gap + textWidth(Font::Size14, shots) + span + MARK + gap + textWidth(Font::Size14, sunk);
  int x = (SCREEN_WIDTH - total) / 2;
  const int y = grid.top + grid.side() + 2 * ui::GAP;
  drawRing(frame, x + MARK / 2, y + LEGEND / 2, MARK / 2, 3, true);
  x += MARK + gap;
  ui::drawTextLeft(frame, Font::Size14, x, y, LEGEND, shots);
  x += textWidth(Font::Size14, shots) + span;
  fillRect(frame, x, y + (LEGEND - MARK) / 2, MARK, MARK, true);
  x += MARK + gap;
  ui::drawTextLeft(frame, Font::Size14, x, y, LEGEND, sunk);
}

}  // namespace

// --- Playing ---

int targetCellAt(int x, int y) { return TARGET.cellAt(x, y); }
bool isOnCapsule(int x, int y) { return ui::isInBox(x, y, SIDE, PILL_TOP, BODY_WIDTH, ui::PILL_HEIGHT); }

void drawBoard(uint8_t* frame, const BoardModel& model) {
  const bship::Game& game = *model.game;
  ui::drawBand(frame, TITLE, nullptr, true);
  reportLine(frame, model.report);
  drawTarget(frame, model);
  drawFleet(frame, game.side[model.side]);
  drawRoster(frame, game.side[model.side ^ 1]);

  // The capsule fires: FIRE AT C4 once a cell is aimed, PLAY AGAIN at the end, and
  // greyed while it only says what's happening.
  if (bship::over(game)) {
    ui::drawPill(frame, SIDE, PILL_TOP, BODY_WIDTH, "PLAY AGAIN", true);
  } else if (model.canFire) {
    char where[4] = {};
    bship::cellName(model.aim, where);
    char label[16];
    snprintf(label, sizeof(label), "FIRE AT %s", where);
    ui::drawPill(frame, SIDE, PILL_TOP, BODY_WIDTH, label, true);
  } else {
    const char* label = !model.yourTurn ? (model.nearby ? "THEIR MOVE" : "INCOMING") : "TAP A TARGET";
    ui::drawDimmedPill(frame, SIDE, PILL_TOP, BODY_WIDTH, label);
  }
}

// --- Setting up ---

int placeCellAt(int x, int y) { return PLACE.cellAt(x, y); }

int placeRosterRowAt(int x, int y) {
  if (x < SIDE || x >= SIDE + BODY_WIDTH || y < PLACE_ROSTER_TOP) return -1;
  const int row = (y - PLACE_ROSTER_TOP) / PLACE_ROSTER_ROW;
  return row < bship::kShipCount ? row : -1;
}

bool isOnShuffle(int x, int y) { return ui::isInBox(x, y, SIDE, PILL_TOP, HALF_WIDTH, ui::PILL_HEIGHT); }
bool isOnReady(int x, int y) { return ui::isInBox(x, y, SIDE + HALF_WIDTH + ui::GAP, PILL_TOP, HALF_WIDTH, ui::PILL_HEIGHT); }

void drawPlace(uint8_t* frame, const PlaceModel& model) {
  const bship::Fleet& fleet = *model.fleet;
  ui::drawBand(frame, "YOUR FLEET", nullptr, true);
  reportLine(frame, model.report);
  const Grid& g = PLACE;
  lattice(frame, g, true);

  // One shape a ship, so a five-cell run reads as one thing to pick up. The one held
  // is outlined heavier, with brackets.
  for (int i = 0; i < bship::kShipCount; ++i) {
    const bship::Ship& ship = fleet.ships[i];
    const int length = bship::kShipLength[i];
    const int x = g.cellLeft(ship.bow);
    const int y = g.cellTop(ship.bow);
    const int w = ship.horizontal != 0 ? g.cell * length : g.cell;
    const int h = ship.horizontal != 0 ? g.cell : g.cell * length;
    lightGrey(frame, x + 3, y + 3, w - 5, h - 5);
    const bool chosen = i == model.selected;
    drawRectOutline(frame, x + 3, y + 3, w - 5, h - 5, chosen ? ui::FRAME : 2);
    if (chosen) corners(frame, x - 2, y - 2, w + 5, h + 5, g.cell / 3, ui::FRAME);
  }

  // The five ships by name, each with its length, the one held framed. Tapping a row
  // picks that ship up, as tapping it on the grid does.
  for (int i = 0; i < bship::kShipCount; ++i) {
    const int top = PLACE_ROSTER_TOP + i * PLACE_ROSTER_ROW;
    const int h = PLACE_ROSTER_ROW - 2;
    const bool chosen = i == model.selected;
    if (chosen) drawRectOutline(frame, SIDE, top, BODY_WIDTH, h, 2);
    ui::drawTextLeft(frame, Font::Size14, SIDE + 10, top, h, bship::shipName(i));
    constexpr int PIP = 14;
    constexpr int PIP_GAP = 4;
    const int length = bship::kShipLength[i];
    int x = SIDE + BODY_WIDTH - 10 - (PIP + PIP_GAP) * length + PIP_GAP;
    for (int j = 0; j < length; ++j) {
      lightGrey(frame, x, top + (h - PIP) / 2, PIP, PIP);
      drawRectOutline(frame, x, top + (h - PIP) / 2, PIP, PIP, chosen ? 2 : ui::HAIRLINE);
      x += PIP + PIP_GAP;
    }
  }

  // Dimmed, not gone, once READY is sent: the layout doesn't jump.
  if (model.canEdit) {
    ui::drawPill(frame, SIDE, PILL_TOP, HALF_WIDTH, "SHUFFLE", false);
    ui::drawPill(frame, SIDE + HALF_WIDTH + ui::GAP, PILL_TOP, HALF_WIDTH, "READY", true);
  } else {
    ui::drawDimmedPill(frame, SIDE, PILL_TOP, HALF_WIDTH, "SHUFFLE");
    ui::drawDimmedPill(frame, SIDE + HALF_WIDTH + ui::GAP, PILL_TOP, HALF_WIDTH, "READY");
  }
}

// --- The menu ---

void drawMenu(uint8_t* frame, const MenuModel& model) {
  ui::drawBand(frame, TITLE, nullptr, true);

  char record[64];
  snprintf(record, sizeof(record), "%d PLAYED   %d WON   STREAK %d", model.played, model.won, model.streak);
  constexpr int RECORD_HEIGHT = 26;
  ui::drawTextLeft(frame, Font::Size10, SIDE, ui::CONTENT_TOP, RECORD_HEIGHT, record);
  const int ruleTop = ui::CONTENT_TOP + RECORD_HEIGHT + 6;
  fillRect(frame, SIDE, ruleTop, BODY_WIDTH, ui::RULE, true);

  const MenuRows rows = menuRows(model);
  for (int i = 0; i < rows.count; i++) {
    if (i == 0) {
      drawSelectedRow(frame, rows.topOf(i), rows.labels[i]);
    } else {
      ui::drawRow(frame, rows.topOf(i), rows.labels[i], nullptr);
    }
  }
  constexpr int NOTICE = 26;
  const int noticeTop = rows.topOf(0) - 12 - NOTICE;
  if (model.notice != nullptr) drawTextInBox(frame, Font::Size14, SIDE, noticeTop, BODY_WIDTH, NOTICE, model.notice);
  if (model.picture != nullptr) drawPicture(frame, *model.picture, ruleTop + ui::RULE, noticeTop);
}

MenuTap menuTapAt(const MenuModel& model, int x, int y) {
  const MenuRows rows = menuRows(model);
  for (int i = 0; i < rows.count; i++) {
    if (ui::isInBox(x, y, ui::MARGIN, rows.topOf(i), SCREEN_WIDTH - 2 * ui::MARGIN, ui::ROW_HEIGHT)) return rows.taps[i];
  }
  return MenuTap::Nothing;
}

}  // namespace seaui
