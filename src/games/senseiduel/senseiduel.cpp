#include "senseiduel.h"

#include <Arduino.h>
#include <esp_random.h>

#include <cstring>
#include <new>

#include "core/graphics.h"
#include "core/storage.h"
#include "core/text.h"
#include "senseiduel_cards.h"
#include "senseiduel_icon.h"
#include "senseiduel_layout.h"
#include "senseiduel_rules.h"
#include "senseiduel_save.h"
#include "ui/ui.h"

namespace sd = senseiduel;

namespace {

constexpr const char* SAVE_FILE = "senseiduel";
constexpr size_t FRAME_BYTES = static_cast<size_t>(EInkDisplay::DISPLAY_WIDTH_BYTES) * EInkDisplay::DISPLAY_HEIGHT;
constexpr int INNER_WIDTH = SCREEN_WIDTH - 2 * sd::kMargin;
static_assert(sd::kScreenWidth == SCREEN_WIDTH && sd::kScreenHeight == SCREEN_HEIGHT, "the layout's screen is the panel's");
static_assert(sd::kContentTop == ui::CONTENT_TOP, "the layout starts with the content");
// The start screen's DEAL sits where every game's bottom pill does.
constexpr int DEAL_TOP = SCREEN_HEIGHT - sd::kMargin - ui::PILL_HEIGHT;

// The start screen's three steps, short enough to read at a glance.
constexpr const char* START_STEPS[] = {
    "LAY IT FLAT BETWEEN YOU.",
    "DEAL. TAP YOUR PIECES' COLOUR.",
    "TAP THE CARD YOU MOVED WITH, THEN SWAP.",
};

// The moves' grey: every other dot, darker than DESIGN.md's one in four so the moves stand out on
// the panel from across the table.
void fillGrey(uint8_t* frame, int left, int top, int width, int height) {
  for (int y = top; y < top + height; y++) {
    for (int x = left; x < left + width; x++) {
      if ((x + y) % 2 == 0) setPixel(frame, x, y, true);
    }
  }
}

void drawPill(uint8_t* frame, const sd::Rect& r, const char* label, bool live) {
  if (live) {
    ui::drawPill(frame, r.x, r.y, r.w, label, true, r.h);
  } else {
    ui::drawDimmedPill(frame, r.x, r.y, r.w, label, r.h);
  }
}

// A card as its holder sees it: its colour mark and name across the top, then the 5 x 5 grid, the
// piece black and its moves grey. No border, except a thick frame round a picked card.
void drawCard(uint8_t* frame, const sd::Rect& r, int id, bool picked) {
  const sd::Card& card = sd::kDeck[id];
  if (picked) drawRectOutline(frame, r.x, r.y, r.w, r.h, ui::FRAME);
  // The mark and the name, centred together: a solid square for red, an outlined one for blue.
  constexpr int MARK = 12;
  constexpr int MARK_GAP = 6;
  const int nameWidth = textWidth(Font::Size14, card.name);
  const int markLeft = r.x + (r.w - MARK - MARK_GAP - nameWidth) / 2;
  const int markTop = r.y + sd::kNameTop + (sd::kNameHeight - MARK) / 2;
  if (card.colour == sd::Colour::Red) {
    fillRect(frame, markLeft, markTop, MARK, MARK, true);
  } else {
    drawRectOutline(frame, markLeft, markTop, MARK, MARK, 2);
  }
  ui::drawTextLeft(frame, Font::Size14, markLeft + MARK + MARK_GAP, r.y + sd::kNameTop, sd::kNameHeight, card.name);
  const int left = r.x + (r.w - 5 * sd::kCell) / 2;
  const int top = r.y + sd::kGridTop;
  for (int i = 0; i < 25; i++) {
    const int x = left + (i % 5) * sd::kCell;
    const int y = top + (i / 5) * sd::kCell;
    if (card.pattern[i] == '#') fillRect(frame, x, y, sd::kCell, sd::kCell, true);
    if (card.pattern[i] == 'o') fillGrey(frame, x, y, sd::kCell, sd::kCell);
    drawRectOutline(frame, x, y, sd::kCell + 1, sd::kCell + 1, ui::HAIRLINE);
  }
}

class SenseiDuel final : public Game {
 public:
  const char* name() const override { return "SENSEI DUEL"; }
  const uint8_t* icon() const override { return senseiDuelIcon::ICON; }

  void open() override {
    confirmEnd_ = false;
    if (loaded_) return;
    loaded_ = true;
    load();
  }

