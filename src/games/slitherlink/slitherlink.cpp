#include "slitherlink.h"

#include <Arduino.h>

#include <cstdio>

#include "core/graphics.h"
#include "core/storage.h"
#include "core/text.h"
#include "slitherlink_flow.h"
#include "slitherlink_icon.h"
#include "slitherlink_layout.h"
#include "slitherlink_rules.h"
#include "slitherlink_save.h"
#include "ui/ui.h"

namespace sl = slitherlink;

namespace {

constexpr const char* SAVE_FILE = "slitherlink";

// From the top: the status capsule, the board, a message line, and four pills. As Shikaku's and Akari's.
constexpr int MARGIN = 16;
constexpr int GAP = 12;
constexpr int INNER_WIDTH = SCREEN_WIDTH - 2 * MARGIN;
constexpr int MESSAGE_TOP = sl::kGridTop + sl::kGridSide + 8;
constexpr int MESSAGE_HEIGHT = 28;
constexpr int BUTTON_TOP = SCREEN_HEIGHT - MARGIN - ui::PILL_HEIGHT;
constexpr int BUTTONS = 4;
constexpr int TICK = 20;  // the tick on a board solved before
constexpr int BUTTON_GAP = 8;
constexpr int HALF_WIDTH = (INNER_WIDTH - GAP) / 2;
static_assert(sl::kScreenWidth == SCREEN_WIDTH, "the layout's screen is the panel's");
static_assert(sl::kStatusTop == ui::CONTENT_TOP, "the capsule starts with the content");
static_assert(MESSAGE_TOP + MESSAGE_HEIGHT <= BUTTON_TOP - GAP, "the message line fits above the pills");

// The MORE page: a row a size, the board you're on, and the lesser actions at the bottom.
constexpr int ROW_STEP = ui::ROW_HEIGHT + ui::ROW_GAP;
constexpr int MORE_LINE_TOP = ui::CONTENT_TOP + sl::kSizes * ROW_STEP + 8;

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

// The source's three pages of how to play, with what a black number means added to the third.
constexpr const char* RULES_TEXT[] = {
    "DRAW ONE SINGLE LOOP ALONG THE LINES BETWEEN THE DOTS. IT NEVER CROSSES ITSELF, NEVER BRANCHES, AND HAS NO "
    "LOOSE ENDS.",
    "A NUMBER SAYS HOW MANY OF THE FOUR SIDES OF ITS SQUARE THE LOOP USES. A SQUARE WITH NO NUMBER MAY HAVE ANY.",
    "TAP BETWEEN TWO DOTS TO DRAW A LINE. TAP AGAIN FOR A CROSS, WHICH IS YOUR NOTE THAT NO LINE GOES THERE, AND "
    "ONCE MORE TO CLEAR IT. A NUMBER WITH TOO MANY LINES TURNS BLACK. BEGIN WITH THE 0S AND THE 3S: A 0 RULES OUT "
    "FOUR SIDES AT ONCE, AND A 3 BESIDE A 0 HAS ONLY ONE WAY TO GO.",
};

void disc(uint8_t* frame, int cx, int cy, int r, bool black) { drawRing(frame, cx, cy, r, r, black); }

// A small X across an edge: the player's note that no line goes there.
void cross(uint8_t* frame, int cx, int cy) {
  for (int k = -4; k <= 4; k++) {
    fillRect(frame, cx + k - 1, cy + k - 1, 2, 2, true);
    fillRect(frame, cx + k - 1, cy - k - 1, 2, 2, true);
  }
}

class Slitherlink final : public Game {
 public:
  const char* name() const override { return "SLITHERLINK"; }
  const uint8_t* icon() const override { return slitherlinkIcon::ICON; }

  void open() override {
    if (!loaded_) {
      loaded_ = true;
      sl::loadPuzzle(state_);
      load();
      return;
    }
    state_.view = sl::View::Board;
  }

