#include "codebreaker.h"

#include <Arduino.h>
#include <esp_random.h>

#include <cstdio>

#include "codebreaker_icon.h"
#include "codebreaker_layout.h"
#include "codebreaker_rules.h"
#include "codebreaker_save.h"
#include "core/graphics.h"
#include "core/storage.h"
#include "core/text.h"
#include "ui/ui.h"

namespace cb = codebreaker;

namespace {

constexpr const char* SAVE_FILE = "codebreaker";
constexpr const char* STATS_FILE = "codebreaker-stats";

static_assert(cb::kContentTop == ui::CONTENT_TOP, "the board starts with the content");
static_assert(cb::kPillHeight == ui::PILL_HEIGHT, "the buttons are pills");
static_assert(cb::kMenuRowHeight == ui::ROW_HEIGHT, "the menu rows are ui rows");
static_assert(cb::kMenuRowLeft == ui::MARGIN, "drawRow() draws from ui::MARGIN");

const char* const MODE_NAMES[cb::kModeCount] = {"EASY", "CLASSIC", "HARD"};
const char* const MODE_RULES[cb::kModeCount] = {"4 OF 6, NO REPEATS, 10 ROWS", "4 OF 6, REPEATS, 10 ROWS",
                                                "5 OF 8, REPEATS, 12 ROWS"};

// After the source's how to play.
constexpr int HOW_TO_PAGES = 3;
const char* const HOW_TO[HOW_TO_PAGES] = {
    "THE STICKY PICKS A SECRET ROW OF SHAPES. TAP SHAPES AT THE BOTTOM TO BUILD A GUESS, TAP A SHAPE IN YOUR ROW TO "
    "TAKE IT BACK, THEN GUESS.",
    "BESIDE EACH GUESS: A SOLID DOT FOR EVERY SHAPE IN THE RIGHT PLACE, A HOLLOW DOT FOR EVERY RIGHT SHAPE IN THE "
    "WRONG PLACE. THE DOTS DO NOT SAY WHICH.",
    "EASY: FOUR OF SIX, NO REPEATS. CLASSIC: FOUR OF SIX, SHAPES MAY REPEAT. HARD: FIVE OF EIGHT, WITH REPEATS, IN "
    "TWELVE ROWS.",
};

enum class Screen { Menu, HowTo, Board };

// One dot in four: the panel's only grey.
void dither(uint8_t* frame, int left, int top, int width, int height) {
  for (int y = top; y < top + height; ++y)
    for (int x = left; x < left + width; ++x)
      if (x % 2 == 0 && y % 2 == 0) setPixel(frame, x, y, true);
}

void disc(uint8_t* frame, int cx, int cy, int r, bool black) { drawRing(frame, cx, cy, r, r, black); }

// A triangle pointing up, its apex at (cx, top) and its base halfBase either side of cx.
void fillTriangle(uint8_t* frame, int cx, int top, int height, int halfBase, bool black) {
  for (int dy = 0; dy < height; ++dy) {
    const int half = (dy * halfBase + height / 2) / height;
    fillRect(frame, cx - half, top + dy, 2 * half + 1, 1, black);
  }
}

// A diamond of the given height and width, centred on (cx, cy).
void fillDiamond(uint8_t* frame, int cx, int cy, int half, bool black) {
  for (int dy = -half; dy <= half; ++dy) {
    const int w = half - (dy < 0 ? -dy : dy);
    fillRect(frame, cx - w, cy + dy, 2 * w + 1, 1, black);
  }
}

// The eight shapes, as the source draws them: disc, square, triangle and diamond, each solid
// (even) or hollow (odd), fitted in a size x size square.
void drawSymbol(uint8_t* frame, int left, int top, int size, int symbol) {
  const int inset = size / 8;
  const int s = size - 2 * inset;
  const int x = left + inset;
  const int y = top + inset;
  const bool solid = symbol % 2 == 0;
  const int w = s / 7 < 3 ? 3 : s / 7;
  switch (symbol / 2) {
    case 0:
      drawRing(frame, x + s / 2, y + s / 2, s / 2, solid ? s / 2 : w, true);
      break;
    case 1:
      if (solid) {
        fillRoundRect(frame, x, y, s, s, 4, true);
      } else {
        drawRoundRectOutline(frame, x, y, s, s, 4, w);
      }
      break;
    case 2:
      fillTriangle(frame, x + s / 2, y, s, s / 2, true);
      if (!solid) {
        // The hole sits so the sides stay about w thick: its apex is lower by twice that.
        const int k = 2 * w + w;
        const int h = s - k - w;
        fillTriangle(frame, x + s / 2, y + k, h, h / 2, false);
      }
      break;
    default:
      fillDiamond(frame, x + s / 2, y + s / 2, s / 2, true);
      if (!solid) fillDiamond(frame, x + s / 2, y + s / 2, s / 2 - w - w / 2, false);
      break;
  }
}

// The answer pegs for a row: solid for each right shape in the right place, hollow for each right
// shape elsewhere, and a speck for the rest, in two rows beside the guess.
void drawFeedback(uint8_t* frame, const cb::Layout& l, int top, cb::Score s) {
  const int perRow = (l.pegs + 1) / 2;
  const int r = l.feedbackRadius;
  for (int i = 0; i < l.pegs; ++i) {
    const int cx = l.feedbackLeft + r + (i % perRow) * 3 * r;
    const int cy = top + l.rowHeight / 2 + (i / perRow == 0 ? -r - 2 : r + 2);
    if (i < s.black) {
      disc(frame, cx, cy, r, true);
    } else if (i < s.black + s.white) {
      drawRing(frame, cx, cy, r, 2, true);
    } else {
      disc(frame, cx, cy, 2, true);
    }
  }
}

class CodeBreaker final : public Game {
 public:
  const char* name() const override { return "CODE BREAKER"; }
  const uint8_t* icon() const override { return codebreakerIcon::ICON; }

