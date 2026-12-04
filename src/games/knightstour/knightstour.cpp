#include "knightstour.h"

#include <Arduino.h>

#include <cstdio>

#include "core/graphics.h"
#include "core/storage.h"
#include "core/text.h"
#include "knightstour_flow.h"
#include "knightstour_icon.h"
#include "knightstour_knight.h"
#include "knightstour_layout.h"
#include "knightstour_rules.h"
#include "knightstour_save.h"
#include "ui/ui.h"

namespace kt = knightstour;

namespace {

constexpr const char* SAVE_FILE = "knightstour";

// From the top: the status capsule, the board, a message line, and four pills.
constexpr int MARGIN = 16;
constexpr int GAP = 12;
constexpr int INNER_WIDTH = SCREEN_WIDTH - 2 * MARGIN;
constexpr int MESSAGE_TOP = kt::kGridTop + kt::kGridSide + 8;
constexpr int MESSAGE_HEIGHT = 28;
constexpr int BUTTON_TOP = SCREEN_HEIGHT - MARGIN - ui::PILL_HEIGHT;
constexpr int BUTTONS = 4;
constexpr int BUTTON_GAP = 8;
static_assert(kt::kScreenWidth == SCREEN_WIDTH, "the layout's screen is the panel's");
static_assert(kt::kStatusTop == ui::CONTENT_TOP, "the capsule starts with the content");
static_assert(MESSAGE_TOP + MESSAGE_HEIGHT <= BUTTON_TOP - GAP, "the message line fits above the pills");

// The MORE page: a row a size with its record, and HOW TO PLAY at the bottom.
constexpr int ROW_STEP = ui::ROW_HEIGHT + ui::ROW_GAP;

enum Button { UNDO, HINT, NEW, MORE };

const char* const LABELS[BUTTONS] = {"UNDO", "HINT", "NEW", "MORE"};

// Each pill is as wide as its label needs at the pills' cut, with what's left shared out, so all
// four labels are the same size.
int buttonWidth(int b) {
  int spare = INNER_WIDTH - (BUTTONS - 1) * BUTTON_GAP;
  for (int k = 0; k < BUTTONS; k++) spare -= textWidth(Font::Size14, LABELS[k]) + 2 * ui::PILL_RADIUS;
  return textWidth(Font::Size14, LABELS[b]) + 2 * ui::PILL_RADIUS + spare / BUTTONS;
}

int buttonLeft(int b) {
  int left = MARGIN;
  for (int k = 0; k < b; k++) left += buttonWidth(k) + BUTTON_GAP;
  return left;
}

// After the source's README.
constexpr const char* RULES_TEXT[] = {
    "MOVE A CHESS KNIGHT SO THAT IT VISITS EVERY SQUARE OF THE BOARD EXACTLY ONCE. A KNIGHT JUMPS TWO SQUARES ONE "
    "WAY AND ONE ACROSS, AN L SHAPE.",
    "TAP ANY SQUARE TO PLACE THE KNIGHT. THE SQUARES IT CAN JUMP TO CARRY A RING, AND THE SQUARES IT HAS VISITED SHOW "
    "THEIR MOVE NUMBER.",
    "HINT FRAMES THE JUMP WITH THE FEWEST JUMPS ONWARD, WARNSDORFF'S RULE. FOLLOWING IT USUALLY COMPLETES THE TOUR.",
    "WHEN THE KNIGHT IS STUCK, UNDO STEPS BACK. MORE KEEPS YOUR BEST AND YOUR COMPLETE TOURS FOR EACH SIZE.",
};

class KnightsTour final : public Game {
 public:
  const char* name() const override { return "KNIGHT'S TOUR"; }
  const uint8_t* icon() const override { return knightstourIcon::ICON; }

  void open() override {
    if (!loaded_) {
      loaded_ = true;
      kt::newBoard(state_);
      load();
      return;
    }
    state_.view = kt::View::Board;
  }

  TapResult onTap(int x, int y) override {
    if (ui::isOnBack(x, y)) {
      if (state_.view != kt::View::Board) return apply(kt::closePage(state_));
      return TapResult::Leave;
    }
    switch (state_.view) {
      case kt::View::Rules:
        if (ui::isInBox(x, y, MARGIN, BUTTON_TOP, INNER_WIDTH, ui::PILL_HEIGHT)) return apply(kt::closePage(state_));
        return TapResult::Nothing;
      case kt::View::More:
        return tapMore(x, y);
      case kt::View::Board:
        break;
    }
    for (int b = 0; b < BUTTONS; b++) {
      if (!ui::isInBox(x, y, buttonLeft(b), BUTTON_TOP, buttonWidth(b), ui::PILL_HEIGHT)) continue;
      switch (static_cast<Button>(b)) {
        case UNDO:
          return apply(kt::undo(state_));
        case HINT:
          return apply(kt::showHint(state_));
        case NEW:
          return apply(kt::startNew(state_));
        case MORE:
          return apply(kt::openMore(state_));
      }
    }
    return apply(kt::tapCell(state_, kt::cellAt(layout(), x, y)));
  }

