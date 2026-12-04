#include "shikaku.h"

#include <Arduino.h>

#include <cstdio>

#include "core/graphics.h"
#include "core/storage.h"
#include "core/text.h"
#include "shikaku_flow.h"
#include "shikaku_icon.h"
#include "shikaku_layout.h"
#include "shikaku_rules.h"
#include "shikaku_save.h"
#include "ui/ui.h"

namespace sk = shikaku;

namespace {

constexpr const char* SAVE_FILE = "shikaku";

// From the top: the status capsule, the board, a message line, and four pills.
constexpr int MARGIN = 16;
constexpr int GAP = 12;
constexpr int INNER_WIDTH = SCREEN_WIDTH - 2 * MARGIN;
constexpr int MESSAGE_TOP = sk::kGridTop + sk::kGridSide + 8;
constexpr int MESSAGE_HEIGHT = 28;
constexpr int BUTTON_TOP = SCREEN_HEIGHT - MARGIN - ui::PILL_HEIGHT;
constexpr int BUTTONS = 4;
constexpr int TICK = 20;  // the tick on a board solved before
constexpr int BUTTON_GAP = 8;
constexpr int HALF_WIDTH = (INNER_WIDTH - GAP) / 2;
static_assert(sk::kScreenWidth == SCREEN_WIDTH, "the layout's screen is the panel's");
static_assert(sk::kStatusTop == ui::CONTENT_TOP, "the capsule starts with the content");
static_assert(MESSAGE_TOP + MESSAGE_HEIGHT <= BUTTON_TOP - GAP, "the message line fits above the pills");

// The MORE page: a row a size, the board you're on, and the lesser actions at the bottom.
constexpr int ROW_STEP = ui::ROW_HEIGHT + ui::ROW_GAP;
constexpr int MORE_LINE_TOP = ui::CONTENT_TOP + sk::kSizes * ROW_STEP + 8;

enum Button { UNDO, RESTART, NEXT, MORE };

const char* const LABELS[BUTTONS] = {"UNDO", "RESTART", "NEXT", "MORE"};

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

// The source's three pages of how to play, with PocketPlay's swipe and UNDO in the third.
constexpr const char* RULES_TEXT[] = {
    "CUT THE WHOLE GRID INTO RECTANGLES. EACH RECTANGLE HOLDS EXACTLY ONE NUMBER, AND THAT NUMBER IS HOW MANY "
    "SQUARES IT COVERS.",
    "A 6 CAN BE 1 BY 6, 2 BY 3, 3 BY 2 OR 6 BY 1. A 5 OR A 7 CAN ONLY BE A STRAIGHT STRIP. NO SQUARE IS LEFT OVER "
    "AND NO TWO RECTANGLES OVERLAP.",
    "TAP ONE CORNER OF A RECTANGLE, THEN THE OPPOSITE CORNER, OR SWIPE FROM ONE TO THE OTHER. TAP A RECTANGLE TO "
    "TAKE IT AWAY. A RIGHT ONE TURNS GREY. BEGIN WITH NUMBERS IN CORNERS AND WITH THE BIG ONES: THEY HAVE THE FEWEST "
    "PLACES TO FIT.",
};

// One dot in four: the only grey.
void shade(uint8_t* frame, int left, int top, int width, int height) {
  for (int y = top; y < top + height; y++) {
    for (int x = left; x < left + width; x++) {
      if (x % 2 == 0 && y % 2 == 0) setPixel(frame, x, y, true);
    }
  }
}

// Corner brackets inside a cell: the corner waiting for its second.
void drawBrackets(uint8_t* frame, int left, int top, int size, int arm, int thick) {
  const int right = left + size - thick;
  const int bottom = top + size - thick;
  fillRect(frame, left, top, arm, thick, true);
  fillRect(frame, left, top, thick, arm, true);
  fillRect(frame, left + size - arm, top, arm, thick, true);
  fillRect(frame, right, top, thick, arm, true);
  fillRect(frame, left, bottom, arm, thick, true);
  fillRect(frame, left, top + size - arm, thick, arm, true);
  fillRect(frame, left + size - arm, bottom, arm, thick, true);
  fillRect(frame, right, top + size - arm, thick, arm, true);
}

class Shikaku final : public Game {
 public:
  const char* name() const override { return "SHIKAKU"; }
  const uint8_t* icon() const override { return shikakuIcon::ICON; }

  void open() override {
    if (!loaded_) {
      loaded_ = true;
      sk::loadPuzzle(state_);
      load();
      return;
    }
    state_.view = sk::View::Board;
    state_.board.anchorX = state_.board.anchorY = -1;
  }