  void open() override {
    if (!loaded_) {
      loaded_ = true;
      load();
    }
    if (screen_ == Screen::HowTo) screen_ = Screen::Menu;
  }

  TapResult onTap(int x, int y) override {
    if (ui::isOnBack(x, y)) {
      if (screen_ == Screen::Menu) return TapResult::Leave;
      screen_ = Screen::Menu;
      return TapResult::Redraw;
    }
    switch (screen_) {
      case Screen::Menu:
        return tapMenu(x, y);
      case Screen::HowTo:
        if (!cb::onWideButton(x, y)) return TapResult::Nothing;
        return nextPage();
      case Screen::Board:
        return tapBoard(x, y);
    }
    return TapResult::Nothing;
  }

  TapResult onUpPressed() override {
    if (screen_ != Screen::HowTo || page_ == 0) return TapResult::Nothing;
    --page_;
    return TapResult::Redraw;
  }

  TapResult onDownPressed() override {
    if (screen_ != Screen::HowTo || page_ + 1 >= HOW_TO_PAGES) return TapResult::Nothing;
    ++page_;
    return TapResult::Redraw;
  }

  void draw(uint8_t* frame) override {
    switch (screen_) {
      case Screen::Menu:
        drawMenu(frame);
        return;
      case Screen::HowTo:
        drawHowTo(frame);
        return;
      case Screen::Board:
        drawBoard(frame);
        return;
    }
  }

  bool saveFailed() const override { return gameFailed_ || statsFailed_; }

  void retrySave() override {
    if (gameFailed_) persist();
    if (statsFailed_) saveStats();
  }

 private:
  bool playing() const { return started_ && game_.state == cb::State::Playing; }

  TapResult tapMenu(int x, int y) {
    const int row = cb::menuRowAt(playing(), x, y);
    if (row == 0) {
      screen_ = Screen::Board;
      return TapResult::RedrawFull;
    }
    if (row > 0) return newGame(static_cast<cb::Mode>(row - 1));
    if (cb::onWideButton(x, y)) {
      page_ = 0;
      screen_ = Screen::HowTo;
      return TapResult::Redraw;
    }
    return TapResult::Nothing;
  }

  TapResult nextPage() {
    if (page_ + 1 < HOW_TO_PAGES) {
      ++page_;
    } else {
      screen_ = Screen::Menu;
    }
    return TapResult::Redraw;
  }