  TapResult onTap(int x, int y) override {
    if (ui::isOnBack(x, y)) {
      if (state_.view != sl::View::Board) return apply(sl::closePage(state_));
      return TapResult::Leave;
    }
    switch (state_.view) {
      case sl::View::Rules:
        if (ui::isInBox(x, y, MARGIN, BUTTON_TOP, INNER_WIDTH, ui::PILL_HEIGHT)) return apply(sl::closePage(state_));
        return TapResult::Nothing;
      case sl::View::More:
        return tapMore(x, y);
      case sl::View::Board:
        break;
    }
    for (int b = 0; b < BUTTONS; b++) {
      if (!ui::isInBox(x, y, buttonLeft(b), BUTTON_TOP, buttonWidth(b), ui::PILL_HEIGHT)) continue;
      switch (static_cast<Button>(b)) {
        case UNDO:
          return apply(sl::undo(state_));
        case RESTART:
          return apply(sl::restart(state_));
        case NEXT:
          return apply(sl::stepPuzzle(state_, 1));
        case MORE:
          return apply(sl::openMore(state_));
      }
    }
    return apply(sl::tapEdge(state_, sl::edgeAt(layout(), x, y)));
  }

  // The previous and next board, as Shikaku's and Akari's.
  TapResult onUpPressed() override { return state_.view == sl::View::Board ? apply(sl::stepPuzzle(state_, -1)) : TapResult::Nothing; }
  TapResult onDownPressed() override { return state_.view == sl::View::Board ? apply(sl::stepPuzzle(state_, 1)) : TapResult::Nothing; }