  void draw(uint8_t* frame) override {
    switch (state_.view) {
      case kt::View::Rules:
        drawRules(frame);
        return;
      case kt::View::More:
        drawMore(frame);
        return;
      case kt::View::Board:
        break;
    }
    ui::drawBand(frame, name(), nullptr, true);
    const kt::Board& b = state_.board;
    const bool over = kt::ended(state_);
    // Outlined while playing, and solid once the knight has nowhere to go, with the full refresh.
    char text[64];
    if (over) {
      if (kt::complete(b)) {
        std::snprintf(text, sizeof(text), "TOUR COMPLETE!  %d/%d", b.length, kt::cells(b));
      } else {
        std::snprintf(text, sizeof(text), "STUCK AT %d/%d", b.length, kt::cells(b));
      }
      fillRect(frame, MARGIN, kt::kStatusTop, INNER_WIDTH, kt::kStatusHeight, true);
    } else {
      std::snprintf(text, sizeof(text), "%s   VISITED %d/%d", kt::sizeLabel(state_.size), b.length, kt::cells(b));
      drawRectOutline(frame, MARGIN, kt::kStatusTop, INNER_WIDTH, kt::kStatusHeight, 2);
    }
    drawTextInBox(frame, Font::Size20, MARGIN, kt::kStatusTop, INNER_WIDTH, kt::kStatusHeight, text, !over);

    drawBoard(frame);

    const char* message = messageText();
    const Font messageFont = textWidth(Font::Size14, message) <= INNER_WIDTH ? Font::Size14 : Font::Size10;
    drawTextInBox(frame, messageFont, MARGIN, MESSAGE_TOP, INNER_WIDTH, MESSAGE_HEIGHT, message);

    for (int k = 0; k < BUTTONS; k++) {
      const bool can = k == UNDO ? kt::canUndo(state_) : k == HINT ? kt::canHint(state_) : k == NEW ? kt::canNew(state_) : true;
      if (can) {
        ui::drawPill(frame, buttonLeft(k), BUTTON_TOP, buttonWidth(k), LABELS[k], true);
      } else {
        ui::drawDimmedPill(frame, buttonLeft(k), BUTTON_TOP, buttonWidth(k), LABELS[k]);
      }
    }
  }

  bool saveFailed() const override { return saveFailed_; }
  void retrySave() override { persist(); }

 private:
  kt::Layout layout() const { return kt::layoutFor(state_.board.n); }

  TapResult tapMore(int x, int y) {
    for (int k = 0; k < kt::kSizes; k++) {
      if (ui::isInBox(x, y, ui::MARGIN, ui::CONTENT_TOP + k * ROW_STEP, SCREEN_WIDTH - 2 * ui::MARGIN, ui::ROW_HEIGHT)) {
        return apply(kt::chooseSize(state_, k));
      }
    }
    if (ui::isInBox(x, y, MARGIN, BUTTON_TOP, INNER_WIDTH, ui::PILL_HEIGHT)) return apply(kt::openRules(state_));
    return TapResult::Nothing;
  }

  TapResult apply(kt::Change change) {
    switch (change) {
      case kt::Change::None:
        return TapResult::Nothing;
      case kt::Change::View:
        return TapResult::Redraw;
      case kt::Change::Move:
        persist();
        return TapResult::Redraw;
      case kt::Change::NewBoard:
      case kt::Change::Ended:
        persist();
        return TapResult::RedrawFull;
    }
    return TapResult::Nothing;
  }

  const char* messageText() const {
    const kt::Board& b = state_.board;
    if (kt::ended(state_)) return kt::complete(b) ? "EVERY SQUARE VISITED! NEW FOR ANOTHER." : "NO MORE MOVES. UNDO OR NEW.";
    switch (state_.message) {
      case kt::Message::CannotJump:
        return "A KNIGHT CANNOT JUMP THERE.";
      case kt::Message::Visited:
        return "ALREADY VISITED.";
      case kt::Message::Hint:
        return "HINT: JUMP TO THE FRAMED SQUARE.";
      case kt::Message::Help:
        break;
    }
    return b.length == 0 ? "TAP ANY SQUARE TO PLACE THE KNIGHT." : "TAP A RINGED SQUARE TO JUMP.";
  }