  TapResult newGame(cb::Mode mode) {
    cb::start(game_, mode, esp_random());
    started_ = true;
    screen_ = Screen::Board;
    persist();
    return TapResult::RedrawFull;
  }

  TapResult tapBoard(int x, int y) {
    if (!playing()) {
      if (cb::onLeftButton(x, y)) {
        screen_ = Screen::Menu;
        return TapResult::Redraw;
      }
      if (cb::onRightButton(x, y)) return newGame(game_.mode);
      return TapResult::Nothing;
    }
    const cb::Layout l = cb::layoutFor(game_.mode);
    const int symbol = cb::paletteAt(l, x, y);
    if (symbol >= 0) return changed(cb::add(game_, symbol));
    const int slot = cb::slotAt(l, game_.rowsUsed, x, y);
    if (slot >= 0) return changed(cb::clearSlot(game_, slot));
    if (cb::onLeftButton(x, y)) {
      if (rowEmpty()) return TapResult::Nothing;
      cb::clearRow(game_);
      return changed(true);
    }
    if (cb::onRightButton(x, y)) {
      if (!cb::submit(game_)) return TapResult::Nothing;
      if (game_.state == cb::State::Playing) return changed(true);
      cb::addToRecord(game_, records_);
      saveStats();
      persist();
      return TapResult::RedrawFull;
    }
    return TapResult::Nothing;
  }

  TapResult changed(bool did) {
    if (!did) return TapResult::Nothing;
    persist();
    return TapResult::Redraw;
  }

  bool rowEmpty() const {
    for (int i = 0; i < cb::kMaxPegs; ++i)
      if (game_.current[i] != cb::kEmpty) return false;
    return true;
  }

  // The rule, CONTINUE while a game is open, a row a mode with its record, and HOW TO PLAY.
  void drawMenu(uint8_t* frame) {
    ui::drawBand(frame, name(), nullptr, true);
    drawWrapped(frame, Font::Size20, cb::kMargin, ui::CONTENT_TOP, cb::kInnerWidth,
                "THE STICKY HIDES A CODE OF SHAPES. CRACK IT BEFORE YOU RUN OUT OF ROWS.", Align::Center);

    const int textRight = cb::kMenuRowLeft + cb::kMenuRowWidth - 14;
    if (playing()) {
      const int top = cb::menuRowTop(0);
      char label[24];
      std::snprintf(label, sizeof(label), "CONTINUE %s", MODE_NAMES[static_cast<int>(game_.mode)]);
      ui::drawRow(frame, top, label, nullptr);
      char row[16];
      std::snprintf(row, sizeof(row), "ROW %d/%d", game_.rowsUsed + 1, cb::rulesFor(game_.mode).rows);
      ui::drawTextLeft(frame, Font::Size14, textRight - textWidth(Font::Size14, row), top, cb::kMenuRowHeight, row);
      drawRectOutline(frame, cb::kMenuRowLeft, top, cb::kMenuRowWidth, cb::kMenuRowHeight, ui::FRAME);
    }
    for (int m = 0; m < cb::kModeCount; ++m) {
      const int top = cb::menuRowTop(1 + m);
      ui::drawRow(frame, top, MODE_NAMES[m], nullptr);
      const cb::Record& r = records_[m];
      char record[32];
      if (r.won > 0) {
        const int tenths = (r.guessesInWins * 10 + r.won / 2) / r.won;
        std::snprintf(record, sizeof(record), "WON %u/%u  AVG %d.%d", static_cast<unsigned>(r.won),
                      static_cast<unsigned>(r.played), tenths / 10, tenths % 10);
      } else {
        std::snprintf(record, sizeof(record), "WON %u/%u", static_cast<unsigned>(r.won), static_cast<unsigned>(r.played));
      }
      // The record above the mode's rule, both on the right of the row.
      const int half = cb::kMenuRowHeight / 2;
      ui::drawTextLeft(frame, Font::Size14, textRight - textWidth(Font::Size14, record), top + 4, half - 4, record);
      ui::drawTextLeft(frame, Font::Size10, textRight - textWidth(Font::Size10, MODE_RULES[m]), top + half, half - 4,
                       MODE_RULES[m]);
    }
    ui::drawPill(frame, cb::kMargin, cb::kButtonTop, cb::kInnerWidth, "HOW TO PLAY", false);
  }

