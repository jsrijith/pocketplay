#include "akari.h"

#include <Arduino.h>

#include <cstdio>

#include "akari_flow.h"
#include "akari_icon.h"
#include "akari_layout.h"
#include "akari_rules.h"
#include "akari_save.h"
#include "core/graphics.h"
#include "core/storage.h"
#include "core/text.h"
#include "ui/ui.h"

namespace ak = akari;

namespace {

constexpr const char* SAVE_FILE = "akari";

// From the top: the status capsule, the board, a message line, and four pills. As Shikaku's.
constexpr int MARGIN = 16;
constexpr int GAP = 12;
constexpr int INNER_WIDTH = SCREEN_WIDTH - 2 * MARGIN;
constexpr int MESSAGE_TOP = ak::kGridTop + ak::kGridSide + 8;
constexpr int MESSAGE_HEIGHT = 28;
constexpr int BUTTON_TOP = SCREEN_HEIGHT - MARGIN - ui::PILL_HEIGHT;
constexpr int BUTTONS = 4;
constexpr int TICK = 20;  // the tick on a board solved before
constexpr int BUTTON_GAP = 8;
constexpr int HALF_WIDTH = (INNER_WIDTH - GAP) / 2;
static_assert(ak::kScreenWidth == SCREEN_WIDTH, "the layout's screen is the panel's");
static_assert(ak::kStatusTop == ui::CONTENT_TOP, "the capsule starts with the content");
static_assert(MESSAGE_TOP + MESSAGE_HEIGHT <= BUTTON_TOP - GAP, "the message line fits above the pills");

// The MORE page: a row a size, the board you're on, and the lesser actions at the bottom.
constexpr int ROW_STEP = ui::ROW_HEIGHT + ui::ROW_GAP;
constexpr int MORE_LINE_TOP = ui::CONTENT_TOP + ak::kSizes * ROW_STEP + 8;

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

// The source's three pages of how to play, with what the grey and the bar mean added to the third.
constexpr const char* RULES_TEXT[] = {
    "PUT BULBS ON WHITE SQUARES UNTIL EVERY WHITE SQUARE IS LIT. A BULB LIGHTS ITS ROW AND ITS COLUMN, AS FAR AS "
    "THE NEXT BLACK SQUARE.",
    "NO BULB MAY SHINE ON ANOTHER BULB. A NUMBER ON A BLACK SQUARE SAYS HOW MANY BULBS TOUCH ITS FOUR SIDES; "
    "CORNERS DO NOT COUNT.",
    "TAP A SQUARE FOR A BULB. TAP AGAIN FOR A DOT, YOUR NOTE THAT NO BULB GOES THERE, AND ONCE MORE TO CLEAR IT. "
    "UNLIT SQUARES ARE GREY, AND A BULB ANOTHER CAN SEE IS BARRED. BEGIN WITH THE 4S AND THE 0S, THEN LOOK FOR A "
    "SQUARE ONLY ONE BULB COULD EVER LIGHT.",
};

// One dot in four: the only grey.
void shade(uint8_t* frame, int left, int top, int width, int height) {
  for (int y = top; y < top + height; y++) {
    for (int x = left; x < left + width; x++) {
      if (x % 2 == 0 && y % 2 == 0) setPixel(frame, x, y, true);
    }
  }
}

void disc(uint8_t* frame, int cx, int cy, int r, bool black) { drawRing(frame, cx, cy, r, r, black); }

class Akari final : public Game {
 public:
  const char* name() const override { return "AKARI"; }
  const uint8_t* icon() const override { return akariIcon::ICON; }

  void open() override {
    if (!loaded_) {
      loaded_ = true;
      ak::loadPuzzle(state_);
      load();
      return;
    }
    state_.view = ak::View::Board;
  }

  TapResult onTap(int x, int y) override {
    if (ui::isOnBack(x, y)) {
      if (state_.view != ak::View::Board) return apply(ak::closePage(state_));
      return TapResult::Leave;
    }
    switch (state_.view) {
      case ak::View::Rules:
        if (ui::isInBox(x, y, MARGIN, BUTTON_TOP, INNER_WIDTH, ui::PILL_HEIGHT)) return apply(ak::closePage(state_));
        return TapResult::Nothing;
      case ak::View::More:
        return tapMore(x, y);
      case ak::View::Board:
        break;
    }
    for (int b = 0; b < BUTTONS; b++) {
      if (!ui::isInBox(x, y, buttonLeft(b), BUTTON_TOP, buttonWidth(b), ui::PILL_HEIGHT)) continue;
      switch (static_cast<Button>(b)) {
        case UNDO:
          return apply(ak::undo(state_));
        case RESTART:
          return apply(ak::restart(state_));
        case NEXT:
          return apply(ak::stepPuzzle(state_, 1));
        case MORE:
          return apply(ak::openMore(state_));
      }
    }
    return apply(ak::tapCell(state_, ak::cellAt(layout(), x, y)));
  }