  TapResult onTap(int x, int y) override {
    if (ui::isOnBack(x, y)) {
      if (state_.view != sk::View::Board) return apply(sk::closePage(state_));
      return TapResult::Leave;
    }
    switch (state_.view) {
      case sk::View::Rules:
        if (ui::isInBox(x, y, MARGIN, BUTTON_TOP, INNER_WIDTH, ui::PILL_HEIGHT)) return apply(sk::closePage(state_));
        return TapResult::Nothing;
      case sk::View::More:
        return tapMore(x, y);
      case sk::View::Board:
        break;
    }
    for (int b = 0; b < BUTTONS; b++) {
      if (!ui::isInBox(x, y, buttonLeft(b), BUTTON_TOP, buttonWidth(b), ui::PILL_HEIGHT)) continue;
      switch (static_cast<Button>(b)) {
        case UNDO:
          return apply(sk::undo(state_));
        case RESTART:
          return apply(sk::restart(state_));
        case NEXT:
          return apply(sk::stepPuzzle(state_, 1));
        case MORE:
          return apply(sk::openMore(state_));
      }
    }
    return apply(sk::tapCell(state_, sk::cellAt(layout(), x, y)));
  }

  // A finger drawn from one corner to the other. Both ends must be on the board.
  TapResult onSwipe(int fromX, int fromY, int toX, int toY) override {
    if (state_.view != sk::View::Board) return TapResult::Nothing;
    const sk::Layout l = layout();
    return apply(sk::swipe(state_, sk::cellAt(l, fromX, fromY), sk::cellAt(l, toX, toY)));
  }

  // The previous and next board, as Hashi's.
  TapResult onUpPressed() override { return state_.view == sk::View::Board ? apply(sk::stepPuzzle(state_, -1)) : TapResult::Nothing; }
  TapResult onDownPressed() override { return state_.view == sk::View::Board ? apply(sk::stepPuzzle(state_, 1)) : TapResult::Nothing; }