  void drawHowTo(uint8_t* frame) {
    char progress[16];
    std::snprintf(progress, sizeof(progress), "%d/%d", page_ + 1, HOW_TO_PAGES);
    ui::drawBand(frame, "HOW TO PLAY", progress, true, Font::Size20);
    const int height = drawWrapped(frame, Font::Size20, cb::kMargin, ui::CONTENT_TOP, cb::kInnerWidth, HOW_TO[page_]);
    if (page_ == 1) {
      // The two dots, drawn as they are on the board.
      const int y = ui::CONTENT_TOP + height + 60;
      const int third = cb::kInnerWidth / 3;
      disc(frame, cb::kMargin + third, y, 12, true);
      drawRing(frame, cb::kMargin + 2 * third, y, 12, 3, true);
      drawTextInBox(frame, Font::Size14, cb::kMargin, y + 24, 2 * third, 28, "RIGHT PLACE");
      drawTextInBox(frame, Font::Size14, cb::kMargin + third, y + 24, 2 * third, 28, "ELSEWHERE");
    }
    ui::drawPill(frame, cb::kMargin, cb::kButtonTop, cb::kInnerWidth, page_ + 1 < HOW_TO_PAGES ? "NEXT" : "GOT IT",
                 true);
  }

  void drawBoard(uint8_t* frame) {
    const cb::Rules r = cb::rulesFor(game_.mode);
    const cb::Layout l = cb::layoutFor(game_.mode);
    const bool over = !playing();
    char right[16];
    const int shown = over ? game_.rowsUsed : game_.rowsUsed + 1;
    std::snprintf(right, sizeof(right), "%d/%d", shown, r.rows);
    ui::drawBand(frame, name(), right, true, Font::Size20);

    // The code, behind grey blocks until the game ends, and a rule under it.
    {
      const int top = cb::kContentTop;
      ui::drawTextLeft(frame, Font::Size20, l.left, top, l.rowHeight, "?");
      for (int i = 0; i < r.pegs; ++i) {
        const int x = cb::slotX(l, i);
        const int y = top + (l.rowHeight - l.peg) / 2;
        if (over) {
          drawSymbol(frame, x, y, l.peg, game_.code[i]);
        } else {
          dither(frame, x, y, l.peg, l.peg);
          drawRoundRectOutline(frame, x, y, l.peg, l.peg, 6, ui::HAIRLINE);
        }
      }
      if (over) {
        const char* note = game_.state == cb::State::Won ? "CRACKED" : "THE CODE";
        // Beside the code, where the answer pegs go, a cut smaller if it doesn't fit there.
        const int room = cb::kScreenWidth - cb::kMargin - l.feedbackLeft;
        const Font font = textWidth(Font::Size20, note) <= room ? Font::Size20 : Font::Size14;
        ui::drawTextLeft(frame, font, l.feedbackLeft, top, l.rowHeight, note);
      }
      fillRect(frame, cb::kMargin, top + l.rowHeight - ui::RULE, cb::kInnerWidth, ui::RULE, true);
    }

    const Font numberFont = l.rowHeight >= 46 ? Font::Size20 : Font::Size14;
    for (int row = 0; row < r.rows; ++row) {
      const int top = cb::rowTop(l, row);
      char n[12];
      std::snprintf(n, sizeof(n), "%d", row + 1);
      ui::drawTextLeft(frame, numberFont, l.left, top, l.rowHeight, n);
      const bool past = row < game_.rowsUsed;
      const bool current = row == game_.rowsUsed && !over;
      if (current) {
        drawRoundRectOutline(frame, cb::slotX(l, 0) - 6, top + 1, r.pegs * l.step + 2, l.rowHeight - 2, 8, ui::FRAME);
      }
      for (int i = 0; i < r.pegs; ++i) {
        const int x = cb::slotX(l, i);
        const int y = cb::slotY(l, row);
        const uint8_t symbol = past ? game_.guesses[row][i] : (current ? game_.current[i] : cb::kEmpty);
        if (symbol != cb::kEmpty) {
          drawSymbol(frame, x, y, l.peg, symbol);
        } else {
          disc(frame, x + l.peg / 2, y + l.peg / 2, 3, true);
        }
      }
      if (past) drawFeedback(frame, l, top, game_.scores[row]);
    }

    // The palette: every shape, tap to add it to the row. One that can't be added (already in the
    // row without repeats, or the game is over) is greyed, never removed.
    const int w = cb::paletteWidth(l);
    for (int i = 0; i < r.symbols; ++i) {
      const int x = cb::paletteX(l, i);
      bool used = over;
      if (!r.repeats)
        for (int k = 0; k < r.pegs; ++k) used |= game_.current[k] == i;
      if (used) dither(frame, x, cb::kPaletteTop, w, cb::kPaletteHeight);
      drawRoundRectOutline(frame, x, cb::kPaletteTop, w, cb::kPaletteHeight, 10, 2);
      const int size = (w < cb::kPaletteHeight ? w : cb::kPaletteHeight) - 12;
      drawSymbol(frame, x + (w - size) / 2, cb::kPaletteTop + (cb::kPaletteHeight - size) / 2, size, i);
    }

    if (over) {
      ui::drawPill(frame, cb::kMargin, cb::kButtonTop, cb::kHalfWidth, "MENU", false);
      ui::drawPill(frame, cb::kRightButtonLeft, cb::kButtonTop, cb::kHalfWidth, "NEW GAME", true);
      return;
    }
    if (rowEmpty()) {
      ui::drawDimmedPill(frame, cb::kMargin, cb::kButtonTop, cb::kHalfWidth, "CLEAR");
    } else {
      ui::drawPill(frame, cb::kMargin, cb::kButtonTop, cb::kHalfWidth, "CLEAR", false);
    }
    if (cb::rowFull(game_)) {
      ui::drawPill(frame, cb::kRightButtonLeft, cb::kButtonTop, cb::kHalfWidth, "GUESS", true);
    } else {
      ui::drawDimmedPill(frame, cb::kRightButtonLeft, cb::kButtonTop, cb::kHalfWidth, "GUESS");
    }
  }