  // As the source draws it: the grid; each visited square's move number; a ring on each square the
  // knight can jump to; the knight on its square; and a frame on the hint.
  void drawBoard(uint8_t* frame) {
    const kt::Board& b = state_.board;
    const kt::Layout l = layout();
    const int side = l.n * l.cell;
    for (int k = 1; k < l.n; k++) {
      fillRect(frame, l.left + k * l.cell, l.top, ui::HAIRLINE, side, true);
      fillRect(frame, l.left, l.top + k * l.cell, side, ui::HAIRLINE, true);
    }
    drawRectOutline(frame, l.left - ui::RULE, l.top - ui::RULE, side + 2 * ui::RULE, side + 2 * ui::RULE, ui::RULE);

    const int knight = kt::here(b);
    int targets[8];
    const int targetCount = knight >= 0 ? kt::movesFrom(b, knight, targets) : 0;
    const Font font = l.cell >= 70 ? Font::Size30 : Font::Size20;
    for (int cell = 0; cell < kt::cells(b); cell++) {
      const int left = l.left + (cell % l.n) * l.cell;
      const int top = l.top + (cell / l.n) * l.cell;
      if (cell == knight) {
        const int inset = (l.cell - knightstourKnight::SIZE) / 2;
        drawIcon(frame, knightstourKnight::KNIGHT, knightstourKnight::SIZE, knightstourKnight::SIZE, left + inset, top + inset);
      } else if (b.order[cell] != 0) {
        char number[4];
        std::snprintf(number, sizeof(number), "%d", b.order[cell]);
        drawTextInBox(frame, font, left, top, l.cell, l.cell, number);
      }
    }
    for (int k = 0; k < targetCount; k++) {
      const int cell = targets[k];
      drawRing(frame, l.left + (cell % l.n) * l.cell + l.cell / 2, l.top + (cell / l.n) * l.cell + l.cell / 2, l.cell / 5, 3, true);
    }
    if (state_.hintCell >= 0) {
      const int cell = state_.hintCell;
      drawRectOutline(frame, l.left + (cell % l.n) * l.cell + 4, l.top + (cell / l.n) * l.cell + 4, l.cell - 7, l.cell - 7, ui::FRAME);
    }
  }

  // A row a size with its best and complete tours, the one you're on framed; then HOW TO PLAY.
  void drawMore(uint8_t* frame) {
    ui::drawBand(frame, "MORE", nullptr, true);
    const int width = SCREEN_WIDTH - 2 * ui::MARGIN;
    for (int k = 0; k < kt::kSizes; k++) {
      const int top = ui::CONTENT_TOP + k * ROW_STEP;
      ui::drawRow(frame, top, kt::sizeLabel(k), nullptr);
      if (k == state_.size) drawRectOutline(frame, ui::MARGIN, top, width, ui::ROW_HEIGHT, ui::FRAME);
      char text[40];
      const int n = kt::sideOf(k);
      std::snprintf(text, sizeof(text), "BEST %d/%d   TOURS %d", state_.best[k], n * n, state_.tours[k]);
      const int w = textWidth(Font::Size14, text);
      ui::drawTextLeft(frame, Font::Size14, ui::MARGIN + width - 14 - w, top, ui::ROW_HEIGHT, text);
    }
    drawTextInBox(frame, Font::Size14, MARGIN, ui::CONTENT_TOP + kt::kSizes * ROW_STEP + 8, INNER_WIDTH, 28,
                  "A NEW SIZE STARTS AN EMPTY BOARD.");
    ui::drawPill(frame, MARGIN, BUTTON_TOP, INNER_WIDTH, "HOW TO PLAY", true);
  }

  void drawRules(uint8_t* frame) {
    ui::drawBand(frame, "HOW TO PLAY", nullptr, true);
    constexpr int PARAGRAPH_GAP = 16;
    const int room = BUTTON_TOP - GAP - ui::CONTENT_TOP;
    int needed = 0;
    for (const char* paragraph : RULES_TEXT) needed += wrappedHeight(Font::Size20, INNER_WIDTH, paragraph) + PARAGRAPH_GAP;
    const Font font = needed - PARAGRAPH_GAP <= room ? Font::Size20 : Font::Size14;
    int top = ui::CONTENT_TOP;
    for (const char* paragraph : RULES_TEXT) top += drawWrapped(frame, font, MARGIN, top, INNER_WIDTH, paragraph) + PARAGRAPH_GAP;
    ui::drawPill(frame, MARGIN, BUTTON_TOP, INNER_WIDTH, "PLAY", true);
  }

  void load() {
    if (!storage::ready()) return;
    uint8_t data[kt::SAVE_MAX];
    uint8_t version = 0;
    size_t size = 0;
    if (storage::load(SAVE_FILE, version, data, sizeof(data), size) && !kt::unpack(version, data, size, state_)) {
      Serial.println("Ignoring saved Knight's Tour game");
    }
  }

  // The size, each size's record and the knight's path, on every change.
  void persist() {
    if (!storage::ready()) {
      saveFailed_ = false;
      return;
    }
    uint8_t data[kt::SAVE_MAX];
    const size_t size = kt::pack(state_, data);
    saveFailed_ = !storage::save(SAVE_FILE, kt::SAVE_VERSION, data, size);
  }

  kt::State state_{};
  bool loaded_ = false;
  bool saveFailed_ = false;
};

}  // namespace

Game& knightsTourGame() {
  static KnightsTour game;
  return game;
}
