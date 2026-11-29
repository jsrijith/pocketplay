#include "hashi.h"

#include <Arduino.h>

#include <cstdio>

#include "core/graphics.h"
#include "core/storage.h"
#include "core/text.h"
#include "hashi_flow.h"
#include "hashi_icon.h"
#include "hashi_layout.h"
#include "hashi_rules.h"
#include "hashi_save.h"
#include "ui/ui.h"

namespace hs = hashi;

namespace {

constexpr const char* SAVE_FILE = "hashi";

// From the top: the status capsule, the board, a message line, and four pills.
constexpr int MARGIN = 16;
constexpr int GAP = 12;
constexpr int INNER_WIDTH = SCREEN_WIDTH - 2 * MARGIN;
constexpr int MESSAGE_TOP = hs::kGridTop + hs::kGridSide + 8;
constexpr int MESSAGE_HEIGHT = 28;
constexpr int BUTTON_TOP = SCREEN_HEIGHT - MARGIN - ui::PILL_HEIGHT;
constexpr int BUTTONS = 4;
constexpr int TICK = 20;  // the tick on a puzzle solved before
constexpr int BUTTON_GAP = 8;
constexpr int HALF_WIDTH = (INNER_WIDTH - GAP) / 2;
static_assert(hs::kScreenWidth == SCREEN_WIDTH, "the layout's screen is the panel's");
static_assert(hs::kStatusTop == ui::CONTENT_TOP, "the capsule starts with the content");
static_assert(MESSAGE_TOP + MESSAGE_HEIGHT <= BUTTON_TOP - GAP, "the message line fits above the pills");

// The MORE page: a row a level, the puzzle you're on, and the lesser actions at the bottom.
constexpr int ROW_STEP = ui::ROW_HEIGHT + ui::ROW_GAP;
constexpr int MORE_LINE_TOP = ui::CONTENT_TOP + hs::kLevels * ROW_STEP + 8;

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

constexpr const char* RULES_TEXT[] = {
    "EACH ISLAND'S NUMBER IS HOW MANY BRIDGES END THERE. TWO ISLANDS SHARE ONE OR TWO BRIDGES AT MOST. BRIDGES RUN "
    "STRAIGHT ACROSS THE WATER AND NEVER CROSS, AND IN THE END EVERY ISLAND MUST BE REACHED FROM EVERY OTHER.",
    "TAP THE WATER BETWEEN TWO ISLANDS: ONE BRIDGE, TWO, NONE AGAIN. OR TAP AN ISLAND, THEN ANOTHER IN LINE WITH IT.",
    "A FULL ISLAND TURNS BLACK. ONE WITH TOO MANY BRIDGES IS CROSSED.",
    "EVERY PUZZLE HAS ONE SOLUTION, FOUND BY REASONING.",
};

// A small cross: an island with too many bridges.
void drawSmallCross(uint8_t* frame, int left, int top, int size) {
  for (int k = 0; k < size; k++) {
    for (int o = 0; o < 2; o++) {
      setPixel(frame, left + k + o, top + k, true);
      setPixel(frame, left + size - 1 - k + o, top + k, true);
    }
  }
}

class Hashi final : public Game {
 public:
  const char* name() const override { return "HASHI"; }
  const uint8_t* icon() const override { return hashiIcon::ICON; }

  void open() override {
    if (!loaded_) {
      loaded_ = true;
      hs::loadPuzzle(state_);
      load();
      return;
    }
    state_.view = hs::View::Board;
    state_.selected = -1;
  }

  TapResult onTap(int x, int y) override {
    if (ui::isOnBack(x, y)) {
      if (state_.view != hs::View::Board) return apply(hs::closePage(state_));
      return TapResult::Leave;
    }
    switch (state_.view) {
      case hs::View::Rules:
        if (ui::isInBox(x, y, MARGIN, BUTTON_TOP, INNER_WIDTH, ui::PILL_HEIGHT)) return apply(hs::closePage(state_));
        return TapResult::Nothing;
      case hs::View::More:
        return tapMore(x, y);
      case hs::View::Board:
        break;
    }
    for (int b = 0; b < BUTTONS; b++) {
      if (!ui::isInBox(x, y, buttonLeft(b), BUTTON_TOP, buttonWidth(b), ui::PILL_HEIGHT)) continue;
      switch (static_cast<Button>(b)) {
        case UNDO:
          return apply(hs::undo(state_));
        case RESTART:
          return apply(hs::restart(state_));
        case NEXT:
          return apply(hs::stepPuzzle(state_, 1));
        case MORE:
          return apply(hs::openMore(state_));
      }
    }
    const hs::Layout l = hs::layoutFor(state_.puzzle.n);
    const int island = hs::islandAt(state_.puzzle, l, x, y);
    if (island >= 0) return apply(hs::tapIsland(state_, island));
    return apply(hs::tapEdge(state_, hs::edgeAt(state_.puzzle, l, x, y)));
  }