  void load() {
    if (!storage::ready()) return;
    uint8_t data[cb::SAVE_MAX];
    uint8_t version = 0;
    size_t size = 0;
    if (storage::load(STATS_FILE, version, data, sizeof(data), size) &&
        !cb::unpackStats(version, data, size, records_)) {
      Serial.println("Ignoring saved Code Breaker record");
    }
    if (storage::load(SAVE_FILE, version, data, sizeof(data), size)) {
      if (cb::unpackGame(version, data, size, game_)) {
        started_ = true;
      } else {
        Serial.println("Ignoring saved Code Breaker game");
      }
    }
  }

  // The game being played, on every change, and erased once it ends so it isn't offered again.
  void persist() {
    if (!storage::ready()) {
      gameFailed_ = false;
      return;
    }
    if (!playing()) {
      gameFailed_ = !storage::erase(SAVE_FILE);
      return;
    }
    uint8_t data[cb::SAVE_MAX];
    const size_t size = cb::packGame(game_, data);
    gameFailed_ = !storage::save(SAVE_FILE, cb::SAVE_VERSION, data, size);
  }

  void saveStats() {
    if (!storage::ready()) {
      statsFailed_ = false;
      return;
    }
    uint8_t data[cb::STATS_BYTES];
    const size_t size = cb::packStats(records_, data);
    statsFailed_ = !storage::save(STATS_FILE, cb::STATS_VERSION, data, size);
  }

  cb::Game game_{};
  cb::Record records_[cb::kModeCount]{};
  Screen screen_ = Screen::Menu;
  int page_ = 0;
  bool started_ = false;
  bool loaded_ = false;
  bool gameFailed_ = false;
  bool statsFailed_ = false;
};

}  // namespace

Game& codeBreakerGame() {
  static CodeBreaker game;
  return game;
}
