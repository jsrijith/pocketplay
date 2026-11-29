#include "game2048.h"

#include <Arduino.h>
#include <esp_random.h>

#include <cstdio>

#include "core/graphics.h"
#include "core/storage.h"
#include "core/text.h"
#include "game2048_icon.h"
#include "game2048_rules.h"
#include "game2048_save.h"
#include "ui/ui.h"

namespace g2 = game2048;

namespace {

constexpr const char* SAVE_FILE = "game2048";
constexpr const char* STATS_FILE = "game2048-stats";

// The status under the band, the 4x4 board, a line of help, and NEW along the bottom,
// which splits into YES and NO while it asks.
constexpr int MARGIN = 16;
constexpr int GAP = 12;
constexpr int INNER_WIDTH = SCREEN_WIDTH - 2 * MARGIN;
constexpr int STATUS_TOP = ui::CONTENT_TOP;
constexpr int STATUS_HEIGHT = ui::PILL_HEIGHT;
constexpr int CELL = 104;
constexpr int CELL_GAP = 8;
constexpr int BOARD_SIZE = g2::kSize * CELL + (g2::kSize - 1) * CELL_GAP;
constexpr int BOARD_LEFT = (SCREEN_WIDTH - BOARD_SIZE) / 2;
constexpr int BOARD_TOP = STATUS_TOP + STATUS_HEIGHT + 16;
constexpr int MARK = 10;        // the source's corner squares, from 128 and from 1024
constexpr int MARK_INSET = 8;
constexpr int TILE_PAD = 4;     // the least room either side of a tile's number
constexpr int MESSAGE_TOP = BOARD_TOP + BOARD_SIZE + 16;
constexpr int BUTTON_TOP = SCREEN_HEIGHT - MARGIN - ui::PILL_HEIGHT;
constexpr int HALF_WIDTH = (INNER_WIDTH - GAP) / 2;

constexpr const char* HELP = "SWIPE TO SLIDE EVERY TILE. EQUAL TILES THAT MEET MERGE. UP AND DOWN SLIDE THEM TOO.";
constexpr const char* WON_TEXT = "YOU REACHED 2048! KEEP GOING FOR A BIGGER TILE.";
constexpr const char* OVER_TEXT = "NO TILE CAN MOVE. NEW STARTS ANOTHER GAME.";
constexpr const char* ASK_TITLE = "START A NEW GAME?";
constexpr const char* ASK_TEXT = "THIS GAME WILL BE LOST. YOUR BEST SCORE IS KEPT.";

// Outline weight by value, as the source does: heavy black ghosts on e-ink, so the
// weight grows only from 1 to 3.
int weightOf(uint32_t v) {
  if (v >= 32) return 3;
  if (v >= 8) return 2;
  return 1;
}

class Game2048 final : public Game {
 public:
  const char* name() const override { return "2048"; }
  const uint8_t* icon() const override { return game2048Icon::ICON; }

  // Memory is the truth once loaded. A game that's over isn't kept, so coming back
  // starts the next one.
  void open() override {
    if (!loaded_) {
      loaded_ = true;
      load();
      if (!hasTiles()) startGame();
    } else if (game_.over) {
      startGame();
    }
    asking_ = false;
    justWon_ = false;
  }