  // The source's up and down: the previous and next puzzle.
  TapResult onUpPressed() override { return state_.view == hs::View::Board ? apply(hs::stepPuzzle(state_, -1)) : TapResult::Nothing; }
  TapResult onDownPressed() override { return state_.view == hs::View::Board ? apply(hs::stepPuzzle(state_, 1)) : TapResult::Nothing; }

  void draw(uint8_t* frame) override {
    switch (state_.view) {
      case hs::View::Rules:
        drawRules(frame);
        return;
      case hs::View::More:
        drawMore(frame);
        return;
      case hs::View::Board:
        break;
    }
    ui::drawBand(frame, name(), nullptr, true);
    const bool won = hs::isSolved(state_);
    // Outlined while playing, and solid once solved, with the full refresh.
    char text[64];
    const char* label = hs::level(state_.level).label;
    const int number = state_.place[state_.level] + 1;
    if (won) {
      std::snprintf(text, sizeof(text), "SOLVED!  %s  %d/%d", label, number, hs::kBankPuzzles);
      fillRect(frame, MARGIN, hs::kStatusTop, INNER_WIDTH, hs::kStatusHeight, true);
    } else {
      // How many you've solved is on MORE, as in Kakuro.
      std::snprintf(text, sizeof(text), "%s   %d/%d", label, number, hs::kBankPuzzles);
      drawRectOutline(frame, MARGIN, hs::kStatusTop, INNER_WIDTH, hs::kStatusHeight, 2);
    }
    // A tick on a puzzle solved before, met again unsolved. The text centres in the room
    // left of it, a cut smaller if it has to be.
    const bool ticked = !won && hs::isDone(state_, state_.level, state_.place[state_.level]);
    const int textRoom = ticked ? INNER_WIDTH - TICK - 20 : INNER_WIDTH;
    const Font capsuleFont = ticked ? (textWidth(Font::Size20, text) <= textRoom - 8 ? Font::Size20 : Font::Size14) : Font::Size20;
    drawTextInBox(frame, capsuleFont, MARGIN, hs::kStatusTop, textRoom, hs::kStatusHeight, text, !won);
    if (ticked) ui::drawTick(frame, MARGIN + INNER_WIDTH - 12 - TICK, hs::kStatusTop + (hs::kStatusHeight - TICK) / 2, TICK);

    drawBoard(frame);

    const char* message = messageText();
    const Font messageFont = textWidth(Font::Size14, message) <= INNER_WIDTH ? Font::Size14 : Font::Size10;
    drawTextInBox(frame, messageFont, MARGIN, MESSAGE_TOP, INNER_WIDTH, MESSAGE_HEIGHT, message);

    for (int k = 0; k < BUTTONS; k++) {
      const bool can = k == UNDO ? hs::canUndo(state_) : k == RESTART ? hs::canRestart(state_) : true;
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
  TapResult tapMore(int x, int y) {
    for (int l = 0; l < hs::kLevels; l++) {
      if (ui::isInBox(x, y, ui::MARGIN, ui::CONTENT_TOP + l * ROW_STEP, SCREEN_WIDTH - 2 * ui::MARGIN, ui::ROW_HEIGHT)) {
        return apply(hs::chooseLevel(state_, l));
      }
    }
    if (ui::isInBox(x, y, MARGIN, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) return apply(hs::stepPuzzle(state_, -1));
    if (ui::isInBox(x, y, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) return apply(hs::openRules(state_));
    return TapResult::Nothing;
  }

  TapResult apply(hs::Change change) {
    switch (change) {
      case hs::Change::None:
        return TapResult::Nothing;
      case hs::Change::View:
        return TapResult::Redraw;
      case hs::Change::Move:
        persist();
        return TapResult::Redraw;
      case hs::Change::NewPuzzle:
      case hs::Change::Solved:
        persist();
        return TapResult::RedrawFull;
    }
    return TapResult::Nothing;
  }

  const char* messageText() const {
    switch (state_.message) {
      case hs::Message::Help:
        return state_.selected >= 0 ? "TAP ANOTHER ISLAND IN LINE WITH IT." : "TAP THE WATER BETWEEN ISLANDS.";
      case hs::Message::Cross:
        return "BRIDGES CANNOT CROSS.";
      case hs::Message::NotInLine:
        return "THOSE TWO ISLANDS AREN'T IN LINE.";
      case hs::Message::Solved:
        return "SOLVED! NEXT FOR ANOTHER.";
    }
    return "";
  }

  // A dot in each stretch of water, so rows and columns can be followed; the bridges, one line or
  // two; then the islands: outlined, solid once full, and crossed with too many bridges.
  void drawBoard(uint8_t* frame) {
    const hs::Puzzle& p = state_.puzzle;
    const hs::Layout l = hs::layoutFor(p.n);
    const int r = l.radius;
    // Water under a bridge loses its dot, so a double bridge reads as two clean lines.
    bool bridged[hs::kMaxCells] = {};
    for (int e = 0; e < p.edgeCount; e++) {
      if (state_.bridges.count[e] == 0) continue;
      const int step = p.edges[e].across ? 1 : p.n;
      for (int c = p.edges[e].a + step; c < p.edges[e].b; c += step) bridged[c] = true;
    }
    for (int i = 0; i < p.n * p.n; i++) {
      if (p.need[i] == 0 && !bridged[i]) fillRect(frame, hs::centerX(l, i) - 1, hs::centerY(l, i) - 1, 3, 3, true);
    }
    for (int e = 0; e < p.edgeCount; e++) {
      const int v = state_.bridges.count[e];
      if (v == 0) continue;
      const hs::Edge& ed = p.edges[e];
      const int ax = hs::centerX(l, ed.a), ay = hs::centerY(l, ed.a);
      const int bx = hs::centerX(l, ed.b), by = hs::centerY(l, ed.b);
      for (int k = 0; k < v; k++) {
        const int offset = v == 1 ? 0 : (k == 0 ? -5 : 5);
        if (ed.across) {
          fillRect(frame, ax + r, ay + offset - 1, bx - ax - 2 * r, 3, true);
        } else {
          fillRect(frame, ax + offset - 1, ay + r, 3, by - ay - 2 * r, true);
        }
      }
    }
    const Font font = r >= 26 ? Font::Size30 : Font::Size20;
    for (int k = 0; k < p.islandCount; k++) {
      const int i = p.islands[k];
      const int cx = hs::centerX(l, i), cy = hs::centerY(l, i);
      const int have = hs::countAt(p, state_.bridges, i);
      const int need = p.need[i];
      const bool full = have == need;
      drawRing(frame, cx, cy, r, r + 1, full);
      if (!full) drawRing(frame, cx, cy, r, 2, true);
      if (i == state_.selected) drawRing(frame, cx, cy, r + 7, 3, true);
      const char digit[2] = {static_cast<char>('0' + need), 0};
      drawTextInBox(frame, font, cx - r, cy - r, 2 * r + 1, 2 * r + 1, digit, !full);
      if (have > need) {
        fillRect(frame, cx + r - 9, cy - r - 5, 20, 19, false);
        drawSmallCross(frame, cx + r - 7, cy - r - 3, 15);
      }
    }
  }

  // A row a level with how many you've solved, the one you're on framed; then the lesser actions.
  void drawMore(uint8_t* frame) {
    ui::drawBand(frame, "MORE", nullptr, true);
    const int width = SCREEN_WIDTH - 2 * ui::MARGIN;
    for (int l = 0; l < hs::kLevels; l++) {
      const int top = ui::CONTENT_TOP + l * ROW_STEP;
      ui::drawRow(frame, top, hs::level(l).label, nullptr);
      if (l == state_.level) drawRectOutline(frame, ui::MARGIN, top, width, ui::ROW_HEIGHT, ui::FRAME);
      char text[24];
      std::snprintf(text, sizeof(text), "SOLVED %d/%d", hs::doneCount(state_, l), hs::kBankPuzzles);
      const int w = textWidth(Font::Size14, text);
      ui::drawTextLeft(frame, Font::Size14, ui::MARGIN + width - 14 - w, top, ui::ROW_HEIGHT, text);
    }
    char line[64];
    std::snprintf(line, sizeof(line), "%s: PUZZLE %d OF %d.", hs::level(state_.level).label, state_.place[state_.level] + 1, hs::kBankPuzzles);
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
    uint8_t data[hs::SAVE_MAX];
    uint8_t version = 0;
    size_t size = 0;
    if (storage::load(SAVE_FILE, version, data, sizeof(data), size) && !hs::unpack(version, data, size, state_)) {
      Serial.println("Ignoring saved Hashi game");
    }
  }

  // Your place in every level and the bridges on the board, on every change.
  void persist() {
    if (!storage::ready()) {
      saveFailed_ = false;
      return;
    }
    uint8_t data[hs::SAVE_MAX];
    const size_t size = hs::pack(state_, data);
    saveFailed_ = !storage::save(SAVE_FILE, hs::SAVE_VERSION, data, size);
  }

  hs::State state_{};
  bool loaded_ = false;
  bool saveFailed_ = false;
};

}  // namespace

Game& hashiGame() {
  static Hashi game;
  return game;
}