  TapResult onTap(int x, int y) override {
    if (ui::isOnBack(x, y)) {
      if (confirmEnd_) {
        confirmEnd_ = false;
        return TapResult::Redraw;
      }
      return TapResult::Leave;
    }
    if (state_.phase == sd::Phase::Start) {
      if (!ui::isInBox(x, y, sd::kMargin, DEAL_TOP, INNER_WIDTH, ui::PILL_HEIGHT)) return TapResult::Nothing;
      const uint64_t seed = (static_cast<uint64_t>(esp_random()) << 32) ^ static_cast<uint64_t>(micros()) ^ esp_random();
      return apply(sd::deal(state_, seed));
    }
    if (confirmEnd_) {
      if (sd::yesPill().contains(x, y)) {
        confirmEnd_ = false;
        return apply(sd::endGame(state_));
      }
      if (sd::noPill().contains(x, y)) {
        confirmEnd_ = false;
        return TapResult::Redraw;
      }
      return TapResult::Nothing;
    }
    if (sd::undoPill().contains(x, y)) return apply(sd::undo(state_));
    if (sd::endPill().contains(x, y)) {
      confirmEnd_ = true;
      return TapResult::Redraw;
    }
    for (int player = 0; player < sd::kPlayers; player++) {
      switch (sd::halfTapAt(player, x, y)) {
        case sd::HalfTap::Card0:
          return apply(sd::select(state_, player, 0));
        case sd::HalfTap::Card1:
          return apply(sd::select(state_, player, 1));
        case sd::HalfTap::Status:
          return state_.phase == sd::Phase::Choosing ? apply(sd::chooseColour(state_, player, sd::Colour::Red)) : TapResult::Nothing;
        case sd::HalfTap::Action:
          return apply(state_.phase == sd::Phase::Choosing ? sd::chooseColour(state_, player, sd::Colour::Blue) : sd::swap(state_, player));
        case sd::HalfTap::Nothing:
          break;
      }
    }
    return TapResult::Nothing;
  }

  void draw(uint8_t* frame) override {
    ui::drawBand(frame, name(), nullptr, true);
    if (state_.phase == sd::Phase::Start) {
      drawStart(frame);
      return;
    }
    drawHalf(frame, 0);
    drawTurned(frame, sd::half(), [this](uint8_t* buf) { drawHalf(buf, 1); });

    if (confirmEnd_) {
      drawTextInBox(frame, Font::Size30, sd::askBox().x, sd::askBox().y, sd::askBox().w, sd::askBox().h, "END THIS GAME?");
      drawPill(frame, sd::noPill(), "NO", true);
      drawPill(frame, sd::yesPill(), "YES", true);
      return;
    }
    // The common card faces the player to move, who takes it with a SWAP.
    if (state_.phase == sd::Phase::Playing && state_.mover == 1) {
      drawTurned(frame, sd::commonCard(), [this](uint8_t* buf) { drawCard(buf, sd::commonCard(), state_.common, false); });
    } else {
      drawCard(frame, sd::commonCard(), state_.common, false);
    }
    drawPill(frame, sd::undoPill(), "UNDO", sd::canUndo(state_));
    drawPill(frame, sd::endPill(), "END", true);
  }

  bool saveFailed() const override { return saveFailed_; }
  void retrySave() override { persist(); }

 private:
  // One player's half as PLAYER 1's is laid out: the two cards, then their colour and whether
  // it's their turn, and SWAP; or, before the colours are known, RED PIECES and BLUE PIECES.
  // PLAYER 2's is drawn the same way and then turned.
  void drawHalf(uint8_t* frame, int player) {
    const bool moving = state_.phase == sd::Phase::Playing && state_.mover == player;
    for (int slot = 0; slot < sd::kHand; slot++) {
      drawCard(frame, sd::handCard(slot), state_.hand[player][slot], moving && state_.selected == slot);
    }
    if (state_.phase == sd::Phase::Choosing) {
      drawPill(frame, sd::statusBox(), "RED PIECES", true);
      drawPill(frame, sd::actionPill(), "BLUE PIECES", true);
      return;
    }
    // RED or BLUE, and the turn: before the first swap it says who starts, which the common
    // card's mark explains.
    const bool red = sd::colourOf(state_, player) == sd::Colour::Red;
    const char* status = red ? "RED" : "BLUE";
    if (moving) {
      if (state_.historyCount == 0) {
        status = red ? "RED: YOU START" : "BLUE: YOU START";
      } else {
        status = red ? "RED: YOUR TURN" : "BLUE: YOUR TURN";
      }
    }
    const sd::Rect s = sd::statusBox();
    drawRectOutline(frame, s.x, s.y, s.w, s.h, moving ? ui::FRAME : ui::HAIRLINE);
    const Font font = textWidth(Font::Size20, status) <= s.w - 16 ? Font::Size20 : Font::Size14;
    drawTextInBox(frame, font, s.x, s.y, s.w, s.h, status);
    drawPill(frame, sd::actionPill(), "SWAP", sd::canSwap(state_, player));
  }