  TapResult onTap(int x, int y) override {
    if (ui::isOnBack(x, y)) return TapResult::Leave;
    if (asking_) {
      if (ui::isInBox(x, y, MARGIN, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) {
        startGame();
        return TapResult::RedrawFull;
      }
      if (ui::isInBox(x, y, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) {
        asking_ = false;
        return TapResult::Redraw;
      }
      return TapResult::Nothing;
    }
    if (ui::isInBox(x, y, MARGIN, BUTTON_TOP, INNER_WIDTH, ui::PILL_HEIGHT)) {
      // A game that's over has nothing to lose, so it doesn't ask.
      if (game_.over) {
        startGame();
        return TapResult::RedrawFull;
      }
      asking_ = true;
      return TapResult::Redraw;
    }
    return TapResult::Nothing;
  }

  TapResult onSwipe(int fromX, int fromY, int toX, int toY) override {
    return slide(g2::dirOf(toX - fromX, toY - fromY));
  }
  TapResult onUpPressed() override { return slide(g2::Dir::Up); }
  TapResult onDownPressed() override { return slide(g2::Dir::Down); }

  void draw(uint8_t* frame) override {
    ui::drawBand(frame, name(), nullptr, true);

    // Outlined while playing, and solid once over: a fill that appears once, with the
    // full refresh, is the payoff rather than a cost.
    char status[48];
    std::snprintf(status, sizeof(status), "%s %lu   BEST %lu", game_.over ? "FINAL" : "SCORE",
                  static_cast<unsigned long>(game_.score), static_cast<unsigned long>(game_.best));
    if (game_.over) {
      fillRect(frame, MARGIN, STATUS_TOP, INNER_WIDTH, STATUS_HEIGHT, true);
    } else {
      drawRectOutline(frame, MARGIN, STATUS_TOP, INNER_WIDTH, STATUS_HEIGHT, 2);
    }
    const Font statusFont = textWidth(Font::Size20, status) <= INNER_WIDTH - 2 * GAP ? Font::Size20 : Font::Size14;
    drawTextInBox(frame, statusFont, MARGIN, STATUS_TOP, INNER_WIDTH, STATUS_HEIGHT, status, !game_.over);

    if (asking_) {
      drawAsk(frame);
      ui::drawPill(frame, MARGIN, BUTTON_TOP, HALF_WIDTH, "YES", true);
      ui::drawPill(frame, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, "NO", false);
      return;
    }

    const Font tileFont = boardFont();
    for (int i = 0; i < g2::kCells; i++) drawCell(frame, i, tileFont);
    const char* text = game_.over ? OVER_TEXT : justWon_ ? WON_TEXT : HELP;
    drawWrapped(frame, Font::Size14, MARGIN, MESSAGE_TOP, INNER_WIDTH, text, Align::Center);
    ui::drawPill(frame, MARGIN, BUTTON_TOP, INNER_WIDTH, "NEW", true);
  }

  bool saveFailed() const override { return saveFailed_; }

  void retrySave() override {
    persist();
    if (!saveFailed_) persistBest();
  }

 private:
  bool hasTiles() const {
    for (uint32_t v : game_.board) {
      if (v) return true;
    }
    return false;
  }

  TapResult slide(g2::Dir dir) {
    if (asking_) return TapResult::Nothing;
    const uint32_t bestBefore = game_.best;
    const g2::MoveResult result = g2::move(game_, dir, rng_);
    if (result == g2::MoveResult::Nothing) return TapResult::Nothing;
    justWon_ = result == g2::MoveResult::Won;
    persist();
    if (game_.best != bestBefore) persistBest();
    return result == g2::MoveResult::Moved ? TapResult::Redraw : TapResult::RedrawFull;
  }

  // One cut for every tile, the largest the widest number fits, so tiles side by side
  // match: Size30 holds three digits, Size20 five and Size14 six.
  Font boardFont() const {
    static const Font CUTS[] = {Font::Size30, Font::Size20, Font::Size14};
    for (Font font : CUTS) {
      bool fits = true;
      for (uint32_t v : game_.board) {
        char number[12];
        std::snprintf(number, sizeof(number), "%lu", static_cast<unsigned long>(v));
        if (v != 0 && textWidth(font, number) > CELL - 2 * TILE_PAD) fits = false;
      }
      if (fits) return font;
    }
    return Font::Size14;
  }

  void drawCell(uint8_t* frame, int i, Font font) {
    const int left = BOARD_LEFT + (i % g2::kSize) * (CELL + CELL_GAP);
    const int top = BOARD_TOP + (i / g2::kSize) * (CELL + CELL_GAP);
    const uint32_t v = game_.board[i];
    if (v == 0) {
      drawRectOutline(frame, left, top, CELL, CELL, ui::HAIRLINE);
      return;
    }
    drawRectOutline(frame, left, top, CELL, CELL, weightOf(v));
    if (v >= 128) drawRectOutline(frame, left + MARK_INSET, top + MARK_INSET, MARK, MARK, ui::HAIRLINE);
    if (v >= 1024) drawRectOutline(frame, left + CELL - MARK_INSET - MARK, top + MARK_INSET, MARK, MARK, ui::HAIRLINE);
    char number[12];
    std::snprintf(number, sizeof(number), "%lu", static_cast<unsigned long>(v));
    drawTextInBox(frame, font, left, top, CELL, CELL, number);
  }

  void drawAsk(uint8_t* frame) {
    // Centred where the board was. The title wraps rather than shrinking.
    const int titleHeight = wrappedHeight(Font::Size30, INNER_WIDTH, ASK_TITLE);
    const int textHeight = wrappedHeight(Font::Size20, INNER_WIDTH, ASK_TEXT);
    const int top = BOARD_TOP + (BOARD_SIZE - titleHeight - GAP - textHeight) / 2;
    drawWrapped(frame, Font::Size30, MARGIN, top, INNER_WIDTH, ASK_TITLE, Align::Center);
    drawWrapped(frame, Font::Size20, MARGIN, top + titleHeight + GAP, INNER_WIDTH, ASK_TEXT, Align::Center);
  }

  void startGame() {
    // The chip's hardware random numbers seed the rules' own generator.
    rng_ = esp_random();
    g2::newGame(game_, rng_);
    asking_ = false;
    justWon_ = false;
    persist();
  }

  void load() {
    rng_ = esp_random();
    if (!storage::ready()) return;
    uint8_t data[g2::SAVE_BYTES];
    uint8_t version = 0;
    size_t size = 0;
    if (storage::load(STATS_FILE, version, data, g2::STATS_BYTES, size) && !g2::unpackBest(version, data, size, game_.best)) {
      Serial.println("Ignoring saved 2048 best score");
    }
    if (storage::load(SAVE_FILE, version, data, sizeof(data), size) && !g2::unpackGame(version, data, size, game_)) {
      Serial.println("Ignoring saved 2048 game");
    }
  }

  // Only a game in progress has a save, so a finished one is never offered again.
  void persist() {
    if (!storage::ready()) {
      saveFailed_ = false;
      return;
    }
    if (game_.over) {
      saveFailed_ = !storage::erase(SAVE_FILE);
      return;
    }
    uint8_t data[g2::SAVE_BYTES];
    const size_t size = g2::packGame(game_, data);
    saveFailed_ = !storage::save(SAVE_FILE, g2::SAVE_VERSION, data, size);
  }

  void persistBest() {
    if (!storage::ready()) return;
    uint8_t data[g2::STATS_BYTES];
    const size_t size = g2::packBest(game_.best, data);
    if (!storage::save(STATS_FILE, g2::STATS_VERSION, data, size)) saveFailed_ = true;
  }

  g2::Game game_{};
  uint32_t rng_ = 0;
  bool asking_ = false;
  bool justWon_ = false;
  bool loaded_ = false;
  bool saveFailed_ = false;
};

}  // namespace

Game& game2048Game() {
  static Game2048 game;
  return game;
}