  void draw(uint8_t* frame) override {
    switch (state_.view) {
      case sk::View::Rules:
        drawRules(frame);
        return;
      case sk::View::More:
        drawMore(frame);
        return;
      case sk::View::Board:
        break;
    }
    ui::drawBand(frame, name(), nullptr, true);
    const bool won = sk::isSolved(state_);
    // Outlined while playing, and solid once solved, with the full refresh.
    char text[64];
    const char* label = sk::sizeLabel(state_.level);
    const int number = state_.place[state_.level] + 1;
    if (won) {
      std::snprintf(text, sizeof(text), "SOLVED!  %s  %d/%d", label, number, sk::kPerSize);
      fillRect(frame, MARGIN, sk::kStatusTop, INNER_WIDTH, sk::kStatusHeight, true);
    } else {
      // How many you've solved is on MORE, as in Hashi.
      std::snprintf(text, sizeof(text), "%s   %d/%d", label, number, sk::kPerSize);
      drawRectOutline(frame, MARGIN, sk::kStatusTop, INNER_WIDTH, sk::kStatusHeight, 2);
    }
    // A tick on a board solved before, met again unsolved.
    const bool ticked = !won && sk::isDone(state_, state_.level, state_.place[state_.level]);
    const int textRoom = ticked ? INNER_WIDTH - TICK - 20 : INNER_WIDTH;
    drawTextInBox(frame, Font::Size20, MARGIN, sk::kStatusTop, textRoom, sk::kStatusHeight, text, !won);
    if (ticked) ui::drawTick(frame, MARGIN + INNER_WIDTH - 12 - TICK, sk::kStatusTop + (sk::kStatusHeight - TICK) / 2, TICK);

    drawBoard(frame);

    const char* message = won                      ? "SOLVED! NEXT FOR ANOTHER."
                          : sk::hasAnchor(state_) ? "NOW TAP THE OPPOSITE CORNER."
                                                  : "TAP TWO CORNERS, OR SWIPE ACROSS.";
    drawTextInBox(frame, Font::Size14, MARGIN, MESSAGE_TOP, INNER_WIDTH, MESSAGE_HEIGHT, message);

    for (int k = 0; k < BUTTONS; k++) {
      const bool can = k == UNDO ? sk::canUndo(state_) : k == RESTART ? sk::canRestart(state_) : true;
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
  sk::Layout layout() const { return sk::layoutFor(state_.board.b.w); }

  TapResult tapMore(int x, int y) {
    for (int l = 0; l < sk::kSizes; l++) {
      if (ui::isInBox(x, y, ui::MARGIN, ui::CONTENT_TOP + l * ROW_STEP, SCREEN_WIDTH - 2 * ui::MARGIN, ui::ROW_HEIGHT)) {
        return apply(sk::chooseLevel(state_, l));
      }
    }
    if (ui::isInBox(x, y, MARGIN, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) return apply(sk::stepPuzzle(state_, -1));
    if (ui::isInBox(x, y, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) return apply(sk::openRules(state_));
    return TapResult::Nothing;
  }

  TapResult apply(sk::Change change) {
    switch (change) {
      case sk::Change::None:
        return TapResult::Nothing;
      case sk::Change::View:
        return TapResult::Redraw;
      case sk::Change::Move:
        persist();
        return TapResult::Redraw;
      case sk::Change::NewPuzzle:
      case sk::Change::Solved:
        persist();
        return TapResult::RedrawFull;
    }
    return TapResult::Nothing;
  }

  // As the source draws it: right rectangles shaded, so what's left to cut stands out white; the
  // grid; a frame round every rectangle; each number on a white disc; and brackets on a corner
  // waiting for its second.
  void drawBoard(uint8_t* frame) {
    const sk::Shikaku& s = state_.board;
    const sk::Layout l = layout();
    const int side = l.n * l.cell;
    for (int i = 0; i < s.count; i++) {
      const sk::Shikaku::Rect& r = s.rects[i];
      if (s.good(i)) shade(frame, l.left + r.x * l.cell, l.top + r.y * l.cell, r.w * l.cell, r.h * l.cell);
    }
    for (int k = 1; k < l.n; k++) {
      fillRect(frame, l.left + k * l.cell, l.top, ui::HAIRLINE, side, true);
      fillRect(frame, l.left, l.top + k * l.cell, side, ui::HAIRLINE, true);
    }
    drawRectOutline(frame, l.left - ui::RULE, l.top - ui::RULE, side + 2 * ui::RULE, side + 2 * ui::RULE, ui::RULE);
    for (int i = 0; i < s.count; i++) {
      const sk::Shikaku::Rect& r = s.rects[i];
      drawRoundRectOutline(frame, l.left + r.x * l.cell + 3, l.top + r.y * l.cell + 3, r.w * l.cell - 5, r.h * l.cell - 5, 6, ui::FRAME);
    }
    const Font font = l.cell >= 56 ? Font::Size30 : Font::Size20;
    const int radius = l.cell / 2 - 7;
    for (int y = 0; y < s.b.h; y++) {
      for (int x = 0; x < s.b.w; x++) {
        const char ch = s.b.at(x, y);
        if (ch == '.') continue;
        const int cx = l.left + x * l.cell + l.cell / 2;
        const int cy = l.top + y * l.cell + l.cell / 2;
        fillRoundRect(frame, cx - radius, cy - radius, 2 * radius + 1, 2 * radius + 1, radius, false);
        char digits[8];
        std::snprintf(digits, sizeof(digits), "%d", ch - '0');
        drawTextInBox(frame, font, cx - radius, cy - radius, 2 * radius + 1, 2 * radius + 1, digits);
      }
    }
    if (sk::hasAnchor(state_)) {
      drawBrackets(frame, l.left + s.anchorX * l.cell + 4, l.top + s.anchorY * l.cell + 4, l.cell - 7, l.cell / 3, ui::FRAME);
    }
  }

  // A row a size with how many you've solved, the one you're on framed; then the lesser actions.
  void drawMore(uint8_t* frame) {
    ui::drawBand(frame, "MORE", nullptr, true);
    const int width = SCREEN_WIDTH - 2 * ui::MARGIN;
    for (int l = 0; l < sk::kSizes; l++) {
      const int top = ui::CONTENT_TOP + l * ROW_STEP;
      ui::drawRow(frame, top, sk::sizeLabel(l), nullptr);
      if (l == state_.level) drawRectOutline(frame, ui::MARGIN, top, width, ui::ROW_HEIGHT, ui::FRAME);
      char text[24];
      std::snprintf(text, sizeof(text), "SOLVED %d/%d", sk::doneCount(state_, l), sk::kPerSize);
      const int w = textWidth(Font::Size14, text);
      ui::drawTextLeft(frame, Font::Size14, ui::MARGIN + width - 14 - w, top, ui::ROW_HEIGHT, text);
    }
    char line[64];
    std::snprintf(line, sizeof(line), "%s: BOARD %d OF %d.", sk::sizeLabel(state_.level), state_.place[state_.level] + 1, sk::kPerSize);
    drawTextInBox(frame, Font::Size20, MARGIN, MORE_LINE_TOP, INNER_WIDTH, 40, line);
    ui::drawPill(frame, MARGIN, BUTTON_TOP, HALF_WIDTH, "PREVIOUS", true);
    ui::drawPill(frame, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, "HOW TO PLAY", true);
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
    uint8_t data[sk::SAVE_MAX];
    uint8_t version = 0;
    size_t size = 0;
    if (storage::load(SAVE_FILE, version, data, sizeof(data), size) && !sk::unpack(version, data, size, state_)) {
      Serial.println("Ignoring saved Shikaku game");
    }
  }

  // Your place in every size and the rectangles on the board, on every change.
  void persist() {
    if (!storage::ready()) {
      saveFailed_ = false;
      return;
    }
    uint8_t data[sk::SAVE_MAX];
    const size_t size = sk::pack(state_, data);
    saveFailed_ = !storage::save(SAVE_FILE, sk::SAVE_VERSION, data, size);
  }

  sk::State state_{};
  bool loaded_ = false;
  bool saveFailed_ = false;
};

}  // namespace

Game& shikakuGame() {
  static Shikaku game;
  return game;
}