  // The previous and next board, as Shikaku's.
  TapResult onUpPressed() override { return state_.view == ak::View::Board ? apply(ak::stepPuzzle(state_, -1)) : TapResult::Nothing; }
  TapResult onDownPressed() override { return state_.view == ak::View::Board ? apply(ak::stepPuzzle(state_, 1)) : TapResult::Nothing; }

  void draw(uint8_t* frame) override {
    switch (state_.view) {
      case ak::View::Rules:
        drawRules(frame);
        return;
      case ak::View::More:
        drawMore(frame);
        return;
      case ak::View::Board:
        break;
    }
    ui::drawBand(frame, name(), nullptr, true);
    const bool won = ak::isSolved(state_);
    // Outlined while playing, and solid once solved, with the full refresh.
    char text[64];
    const char* label = ak::sizeLabel(state_.level);
    const int number = state_.place[state_.level] + 1;
    if (won) {
      std::snprintf(text, sizeof(text), "SOLVED!  %s  %d/%d", label, number, ak::kPerSize);
      fillRect(frame, MARGIN, ak::kStatusTop, INNER_WIDTH, ak::kStatusHeight, true);
    } else {
      std::snprintf(text, sizeof(text), "%s   %d/%d", label, number, ak::kPerSize);
      drawRectOutline(frame, MARGIN, ak::kStatusTop, INNER_WIDTH, ak::kStatusHeight, 2);
    }
    // A tick on a board solved before, met again unsolved.
    const bool ticked = !won && ak::isDone(state_, state_.level, state_.place[state_.level]);
    const int textRoom = ticked ? INNER_WIDTH - TICK - 20 : INNER_WIDTH;
    drawTextInBox(frame, Font::Size20, MARGIN, ak::kStatusTop, textRoom, ak::kStatusHeight, text, !won);
    if (ticked) ui::drawTick(frame, MARGIN + INNER_WIDTH - 12 - TICK, ak::kStatusTop + (ak::kStatusHeight - TICK) / 2, TICK);

    drawBoard(frame);

    const char* message = won                      ? "SOLVED! NEXT FOR ANOTHER."
                          : ak::anyClash(state_)  ? "A BARRED BULB SHINES ON ANOTHER."
                                                  : "TAP A SQUARE: BULB, DOT, NOTHING.";
    drawTextInBox(frame, Font::Size14, MARGIN, MESSAGE_TOP, INNER_WIDTH, MESSAGE_HEIGHT, message);

    for (int k = 0; k < BUTTONS; k++) {
      const bool can = k == UNDO ? ak::canUndo(state_) : k == RESTART ? ak::canRestart(state_) : true;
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
  ak::Layout layout() const { return ak::layoutFor(state_.board.b.w); }

  TapResult tapMore(int x, int y) {
    for (int l = 0; l < ak::kSizes; l++) {
      if (ui::isInBox(x, y, ui::MARGIN, ui::CONTENT_TOP + l * ROW_STEP, SCREEN_WIDTH - 2 * ui::MARGIN, ui::ROW_HEIGHT)) {
        return apply(ak::chooseLevel(state_, l));
      }
    }
    if (ui::isInBox(x, y, MARGIN, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) return apply(ak::stepPuzzle(state_, -1));
    if (ui::isInBox(x, y, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) return apply(ak::openRules(state_));
    return TapResult::Nothing;
  }

  TapResult apply(ak::Change change) {
    switch (change) {
      case ak::Change::None:
        return TapResult::Nothing;
      case ak::Change::View:
        return TapResult::Redraw;
      case ak::Change::Move:
        persist();
        return TapResult::Redraw;
      case ak::Change::NewPuzzle:
      case ak::Change::Solved:
        persist();
        return TapResult::RedrawFull;
    }
    return TapResult::Nothing;
  }

  // As the source draws it: black squares solid with their number in white; unlit white squares
  // grey, so the board is done when it's white; the grid; then each bulb, a ring round a black
  // heart, or a bar instead of the heart when another bulb can see it; and each dot.
  void drawBoard(uint8_t* frame) {
    const ak::Akari& a = state_.board;
    const ak::Layout l = layout();
    const int side = l.n * l.cell;
    const Font font = l.cell >= 56 ? Font::Size30 : Font::Size20;
    for (int y = 0; y < a.b.h; y++) {
      for (int x = 0; x < a.b.w; x++) {
        const int px = l.left + x * l.cell;
        const int py = l.top + y * l.cell;
        const char ch = a.b.at(x, y);
        if (ch != '.') {
          fillRect(frame, px, py, l.cell + 1, l.cell + 1, true);
          if (ch != '#') {
            const char digits[2] = {ch, '\0'};
            drawTextInBox(frame, font, px, py, l.cell, l.cell, digits, false);
          }
        } else if (!a.lit(x, y)) {
          shade(frame, px, py, l.cell, l.cell);
        }
      }
    }
    for (int k = 1; k < l.n; k++) {
      fillRect(frame, l.left + k * l.cell, l.top, ui::HAIRLINE, side, true);
      fillRect(frame, l.left, l.top + k * l.cell, side, ui::HAIRLINE, true);
    }
    drawRectOutline(frame, l.left - ui::RULE, l.top - ui::RULE, side + 2 * ui::RULE, side + 2 * ui::RULE, ui::RULE);
    const int r = l.cell * 30 / 100;
    for (int y = 0; y < a.b.h; y++) {
      for (int x = 0; x < a.b.w; x++) {
        const uint8_t m = a.mark[y * a.b.w + x];
        const int cx = l.left + x * l.cell + l.cell / 2;
        const int cy = l.top + y * l.cell + l.cell / 2;
        if (m == ak::Akari::Bulb) {
          disc(frame, cx, cy, r + 2, true);
          disc(frame, cx, cy, r - 2, false);
          if (a.clash(x, y)) {
            fillRect(frame, cx - r - 4, cy - 2, r * 2 + 8, 5, true);
          } else {
            disc(frame, cx, cy, r - 7, true);
          }
        } else if (m == ak::Akari::Dot) {
          fillRect(frame, cx - 3, cy - 3, 7, 7, true);
        }
      }
    }
  }

  // A row a size with how many you've solved, the one you're on framed; then the lesser actions.
  void drawMore(uint8_t* frame) {
    ui::drawBand(frame, "MORE", nullptr, true);
    const int width = SCREEN_WIDTH - 2 * ui::MARGIN;
    for (int l = 0; l < ak::kSizes; l++) {
      const int top = ui::CONTENT_TOP + l * ROW_STEP;
      ui::drawRow(frame, top, ak::sizeLabel(l), nullptr);
      if (l == state_.level) drawRectOutline(frame, ui::MARGIN, top, width, ui::ROW_HEIGHT, ui::FRAME);
      char text[24];
      std::snprintf(text, sizeof(text), "SOLVED %d/%d", ak::doneCount(state_, l), ak::kPerSize);
      const int w = textWidth(Font::Size14, text);
      ui::drawTextLeft(frame, Font::Size14, ui::MARGIN + width - 14 - w, top, ui::ROW_HEIGHT, text);
    }
    char line[64];
    std::snprintf(line, sizeof(line), "%s: BOARD %d OF %d.", ak::sizeLabel(state_.level), state_.place[state_.level] + 1, ak::kPerSize);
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
    uint8_t data[ak::SAVE_MAX];
    uint8_t version = 0;
    size_t size = 0;
    if (storage::load(SAVE_FILE, version, data, sizeof(data), size) && !ak::unpack(version, data, size, state_)) {
      Serial.println("Ignoring saved Akari game");
    }
  }

  // Your place in every size and the marks on the board, on every change.
  void persist() {
    if (!storage::ready()) {
      saveFailed_ = false;
      return;
    }
    uint8_t data[ak::SAVE_MAX];
    const size_t size = ak::pack(state_, data);
    saveFailed_ = !storage::save(SAVE_FILE, ak::SAVE_VERSION, data, size);
  }

  ak::State state_{};
  bool loaded_ = false;
  bool saveFailed_ = false;
};

}  // namespace

Game& akariGame() {
  static Akari game;
  return game;
}