  void draw(uint8_t* frame) override {
    switch (state_.view) {
      case sl::View::Rules:
        drawRules(frame);
        return;
      case sl::View::More:
        drawMore(frame);
        return;
      case sl::View::Board:
        break;
    }
    ui::drawBand(frame, name(), nullptr, true);
    const bool won = sl::isSolved(state_);
    // Outlined while playing, and solid once solved, with the full refresh.
    char text[64];
    const char* label = sl::sizeLabel(state_.level);
    const int number = state_.place[state_.level] + 1;
    if (won) {
      std::snprintf(text, sizeof(text), "SOLVED!  %s  %d/%d", label, number, sl::kPerSize);
      fillRect(frame, MARGIN, sl::kStatusTop, INNER_WIDTH, sl::kStatusHeight, true);
    } else {
      std::snprintf(text, sizeof(text), "%s   %d/%d", label, number, sl::kPerSize);
      drawRectOutline(frame, MARGIN, sl::kStatusTop, INNER_WIDTH, sl::kStatusHeight, 2);
    }
    // A tick on a board solved before, met again unsolved.
    const bool ticked = !won && sl::isDone(state_, state_.level, state_.place[state_.level]);
    const int textRoom = ticked ? INNER_WIDTH - TICK - 20 : INNER_WIDTH;
    drawTextInBox(frame, Font::Size20, MARGIN, sl::kStatusTop, textRoom, sl::kStatusHeight, text, !won);
    if (ticked) ui::drawTick(frame, MARGIN + INNER_WIDTH - 12 - TICK, sl::kStatusTop + (sl::kStatusHeight - TICK) / 2, TICK);

    drawBoard(frame);

    const char* message = won                      ? "SOLVED! NEXT FOR ANOTHER."
                          : sl::anyOver(state_)   ? "A BLACK NUMBER HAS TOO MANY LINES."
                                                  : "TAP BETWEEN DOTS: LINE, CROSS, NOTHING.";
    // A cut smaller for a line too long for the pills' cut, never shortened.
    const Font messageFont = textWidth(Font::Size14, message) <= INNER_WIDTH ? Font::Size14 : Font::Size10;
    drawTextInBox(frame, messageFont, MARGIN, MESSAGE_TOP, INNER_WIDTH, MESSAGE_HEIGHT, message);

    for (int k = 0; k < BUTTONS; k++) {
      const bool can = k == UNDO ? sl::canUndo(state_) : k == RESTART ? sl::canRestart(state_) : true;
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
  sl::Layout layout() const { return sl::layoutFor(state_.board.b.w); }

  TapResult tapMore(int x, int y) {
    for (int l = 0; l < sl::kSizes; l++) {
      if (ui::isInBox(x, y, ui::MARGIN, ui::CONTENT_TOP + l * ROW_STEP, SCREEN_WIDTH - 2 * ui::MARGIN, ui::ROW_HEIGHT)) {
        return apply(sl::chooseLevel(state_, l));
      }
    }
    if (ui::isInBox(x, y, MARGIN, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) return apply(sl::stepPuzzle(state_, -1));
    if (ui::isInBox(x, y, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) return apply(sl::openRules(state_));
    return TapResult::Nothing;
  }

  TapResult apply(sl::Change change) {
    switch (change) {
      case sl::Change::None:
        return TapResult::Nothing;
      case sl::Change::View:
        return TapResult::Redraw;
      case sl::Change::Move:
        persist();
        return TapResult::Redraw;
      case sl::Change::NewPuzzle:
      case sl::Change::Solved:
        persist();
        return TapResult::RedrawFull;
    }
    return TapResult::Nothing;
  }

  // As the source draws it, with no grid: each number, on a black disc in white when it has too
  // many lines round it; then each line, thick between two dots, and each cross; then the dots.
  void drawBoard(uint8_t* frame) {
    const sl::Slither& k = state_.board;
    const sl::Layout l = layout();
    const int w = k.b.w;
    const int h = k.b.h;
    const int t = l.cell >= 56 ? 6 : 5;
    const Font font = l.cell >= 56 ? Font::Size30 : Font::Size20;
    for (int y = 0; y < h; y++) {
      for (int x = 0; x < w; x++) {
        const char ch = k.b.at(x, y);
        if (ch == '.') continue;
        const int cx = l.left + x * l.cell + l.cell / 2;
        const int cy = l.top + y * l.cell + l.cell / 2;
        const bool over = sl::overClue(k, x, y);
        if (over) disc(frame, cx, cy, l.cell / 2 - t - 2, true);
        const char digits[2] = {ch, '\0'};
        drawTextInBox(frame, font, l.left + x * l.cell, l.top + y * l.cell, l.cell, l.cell, digits, !over);
      }
    }
    for (int y = 0; y <= h; y++) {
      for (int x = 0; x < w; x++) {
        const uint8_t e = k.hz[y * w + x];
        const int px = l.left + x * l.cell;
        const int py = l.top + y * l.cell;
        if (e == sl::Slither::Line) fillRoundRect(frame, px, py - t / 2, l.cell, t, t / 2, true);
        if (e == sl::Slither::Cross) cross(frame, px + l.cell / 2, py);
      }
    }
    for (int y = 0; y < h; y++) {
      for (int x = 0; x <= w; x++) {
        const uint8_t e = k.vt[y * (w + 1) + x];
        const int px = l.left + x * l.cell;
        const int py = l.top + y * l.cell;
        if (e == sl::Slither::Line) fillRoundRect(frame, px - t / 2, py, t, l.cell, t / 2, true);
        if (e == sl::Slither::Cross) cross(frame, px, py + l.cell / 2);
      }
    }
    for (int y = 0; y <= h; y++) {
      for (int x = 0; x <= w; x++) disc(frame, l.left + x * l.cell, l.top + y * l.cell, 3, true);
    }
  }

  // A row a size with how many you've solved, the one you're on framed; then the lesser actions.
  void drawMore(uint8_t* frame) {
    ui::drawBand(frame, "MORE", nullptr, true);
    const int width = SCREEN_WIDTH - 2 * ui::MARGIN;
    for (int l = 0; l < sl::kSizes; l++) {
      const int top = ui::CONTENT_TOP + l * ROW_STEP;
      ui::drawRow(frame, top, sl::sizeLabel(l), nullptr);
      if (l == state_.level) drawRectOutline(frame, ui::MARGIN, top, width, ui::ROW_HEIGHT, ui::FRAME);
      char text[24];
      std::snprintf(text, sizeof(text), "SOLVED %d/%d", sl::doneCount(state_, l), sl::kPerSize);
      const int w = textWidth(Font::Size14, text);
      ui::drawTextLeft(frame, Font::Size14, ui::MARGIN + width - 14 - w, top, ui::ROW_HEIGHT, text);
    }
    char line[64];
    std::snprintf(line, sizeof(line), "%s: BOARD %d OF %d.", sl::sizeLabel(state_.level), state_.place[state_.level] + 1, sl::kPerSize);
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
    uint8_t data[sl::SAVE_MAX];
    uint8_t version = 0;
    size_t size = 0;
    if (storage::load(SAVE_FILE, version, data, sizeof(data), size) && !sl::unpack(version, data, size, state_)) {
      Serial.println("Ignoring saved Slitherlink game");
    }
  }

  // Your place in every size and the lines and crosses on the board, on every change.
  void persist() {
    if (!storage::ready()) {
      saveFailed_ = false;
      return;
    }
    uint8_t data[sl::SAVE_MAX];
    const size_t size = sl::pack(state_, data);
    saveFailed_ = !storage::save(SAVE_FILE, sl::SAVE_VERSION, data, size);
  }

  sl::State state_{};
  bool loaded_ = false;
  bool saveFailed_ = false;
};

}  // namespace

Game& slitherlinkGame() {
  static Slitherlink game;
  return game;
}