  // Draws into the scratch frame, then copies the rectangle across turned 180 degrees about the
  // middle of the content area.
  template <typename Draw>
  void drawTurned(uint8_t* frame, const sd::Rect& r, Draw draw) {
    if (scratch_ == nullptr) scratch_ = new (std::nothrow) uint8_t[FRAME_BYTES];
    if (scratch_ == nullptr) return;
    std::memset(scratch_, 0xFF, FRAME_BYTES);
    draw(scratch_);
    for (int y = r.y; y < r.y + r.h; y++) {
      for (int x = r.x; x < r.x + r.w; x++) setPixel(frame, sd::turnX(x), sd::turnY(y), getPixel(scratch_, x, y));
    }
  }

  // A numbered step: the number in a ring, the text beside it. Returns the height it took.
  int drawStep(uint8_t* frame, int n, int y, const char* text) {
    constexpr int R = 20;
    drawRing(frame, sd::kMargin + R, y + R, R, 3, true);
    const char digit[2] = {static_cast<char>('0' + n), 0};
    drawTextInBox(frame, Font::Size20, sd::kMargin, y, 2 * R, 2 * R, digit);
    const int left = sd::kMargin + 2 * R + 14;
    const int width = SCREEN_WIDTH - sd::kMargin - left;
    const int h = wrappedHeight(Font::Size20, width, text);
    drawWrapped(frame, Font::Size20, left, y + (h < 2 * R ? (2 * R - h) / 2 : 0), width, text);
    return h > 2 * R ? h : 2 * R;
  }

  // The key to the cards' marks, drawn with the marks themselves: a solid square for red, an
  // outlined one for blue.
  void drawKey(uint8_t* frame, int y) {
    constexpr int MARK = 20;
    constexpr int GAP = MARK / 2;
    constexpr int SPACE = 3 * MARK;
    const int redWidth = textWidth(Font::Size20, "RED");
    const int blueWidth = textWidth(Font::Size20, "BLUE");
    int x = (SCREEN_WIDTH - (MARK + GAP + redWidth + SPACE + MARK + GAP + blueWidth)) / 2;
    fillRect(frame, x, y + 4, MARK, MARK, true);
    x += MARK + GAP;
    ui::drawTextLeft(frame, Font::Size20, x, y, MARK + 8, "RED");
    x += redWidth + SPACE;
    drawRectOutline(frame, x, y + 4, MARK, MARK, 3);
    x += MARK + GAP;
    ui::drawTextLeft(frame, Font::Size20, x, y, MARK + 8, "BLUE");
  }

  // The headline, three numbered steps, the key to the cards' colours, then DEAL.
  void drawStart(uint8_t* frame) {
    constexpr int STEP_GAP = 28;
    const int top = ui::CONTENT_TOP;
    drawTextInBox(frame, Font::Size30, sd::kMargin, top, INNER_WIDTH, 44, "ONITAMA CARDS");
    int y = top + 70;
    for (int k = 0; k < 3; k++) y += drawStep(frame, k + 1, y, START_STEPS[k]) + STEP_GAP;
    y += STEP_GAP;
    drawKey(frame, y);
    drawTextInBox(frame, Font::Size14, sd::kMargin, y + 40, INNER_WIDTH, 28, "COMMON CARD'S COLOUR STARTS");
    ui::drawPill(frame, sd::kMargin, DEAL_TOP, INNER_WIDTH, "DEAL", true);
  }

  TapResult apply(sd::Change change) {
    switch (change) {
      case sd::Change::None:
        return TapResult::Nothing;
      case sd::Change::View:
        return TapResult::Redraw;
      case sd::Change::Move:
        persist();
        return TapResult::Redraw;
      case sd::Change::NewGame:
        persist();
        return TapResult::RedrawFull;
    }
    return TapResult::Nothing;
  }

  void load() {
    if (!storage::ready()) return;
    uint8_t data[sd::SAVE_MAX];
    uint8_t version = 0;
    size_t size = 0;
    if (storage::load(SAVE_FILE, version, data, sizeof(data), size) && !sd::unpack(version, data, size, state_)) {
      Serial.println("Ignoring saved Sensei Duel game");
    }
  }

  // The cards and the swaps on every change; the file goes once the game ends.
  void persist() {
    if (!storage::ready()) {
      saveFailed_ = false;
      return;
    }
    if (state_.phase == sd::Phase::Start) {
      saveFailed_ = !storage::erase(SAVE_FILE);
      return;
    }
    uint8_t data[sd::SAVE_MAX];
    const size_t size = sd::pack(state_, data);
    saveFailed_ = !storage::save(SAVE_FILE, sd::SAVE_VERSION, data, size);
  }

  sd::State state_{};
  uint8_t* scratch_ = nullptr;  // 48 KB, on the heap and so in PSRAM, made on the first turned draw
  bool confirmEnd_ = false;
  bool loaded_ = false;
  bool saveFailed_ = false;
};

}  // namespace

Game& senseiDuelGame() {
  static SenseiDuel game;
  return game;
}
