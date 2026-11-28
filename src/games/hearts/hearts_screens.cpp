#include "hearts_screens.h"

#include <cstdio>

#include "core/graphics.h"
#include "core/text.h"
#include "ui/cards/card_art.h"
#include "ui/ui.h"

namespace heartsui {

using namespace hearts;

namespace {

constexpr int WIDTH = LANDSCAPE_WIDTH;
constexpr int HEIGHT = LANDSCAPE_HEIGHT;
constexpr int SIDE_MARGIN = 16;
constexpr int GUTTER = 12;
constexpr int CONTENT_TOP = ui::LANDSCAPE_CONTENT_TOP + GUTTER;
constexpr int PILL_ROW_Y = HEIGHT - 16 - ui::PILL_HEIGHT;
static_assert(STATUS_ROW_WIDTH == WIDTH - 2 * SIDE_MARGIN, "the status row spans the page");

// Your hand along the foot, the status row over it, and the table above that.
constexpr int CARD_W = cardart::CARD_WIDTH;
constexpr int CARD_H = cardart::CARD_HEIGHT;
constexpr int HAND_TOP = HEIGHT - GUTTER - CARD_H;
constexpr int STATUS_H = 34;
constexpr int STATUS_TOP = HAND_TOP - 4 - STATUS_H;
constexpr int TABLE_BOTTOM = STATUS_TOP - 4;

// The rail of seats, and the table beside it.
constexpr int RAIL_W = 264;
constexpr int PLAQUE_H = 48;
constexpr int RAIL_GAP = 10;
constexpr int FELT_LEFT = SIDE_MARGIN + RAIL_W + SIDE_MARGIN;
constexpr int FELT_W = WIDTH - SIDE_MARGIN - FELT_LEFT;
constexpr int FELT_H = TABLE_BOTTOM - CONTENT_TOP;
constexpr int FELT_RADIUS = 14;

// The trick's cards: smaller than the hand's, so two rows of them fit the table.
constexpr int TRICK_INSET = 10;
constexpr int TRICK_MIDDLE = 14;
constexpr int TRICK_W = 80;
constexpr int TRICK_H = (FELT_H - TRICK_INSET * 2 - TRICK_MIDDLE) / 2;

// PASS and RULES sit in the band, right of the shell's warning slot, as
// Solitaire's UNDO and NEW do.
constexpr int CHIP_WIDTH = 116;
constexpr int CHIP_HEIGHT = 46;
constexpr int CHIP_TOP = (ui::LANDSCAPE_BAND_HEIGHT - CHIP_HEIGHT) / 2;
constexpr int CHIP_LEFT = WIDTH - SIDE_MARGIN - CHIP_WIDTH;
static_assert(CHIP_LEFT >= ui::LANDSCAPE_WARNING_LEFT + ui::LANDSCAPE_WARNING_WIDTH, "the chip clears the warning slot");

// Play order, from you: the order the rail reads and the score lists.
constexpr Seat ORDER[kSeats] = {Seat::South, Seat::West, Seat::North, Seat::East};

// A white chip knocked out of the band, black label. One that can't act keeps its
// place and label and turns grey.
void drawChip(uint8_t* frame, const char* label, bool enabled) {
  fillRoundRect(frame, CHIP_LEFT, CHIP_TOP, CHIP_WIDTH, CHIP_HEIGHT, ui::PILL_RADIUS, false);
  if (!enabled) ui::drawDimmedPill(frame, CHIP_LEFT, CHIP_TOP, CHIP_WIDTH, "", CHIP_HEIGHT);
  drawTextInBox(frame, Font::Size20, CHIP_LEFT, CHIP_TOP, CHIP_WIDTH, CHIP_HEIGHT, label);
}

bool onChip(int x, int y) { return ui::isInBox(x, y, CHIP_LEFT, 0, CHIP_WIDTH, ui::LANDSCAPE_BAND_HEIGHT); }

// One dot in four, the only grey.
void fillLightGrey(uint8_t* frame, int left, int top, int width, int height) {
  for (int y = top; y < top + height; ++y) {
    for (int x = left; x < left + width; ++x) {
      if (x % 2 == 0 && y % 2 == 0) setPixel(frame, x, y, true);
    }
  }
}

void drawTextRight(uint8_t* frame, Font font, int right, int top, int height, const char* text, bool black = true) {
  ui::drawTextLeft(frame, font, right - textWidth(font, text), top, height, text, black);
}

// A seat's plaque: its name, the points this hand has cost it so far, and where
// it would stand if the hand ended now. The seat whose turn it is gets a heavy
// frame rather than CrossPlay's black fill, because it moves four times a trick.
void drawPlaque(uint8_t* frame, int top, const SeatView& seat) {
  constexpr int PAD = 12;
  constexpr int PILL_W = 52;
  constexpr int TOTAL_W = 52;
  drawRoundRectOutline(frame, SIDE_MARGIN, top, RAIL_W, PLAQUE_H, 8, seat.isTurn ? ui::FRAME : ui::HAIRLINE);
  ui::drawTextLeft(frame, Font::Size20, SIDE_MARGIN + PAD, top, PLAQUE_H, seat.name);

  char number[12];
  snprintf(number, sizeof(number), "%d", seat.total + seat.taken);
  const int right = SIDE_MARGIN + RAIL_W - PAD;
  drawTextRight(frame, Font::Size20, right, top, PLAQUE_H, number);

  // Nothing taken shows nothing, so the first heart of a hand is something seen.
  if (seat.taken > 0) {
    snprintf(number, sizeof(number), "+%d", seat.taken);
    const int pillLeft = right - TOTAL_W - 8 - PILL_W;
    drawRoundRectOutline(frame, pillLeft, top + 10, PILL_W, PLAQUE_H - 20, 8, ui::HAIRLINE);
    drawTextInBox(frame, Font::Size14, pillLeft, top + 10, PILL_W, PLAQUE_H - 20, number);
  }
}

// Where a seat's card lands, as a compass.
void trickSlot(Seat seat, int& left, int& top) {
  const int cx = FELT_LEFT + (FELT_W - TRICK_W) / 2;
  const int cy = CONTENT_TOP + (FELT_H - TRICK_H) / 2;
  switch (seat) {
    case Seat::North:
      left = cx;
      top = CONTENT_TOP + TRICK_INSET;
      return;
    case Seat::South:
      left = cx;
      top = TABLE_BOTTOM - TRICK_INSET - TRICK_H;
      return;
    case Seat::West:
      left = cx - TRICK_W - TRICK_INSET * 2;
      top = cy;
      return;
    case Seat::East:
      left = cx + TRICK_W + TRICK_INSET * 2;
      top = cy;
      return;
  }
}

// An empty place: a dashed card and the seat's letter. The seat whose turn it is
// gets a heavy frame round its place.
void drawPlace(uint8_t* frame, int left, int top, char initial, bool onTurn) {
  if (onTurn) {
    drawRoundRectOutline(frame, left, top, TRICK_W, TRICK_H, cardart::RADIUS, ui::FRAME);
  } else {
    cardart::drawCardSlot(frame, left, top, TRICK_W, TRICK_H);
  }
  const char letter[2] = {initial, '\0'};
  drawTextInBox(frame, Font::Size20, left, top, TRICK_W, TRICK_H, letter);
}

void drawTrick(uint8_t* frame, const BoardModel& model) {
  const Game& game = *model.game;

  // How far through the hand, in the corner the diamond leaves empty. Clamped, so
  // the thirteenth trick reads 13/13 while it's being read.
  char count[24];
  const int shown = game.trickNumber >= kTricks ? kTricks : game.trickNumber + 1;
  snprintf(count, sizeof(count), "TRICK %d/%d", shown, kTricks);
  ui::drawTextLeft(frame, Font::Size14, FELT_LEFT + 18, CONTENT_TOP + 12, 28, count);

  for (int s = 0; s < kSeats; ++s) {
    int left = 0;
    int top = 0;
    trickSlot(static_cast<Seat>(s), left, top);
    const uint8_t card = game.trick.played[s];
    if (card == kNoCard) {
      drawPlace(frame, left, top, model.seats[s].initial, model.seats[s].isTurn);
    } else {
      cardart::drawCardFace(frame, left, top, TRICK_W, TRICK_H, card, TRICK_H, cardart::Fan::None);
    }
  }

  // Which card is winning the trick, framed outside the card.
  if (!game.trick.empty()) {
    int left = 0;
    int top = 0;
    trickSlot(game.trick.winner(), left, top);
    drawRoundRectOutline(frame, left - 5, top - 5, TRICK_W + 10, TRICK_H + 10, cardart::RADIUS + 4, ui::FRAME);
  }
}

// The pass has the table to itself: the three cards going, at full size, under
// the direction they're going.
void drawTray(uint8_t* frame, const BoardModel& model, const Layout& layout) {
  static const char* const DIRECTIONS[4] = {"PASSING LEFT", "PASSING RIGHT", "PASSING ACROSS", "PASSING NOBODY"};
  ui::drawTextLeft(frame, Font::Size20, FELT_LEFT + 28, CONTENT_TOP + 14, 40,
                   DIRECTIONS[static_cast<int>(model.game->passDirection()) & 3]);
  const Hand& hand = model.game->hands[seatIndex(Seat::South)];
  for (int i = 0; i < kPassCount; ++i) {
    const int left = layout.trayLeft[i];
    if (layout.trayFrom[i] < 0) {
      cardart::drawCardSlot(frame, left, layout.trayTop, CARD_W, CARD_H);
    } else {
      cardart::drawCardFace(frame, left, layout.trayTop, CARD_W, CARD_H, hand.at(layout.trayFrom[i]), CARD_H,
                            cardart::Fan::None);
    }
  }
}

void drawHand(uint8_t* frame, const BoardModel& model, const Layout& layout) {
  const Hand& hand = model.game->hands[seatIndex(Seat::South)];
  for (int i = 0; i < layout.handCount; ++i) {
    const bool picked = model.picked != nullptr && model.picked[i];
    const cardart::Ink ink = picked ? cardart::Ink::Picked : model.legal[i] ? cardart::Ink::Normal : cardart::Ink::Dimmed;
    cardart::drawCardFace(frame, layout.handLeft[i], HAND_TOP, CARD_W, CARD_H, hand.at(i), layout.fanned ? layout.step : CARD_H,
                          layout.fanned ? cardart::Fan::Sideways : cardart::Fan::None, ink);
    // A picked card is marked inside the part of it that shows, so it never
    // covers its neighbour's index.
    if (picked) fillRoundRect(frame, layout.handLeft[i] + 8, HAND_TOP + 70, layout.handVisible[i] - 16, 18, 6, true);
  }
}

void drawStatus(uint8_t* frame, const BoardModel& model) {
  ui::drawTextLeft(frame, STATUS_FONT, SIDE_MARGIN, STATUS_TOP, STATUS_H, model.status);
  drawTextRight(frame, NOTE_FONT, WIDTH - SIDE_MARGIN, STATUS_TOP, STATUS_H, model.note);
}

}  // namespace

// --- The table ---

void layoutBoard(const BoardModel& model, Layout& layout) {
  layout = Layout{};
  if (model.game == nullptr) return;
  const Hand& hand = model.game->hands[seatIndex(Seat::South)];
  layout.handCount = hand.count;

  // Spread as far as the cards go and no further, so a short hand isn't strung out.
  constexpr int AVAILABLE = WIDTH - 2 * SIDE_MARGIN;
  int step = CARD_W + 10;
  if (hand.count > 1 && (AVAILABLE - CARD_W) / (hand.count - 1) < step) step = (AVAILABLE - CARD_W) / (hand.count - 1);
  const int span = hand.count > 0 ? CARD_W + step * (hand.count - 1) : 0;
  const int left = (WIDTH - span) / 2;
  layout.step = step;
  layout.fanned = step < CARD_W;
  for (int i = 0; i < hand.count; ++i) {
    layout.handLeft[i] = left + step * i;
    layout.handVisible[i] = (layout.fanned && i + 1 < hand.count) ? step : CARD_W;
  }

  // The tray fills left to right in hand order.
  constexpr int TRAY_GAP = 22;
  constexpr int TRAY_SPAN = CARD_W * kPassCount + TRAY_GAP * (kPassCount - 1);
  layout.trayTop = TABLE_BOTTOM - 20 - CARD_H;
  int n = 0;
  for (int i = 0; i < kPassCount; ++i) {
    layout.trayLeft[i] = FELT_LEFT + (FELT_W - TRAY_SPAN) / 2 + i * (CARD_W + TRAY_GAP);
    layout.trayFrom[i] = -1;
  }
  for (int i = 0; i < hand.count && n < kPassCount && model.picked != nullptr; ++i) {
    if (model.picked[i]) layout.trayFrom[n++] = i;
  }
}

void drawBoard(uint8_t* frame, const BoardModel& model, const Layout& layout) {
  ui::drawBand(frame, "HEARTS", nullptr, true);
  if (model.game == nullptr) return;
  const bool passing = model.game->phase == Phase::Passing;
  if (passing) drawChip(frame, "PASS", model.canPass);

  constexpr int RAIL_TOP = CONTENT_TOP + (FELT_H - (PLAQUE_H * kSeats + RAIL_GAP * (kSeats - 1))) / 2;
  for (int i = 0; i < kSeats; ++i) drawPlaque(frame, RAIL_TOP + i * (PLAQUE_H + RAIL_GAP), model.seats[seatIndex(ORDER[i])]);

  drawRoundRectOutline(frame, FELT_LEFT, CONTENT_TOP, FELT_W, FELT_H, FELT_RADIUS, ui::RULE);
  if (passing) {
    drawTray(frame, model, layout);
  } else {
    drawTrick(frame, model);
  }
  drawStatus(frame, model);
  drawHand(frame, model, layout);
}

BoardTap boardTapAt(const BoardModel& model, const Layout& layout, int x, int y) {
  BoardTap tap;
  if (model.game == nullptr) return tap;
  const bool passing = model.game->phase == Phase::Passing;
  if (passing && onChip(x, y)) {
    tap.hit = BoardHit::Pass;
    return tap;
  }
  // Tapping a card in the tray takes it back, the same as tapping it in the hand.
  if (passing) {
    for (int i = 0; i < kPassCount; ++i) {
      if (layout.trayFrom[i] >= 0 && ui::isInBox(x, y, layout.trayLeft[i], layout.trayTop, CARD_W, CARD_H)) {
        tap.hit = BoardHit::HandCard;
        tap.index = layout.trayFrom[i];
        return tap;
      }
    }
  }
  for (int i = 0; i < layout.handCount; ++i) {
    if (ui::isInBox(x, y, layout.handLeft[i], HAND_TOP, layout.handVisible[i], CARD_H)) {
      tap.hit = BoardHit::HandCard;
      tap.index = i;
      return tap;
    }
  }
  return tap;
}

// --- The menu ---

namespace {

constexpr int MENU_TOP = ui::LANDSCAPE_CONTENT_TOP + 33;
constexpr int MENU_COLUMN = 404;
constexpr int STANDINGS_LEFT = SIDE_MARGIN + MENU_COLUMN + 24;
constexpr int STANDINGS_W = WIDTH - SIDE_MARGIN - STANDINGS_LEFT;

struct MenuRow {
  int slots = 2;
  int width = 0;
  int leftOf(int slot) const { return SIDE_MARGIN + slot * (width + GUTTER); }
};

MenuRow menuRow(const MenuModel& model) {
  MenuRow row;
  row.slots = model.hasSave ? 3 : 2;
  row.width = (WIDTH - 2 * SIDE_MARGIN - GUTTER * (row.slots - 1)) / row.slots;
  return row;
}

// The scores beside the record: where the game in play stands, or how the last
// one ended. Your own scores, so it reads differently on every device.
void drawStandings(uint8_t* frame, const MenuModel& model) {
  constexpr int TOP = MENU_TOP;
  constexpr int HEIGHT_ALL = PILL_ROW_Y - 20 - TOP;
  drawRoundRectOutline(frame, STANDINGS_LEFT, TOP, STANDINGS_W, HEIGHT_ALL, FELT_RADIUS, ui::RULE);
  if (!model.hasTotals) {
    drawTextInBox(frame, Font::Size14, STANDINGS_LEFT, TOP, STANDINGS_W, HEIGHT_ALL, "NO GAME FINISHED YET");
    return;
  }
  ui::drawTextLeft(frame, Font::Size14, STANDINGS_LEFT + 20, TOP + 10, 28, model.totalsLive ? "THIS GAME" : "LAST GAME");

  static const char* const NAMES[kSeats] = {"YOU", "WEST", "NORTH", "EAST"};
  int lowest = model.totals[0];
  for (int s = 1; s < kSeats; ++s) lowest = model.totals[s] < lowest ? model.totals[s] : lowest;
  constexpr int ROWS_TOP = TOP + 44;
  constexpr int ROW_H = (HEIGHT_ALL - 44 - 12) / kSeats;
  for (int i = 0; i < kSeats; ++i) {
    const int s = seatIndex(ORDER[i]);
    const int top = ROWS_TOP + i * ROW_H;
    if (i > 0) fillRect(frame, STANDINGS_LEFT + 20, top, STANDINGS_W - 40, ui::HAIRLINE, true);
    ui::drawTextLeft(frame, Font::Size20, STANDINGS_LEFT + 20, top, ROW_H, NAMES[s]);
    char total[12];
    snprintf(total, sizeof(total), "%d", model.totals[s]);
    drawTextRight(frame, Font::Size20, STANDINGS_LEFT + STANDINGS_W - 20, top, ROW_H, total);
    // The lowest score is the one ahead, so it's marked.
    if (model.totals[s] == lowest) {
      drawTextRight(frame, Font::Size14, STANDINGS_LEFT + STANDINGS_W - 20 - 60, top, ROW_H, "LOW");
    }
  }
}

}  // namespace

void drawMenu(uint8_t* frame, const MenuModel& model) {
  ui::drawBand(frame, "HEARTS", nullptr, true);
  drawChip(frame, "RULES", true);

  ui::drawTextLeft(frame, Font::Size30, SIDE_MARGIN, MENU_TOP, 56, model.hasSave ? "TABLE WAITING" : "FOUR SEATS");
  char line[48];
  if (model.hasSave) {
    snprintf(line, sizeof(line), model.savedHandDone ? "HAND %d SCORED" : "HAND %d, PART PLAYED", model.savedHand);
  } else {
    snprintf(line, sizeof(line), "AVOID THE QUEEN");
  }
  ui::drawTextLeft(frame, Font::Size20, SIDE_MARGIN, MENU_TOP + 60, 26, line);

  // The record, as three cells reaching down to the buttons.
  const Record& record = model.record;
  char played[12];
  char won[12];
  snprintf(played, sizeof(played), "%d", record.played);
  snprintf(won, sizeof(won), "%d", record.won);
  static const char* const PLACES[] = {"-", "1ST", "2ND", "3RD", "4TH"};
  const char* values[3] = {played, won, PLACES[record.bestPlace >= 0 && record.bestPlace <= 4 ? record.bestPlace : 0]};
  static const char* const CAPTIONS[3] = {"GAMES", "WON", "BEST"};
  constexpr int CELL_TOP = MENU_TOP + 100;
  constexpr int CELL_H = PILL_ROW_Y - 20 - CELL_TOP;
  constexpr int CELL_W = (MENU_COLUMN - 2 * GUTTER) / 3;
  // One cut for all three, the largest every value fits.
  Font valueFont = Font::Size44;
  for (const char* value : values) {
    if (textWidth(Font::Size44, value) > CELL_W - 24) valueFont = Font::Size30;
  }
  for (int i = 0; i < 3; ++i) {
    const int left = SIDE_MARGIN + i * (CELL_W + GUTTER);
    drawRoundRectOutline(frame, left, CELL_TOP, CELL_W, CELL_H, 8, ui::HAIRLINE);
    drawTextInBox(frame, valueFont, left, CELL_TOP + 4, CELL_W, CELL_H - 42, values[i]);
    drawTextInBox(frame, Font::Size14, left, CELL_TOP + CELL_H - 38, CELL_W, 30, CAPTIONS[i]);
  }

  drawStandings(frame, model);

  const MenuRow row = menuRow(model);
  int slot = 0;
  ui::drawPill(frame, row.leftOf(slot++), PILL_ROW_Y, row.width, model.hasSave ? "RESUME" : "PLAY", true);
  if (model.hasSave) {
    ui::drawPill(frame, row.leftOf(slot++), PILL_ROW_Y, row.width, model.confirmingNew ? "DISCARD IT?" : "NEW GAME", false);
  }
  // A setting, so it says which way it points.
  ui::drawPill(frame, row.leftOf(slot), PILL_ROW_Y, row.width, model.record.sharp ? "TABLE: SHARP" : "TABLE: ROOKIE",
               false);
}

MenuTap menuTapAt(const MenuModel& model, int x, int y) {
  if (onChip(x, y)) return MenuTap::Rules;
  const MenuRow row = menuRow(model);
  int slot = 0;
  if (ui::isInBox(x, y, row.leftOf(slot++), PILL_ROW_Y, row.width, ui::PILL_HEIGHT)) return MenuTap::Play;
  if (model.hasSave && ui::isInBox(x, y, row.leftOf(slot++), PILL_ROW_Y, row.width, ui::PILL_HEIGHT)) return MenuTap::NewGame;
  if (ui::isInBox(x, y, row.leftOf(slot), PILL_ROW_Y, row.width, ui::PILL_HEIGHT)) return MenuTap::Opponents;
  return MenuTap::Nothing;
}

// --- Between hands ---

namespace {

constexpr int SCORE_BUTTON_W = 280;

}  // namespace

void drawScore(uint8_t* frame, const ScoreModel& model) {
  ui::drawBand(frame, model.gameOver ? "GAME OVER" : "HAND OVER", nullptr, true);
  if (model.game == nullptr) return;
  const Game& game = *model.game;
  constexpr int TOP = CONTENT_TOP + 4;

  // A moon turns the whole hand round, so it gets a line of its own: without it,
  // everyone else gaining 26 looks like a mistake.
  int rowTop = TOP;
  if (game.lastHand.moon) {
    char moon[48];
    snprintf(moon, sizeof(moon), "%s SHOT THE MOON", model.seats[seatIndex(game.lastHand.shooter)].name);
    fillRoundRect(frame, SIDE_MARGIN, TOP, WIDTH - 2 * SIDE_MARGIN, 46, 8, true);
    drawTextInBox(frame, Font::Size20, SIDE_MARGIN, TOP, WIDTH - 2 * SIDE_MARGIN, 46, moon, false);
    rowTop = TOP + 56;
  }

  // Four rows and a line about the standings, between the top and the button.
  constexpr int ROW_GAP = 10;
  constexpr int NOTE_H = 44;
  constexpr int FOOT_GAP = 10;
  const int rowH = (PILL_ROW_Y - FOOT_GAP - NOTE_H - rowTop - ROW_GAP * (kSeats - 1)) / kSeats;
  const bool tied = isTied(game);
  const int best = seatIndex(leader(game));
  constexpr int ROW_W = WIDTH - 2 * SIDE_MARGIN;
  constexpr int BAR_LEFT = 250;
  constexpr int BAR_W = ROW_W - BAR_LEFT - 100;

  for (int i = 0; i < kSeats; ++i) {
    const int s = seatIndex(ORDER[i]);
    const int top = rowTop + i * (rowH + ROW_GAP);
    // At game over the winner's row is the loud one, and the bars come off: a full
    // bar would otherwise be the loser's.
    const bool champion = model.gameOver && !tied && s == best;
    if (champion) {
      fillRoundRect(frame, SIDE_MARGIN, top, ROW_W, rowH, 8, true);
    } else {
      drawRoundRectOutline(frame, SIDE_MARGIN, top, ROW_W, rowH, 8, s == seatIndex(Seat::South) ? ui::RULE : ui::HAIRLINE);
    }
    const bool ink = !champion;
    ui::drawTextLeft(frame, Font::Size20, SIDE_MARGIN + 16, top, rowH, model.seats[s].name, ink);

    char text[16];
    snprintf(text, sizeof(text), "+%d", game.lastHand.scored[s]);
    drawTextRight(frame, Font::Size20, SIDE_MARGIN + 230, top, rowH, text, ink);

    if (!model.gameOver) {
      // The race to a hundred.
      const int barX = SIDE_MARGIN + BAR_LEFT;
      const int barY = top + rowH / 2 - 9;
      drawRoundRectOutline(frame, barX, barY, BAR_W, 18, 9, ui::HAIRLINE);
      int filled = game.total[s] * BAR_W / kTargetScore;
      if (filled > BAR_W) filled = BAR_W;
      if (game.total[s] > 0 && filled < 26) filled = 26;  // so a few points read as a bar, not a smudge
      if (filled > 4) {
        fillLightGrey(frame, barX + 2, barY + 2, filled - 4, 14);
        drawRoundRectOutline(frame, barX, barY, filled, 18, 9, ui::HAIRLINE);
      }
    } else {
      static const char* const PLACES[kSeats + 1] = {"", "1ST", "2ND", "3RD", "4TH"};
      drawTextInBox(frame, Font::Size20, SIDE_MARGIN + BAR_LEFT, top, BAR_W, rowH, PLACES[placeOf(game, static_cast<Seat>(s))],
                    ink);
    }

    snprintf(text, sizeof(text), "%d", game.total[s]);
    drawTextRight(frame, Font::Size20, SIDE_MARGIN + ROW_W - 16, top, rowH, text, ink);
  }

  // Where you stand, measured against second place, never the last.
  const int me = seatIndex(Seat::South);
  int second = -1;
  for (int s = 0; s < kSeats; ++s) {
    if (s != best && (second < 0 || game.total[s] < game.total[second])) second = s;
  }
  char note[64];
  if (model.gameOver) {
    if (tied) {
      snprintf(note, sizeof(note), "TIED ON %d", game.total[best]);
    } else {
      snprintf(note, sizeof(note), "%s %s BY %d", model.seats[best].name, best == me ? "WIN" : "WINS",
               game.total[second] - game.total[best]);
    }
  } else if (tied) {
    if (game.total[me] == game.total[best]) {
      snprintf(note, sizeof(note), "LEVEL ON %d", game.total[me]);
    } else {
      int level = 0;
      for (int s = 0; s < kSeats; ++s) level += game.total[s] == game.total[best] ? 1 : 0;
      static const char* const COUNTS[kSeats + 1] = {"NOBODY", "ONE", "TWO", "THREE", "ALL FOUR"};
      snprintf(note, sizeof(note), "%s LEAD ON %d. YOU ARE %d BEHIND", COUNTS[level], game.total[best],
               game.total[me] - game.total[best]);
    }
  } else if (best == me) {
    snprintf(note, sizeof(note), "YOU LEAD BY %d", game.total[second] - game.total[me]);
  } else {
    snprintf(note, sizeof(note), "%s LEADS. YOU ARE %d BEHIND", model.seats[best].name, game.total[me] - game.total[best]);
  }
  const int noteTop = rowTop + kSeats * rowH + (kSeats - 1) * ROW_GAP + FOOT_GAP;
  ui::drawTextLeft(frame, model.gameOver ? Font::Size30 : Font::Size20, SIDE_MARGIN, noteTop, NOTE_H, note);

  ui::drawPill(frame, SIDE_MARGIN, PILL_ROW_Y, SCORE_BUTTON_W, model.gameOver ? "PLAY AGAIN" : "NEXT HAND", true);
  char rule[48];
  snprintf(rule, sizeof(rule), "LOWEST WINS. FIRST TO %d ENDS IT", kTargetScore);
  drawTextRight(frame, Font::Size14, WIDTH - SIDE_MARGIN, PILL_ROW_Y, ui::PILL_HEIGHT, rule);
}

bool scoreTapAt(int x, int y) { return ui::isInBox(x, y, SIDE_MARGIN, PILL_ROW_Y, SCORE_BUTTON_W, ui::PILL_HEIGHT); }

// --- How to play ---

namespace {

struct HowToPage {
  const char* title;
  const char* lines[5];
};

// CrossPlay's four pages, word for word.
const HowToPage HOW_TO[] = {
    {"WHAT IT COSTS",
     {"EVERY HEART YOU TAKE COSTS ONE.", "THE QUEEN OF SPADES COSTS 13.", "SO 26 POINTS GO OUT EVERY HAND.",
      "LOWEST SCORE WINS, AT 100.", nullptr}},
    {"TAKING A TRICK",
     {"THE TWO OF CLUBS OPENS A HAND.", "FOLLOW THE SUIT LED IF YOU CAN.", "HIGHEST CARD OF THAT SUIT TAKES IT",
      "AND LEADS THE NEXT TRICK.", nullptr}},
    {"THE TWO THAT CATCH PEOPLE",
     {"YOU MAY NOT LEAD A HEART UNTIL", "SOMEBODY HAS DISCARDED ONE.", "ON TRICK ONE, NO HEART AND NO",
      "QUEEN, UNLESS THAT IS ALL YOU HOLD.", "A GREY CARD IS ONE THE RULES REFUSE."}},
    {"PASSING, AND THE MOON",
     {"EACH HAND YOU PASS THREE CARDS:", "LEFT, RIGHT, ACROSS, THEN NOBODY.", "TAKE ALL 26 AND YOU SCORE NOTHING",
      "WHILE EVERYONE ELSE TAKES 26.", "THAT IS THE MOON. IT IS RARE."}},
};
constexpr int HOW_TO_PAGES = static_cast<int>(sizeof(HOW_TO) / sizeof(HOW_TO[0]));

constexpr int NEXT_W = 200;
constexpr int NEXT_LEFT = WIDTH - SIDE_MARGIN - NEXT_W;

}  // namespace

int howToPages() { return HOW_TO_PAGES; }

void drawHowTo(uint8_t* frame, int page) {
  if (page < 0 || page >= HOW_TO_PAGES) page = 0;
  const HowToPage& text = HOW_TO[page];
  char mark[16];
  snprintf(mark, sizeof(mark), "%d OF %d", page + 1, HOW_TO_PAGES);
  ui::drawBand(frame, "HOW TO PLAY", mark, true);

  int lines = 0;
  while (lines < 5 && text.lines[lines] != nullptr) ++lines;
  // The block is centred in the room between the band and the button.
  constexpr int TITLE_H = 56;
  constexpr int LINE_H = 42;
  const int block = TITLE_H + 18 + lines * LINE_H;
  int top = CONTENT_TOP + ((PILL_ROW_Y - 16 - CONTENT_TOP) - block) / 2;
  ui::drawTextLeft(frame, Font::Size30, SIDE_MARGIN + 16, top, TITLE_H, text.title);
  top += TITLE_H + 18;
  for (int i = 0; i < lines; ++i) ui::drawTextLeft(frame, Font::Size20, SIDE_MARGIN + 16, top + i * LINE_H, 38, text.lines[i]);

  ui::drawPill(frame, NEXT_LEFT, PILL_ROW_Y, NEXT_W, page + 1 < HOW_TO_PAGES ? "NEXT" : "GOT IT", true);
}

bool howToTapAt(int x, int y) { return ui::isInBox(x, y, NEXT_LEFT, PILL_ROW_Y, NEXT_W, ui::PILL_HEIGHT); }

}  // namespace heartsui
