#include "patchworkdoodle.h"

#include <Arduino.h>
#include <esp_random.h>

#include <cstdio>

#include "core/graphics.h"
#include "core/storage.h"
#include "core/text.h"
#include "patchworkdoodle_cards.h"
#include "patchworkdoodle_icon.h"
#include "patchworkdoodle_rules.h"
#include "patchworkdoodle_save.h"
#include "ui/ui.h"

namespace pd = patchworkdoodle;

namespace {

constexpr const char* SAVE_FILE = "patchworkdoodle";

// Landscape, 800 x 480, because two rows of four cards need the width. From the top: the status
// capsule, the cards, then the die and the buttons along the bottom.
constexpr int WIDTH = LANDSCAPE_WIDTH;
constexpr int HEIGHT = LANDSCAPE_HEIGHT;
constexpr int MARGIN = 16;
constexpr int GAP = 12;
constexpr int INNER_WIDTH = WIDTH - 2 * MARGIN;
constexpr int STATUS_TOP = ui::LANDSCAPE_CONTENT_TOP + 8;
constexpr int STATUS_HEIGHT = 36;
constexpr int CARDS_TOP = STATUS_TOP + STATUS_HEIGHT + GAP;
constexpr int BUTTON_TOP = HEIGHT - MARGIN - ui::PILL_HEIGHT;
constexpr int CARDS_BOTTOM = BUTTON_TOP - GAP;
constexpr int CARD_RADIUS = 14;
constexpr int SQUARE_GAP = 3;  // white between squares, so each one reads

// The table: a gutter on the left for the marker before the first card, then two rows of four.
constexpr int GUTTER = 40;
constexpr int TABLE_LEFT = MARGIN + GUTTER;
constexpr int CARD_WIDTH = (WIDTH - MARGIN - TABLE_LEFT - 3 * GAP) / 4;
constexpr int CARD_HEIGHT = (CARDS_BOTTOM - CARDS_TOP - GAP) / 2;
constexpr int CARD_CELL = 26;
constexpr int LABEL_HEIGHT = 22;  // the card's number, top left
constexpr int PICK_OUTSET = 8;    // the frame round the picked card sits in the gap

static_assert(CARD_CELL * pd::kMaxWidth + 2 * GAP <= CARD_WIDTH, "a patch is wider than its card");
static_assert(CARD_CELL * pd::kMaxHeight + LABEL_HEIGHT + 6 <= CARD_HEIGHT, "a patch is taller than its card");
static_assert(PICK_OUTSET < GAP, "the picked frame would touch the next card");

// The starter card, one big card shaped like the paper one (3:2).
constexpr int STARTER_HEIGHT = CARDS_BOTTOM - CARDS_TOP;
constexpr int STARTER_WIDTH = STARTER_HEIGHT * 3 / 2;
constexpr int STARTER_LEFT = (WIDTH - STARTER_WIDTH) / 2;
constexpr int STARTER_CELL = 52;

static_assert(STARTER_CELL * pd::kMaxWidth + 2 * GAP <= STARTER_WIDTH, "a starter patch is wider than its card");
static_assert(STARTER_CELL * pd::kMaxHeight + LABEL_HEIGHT + 6 <= STARTER_HEIGHT, "a starter patch is too tall");

int slotLeft(int slot) { return TABLE_LEFT + (slot % 4) * (CARD_WIDTH + GAP); }
int slotTop(int slot) { return CARDS_TOP + (slot / 4) * (CARD_HEIGHT + GAP); }

// The buttons. Starter: SHUFFLE, DEAL (wider), START. Play: the die, then ROLL, REMOVE,
// NEXT ROUND and NEW. draw() and onTap() both ask.
struct Box {
  int left;
  int width;
};

constexpr int SIDE_WIDTH = 180;
constexpr Box SHUFFLE_BOX = {MARGIN, SIDE_WIDTH};
constexpr Box DEAL_BOX = {MARGIN + SIDE_WIDTH + GAP, INNER_WIDTH - 2 * SIDE_WIDTH - 2 * GAP};
constexpr Box START_BOX = {MARGIN + INNER_WIDTH - SIDE_WIDTH, SIDE_WIDTH};

constexpr int DIE_SIZE = ui::PILL_HEIGHT;
constexpr int ROLL_WIDTH = 174;
constexpr int REMOVE_WIDTH = 174;
constexpr int NEW_WIDTH = 120;
constexpr Box ROLL_BOX = {MARGIN + DIE_SIZE + GAP, ROLL_WIDTH};
constexpr Box REMOVE_BOX = {ROLL_BOX.left + ROLL_WIDTH + GAP, REMOVE_WIDTH};
constexpr Box NEW_BOX = {MARGIN + INNER_WIDTH - NEW_WIDTH, NEW_WIDTH};
constexpr Box NEXT_BOX = {REMOVE_BOX.left + REMOVE_WIDTH + GAP, NEW_BOX.left - GAP - (REMOVE_BOX.left + REMOVE_WIDTH + GAP)};

bool onBox(int x, int y, Box box) { return ui::isInBox(x, y, box.left, BUTTON_TOP, box.width, ui::PILL_HEIGHT); }

void drawButton(uint8_t* frame, Box box, const char* label, bool enabled, bool main) {
  if (enabled) {
    ui::drawPill(frame, box.left, BUTTON_TOP, box.width, label, main);
  } else {
    ui::drawDimmedPill(frame, box.left, BUTTON_TOP, box.width, label);
  }
}

void fillDisc(uint8_t* frame, int cx, int cy, int radius) { drawRing(frame, cx, cy, radius, radius, true); }

// The marker: a pawn standing on its base, centred on (cx, cy), `unit` pixels to a step.
void drawPawn(uint8_t* frame, int cx, int cy, int unit) {
  const int top = cy - 9 * unit;
  fillDisc(frame, cx, top + 3 * unit, 3 * unit);
  for (int row = 0; row < 10 * unit; row++) {
    const int half = unit + (row * 3) / 10;  // widens from the neck to the base
    fillRect(frame, cx - half, top + 6 * unit + row, 2 * half + 1, 1, true);
  }
  fillRect(frame, cx - 6 * unit, top + 16 * unit, 12 * unit + 1, 2 * unit, true);
}

// A patch centred in a box, every square solid black, with white between squares.
void drawShape(uint8_t* frame, const pd::Shape& shape, int left, int top, int width, int height, int cell) {
  const int w = pd::width(shape), h = pd::height(shape);
  const int x0 = left + (width - w * cell) / 2;
  const int y0 = top + (height - h * cell) / 2;
  for (int y = 0; y < h; y++) {
    for (int x = 0; x < w; x++) {
      if (!pd::filled(shape, x, y)) continue;
      fillRect(frame, x0 + x * cell + SQUARE_GAP / 2, y0 + y * cell + SQUARE_GAP / 2, cell - SQUARE_GAP,
               cell - SQUARE_GAP, true);
    }
  }
}

// A card: its outline, its number as printed (S03, P17) and its patch, centred below the number.
void drawCard(uint8_t* frame, int left, int top, int width, int height, int cell, int card, bool starter) {
  drawRoundRectOutline(frame, left, top, width, height, CARD_RADIUS, ui::RULE);
  if (card < 0) return;
  char number[16];
  std::snprintf(number, sizeof(number), "%c%02d", starter ? 'S' : 'P', card + 1);
  ui::drawTextLeft(frame, Font::Size14, left + 10, top + 6, LABEL_HEIGHT - 6, number);
  const pd::Shape& shape = starter ? pd::kStarter[card] : pd::kPlay[card];
  drawShape(frame, shape, left, top + LABEL_HEIGHT, width, height - LABEL_HEIGHT - 6, cell);
}

// The die: a rounded square with the last roll's pips, blank before a roll.
void drawDie(uint8_t* frame, int face) {
  constexpr int left = MARGIN;
  drawRoundRectOutline(frame, left, BUTTON_TOP, DIE_SIZE, DIE_SIZE, 10, ui::RULE);
  const int c = DIE_SIZE / 2, off = DIE_SIZE / 4, r = 5;
  const int cx = left + c, cy = BUTTON_TOP + c;
  if (face == 1 || face == 3) fillDisc(frame, cx, cy, r);
  if (face >= 2) {
    fillDisc(frame, cx - off, cy + off, r);
    fillDisc(frame, cx + off, cy - off, r);
  }
}

uint32_t seed() {
  const uint32_t s = esp_random();
  return s != 0 ? s : 1;
}

int rollFace() {
  int face = 0;
  while (face == 0) face = pd::dieFace(esp_random());
  return face;
}

class PatchworkDoodle final : public Game {
 public:
  const char* name() const override { return "PATCHWORK DOODLE"; }
  const uint8_t* icon() const override { return patchworkdoodleIcon::ICON; }
  bool landscape() const override { return true; }

  void open() override {
    if (!loaded_) {
      loaded_ = true;
      load();
    }
    // A finished game isn't kept: it opens on a fresh starter deck.
    if (!fresh_ && pd::gameOver(state_)) fresh_ = true;
    if (fresh_) {
      pd::newGame(state_, seed(), seed());
      fresh_ = false;
      persist();
    }
    newArmed_ = false;
  }

  TapResult onTap(int x, int y) override {
    if (ui::isOnBack(x, y)) {
      newArmed_ = false;
      return TapResult::Leave;
    }
    if (state_.phase == pd::Phase::Starter) {
      if (onBox(x, y, SHUFFLE_BOX)) return apply(pd::shuffleStarter(state_, seed()));
      if (onBox(x, y, DEAL_BOX)) return apply(pd::deal(state_));
      if (onBox(x, y, START_BOX)) return apply(pd::startPlay(state_));
      return TapResult::Nothing;
    }
    if (onBox(x, y, ROLL_BOX)) return act(pd::roll(state_, rollFace()));
    if (onBox(x, y, REMOVE_BOX)) return act(pd::remove(state_));
    if (onBox(x, y, NEXT_BOX)) return act(pd::nextRound(state_));
    if (onBox(x, y, NEW_BOX)) {
      // The game in play would be lost, so the first tap only asks. A finished game has nothing
      // to lose.
      if (!newArmed_ && !pd::gameOver(state_)) {
        newArmed_ = true;
        return TapResult::Redraw;
      }
      newArmed_ = false;
      return apply(pd::newGame(state_, seed(), seed()));
    }
    return disarm();
  }

  // Down does the one thing there is to do next: deal, roll, remove or start the next round.
  TapResult onDownPressed() override {
    if (state_.phase == pd::Phase::Starter) return apply(pd::deal(state_));
    if (state_.picked) return act(pd::remove(state_));
    if (pd::roundOver(state_)) return act(pd::nextRound(state_));
    return act(pd::roll(state_, rollFace()));
  }

  void draw(uint8_t* frame) override {
    char round[16] = "";
    if (state_.phase == pd::Phase::Play) std::snprintf(round, sizeof(round), "ROUND %d OF %d", state_.round, pd::kRounds);
    ui::drawBand(frame, name(), round[0] != '\0' ? round : nullptr, true, Font::Size20);
    drawStatus(frame);
    if (state_.phase == pd::Phase::Starter) {
      drawStarter(frame);
    } else {
      drawTable(frame);
    }
  }

  bool saveFailed() const override { return saveFailed_; }
  void retrySave() override { persist(); }

 private:
  // A move that changed nothing still takes back a NEW waiting for its second tap.
  TapResult act(pd::Change change) {
    if (change == pd::Change::None) return disarm();
    newArmed_ = false;
    return apply(change);
  }

  TapResult disarm() {
    if (!newArmed_) return TapResult::Nothing;
    newArmed_ = false;
    return TapResult::Redraw;
  }

  TapResult apply(pd::Change change) {
    if (change == pd::Change::None) return TapResult::Nothing;
    persist();
    return change == pd::Change::Full ? TapResult::RedrawFull : TapResult::Redraw;
  }

  // What to do next on the left, and the cards left on the right. Solid once the starters are
  // all out or the game is over.
  void drawStatus(uint8_t* frame) const {
    char text[48];
    char count[32] = "";
    bool solid = false;
    if (state_.phase == pd::Phase::Starter) {
      if (state_.starter.drawn == 0) {
        std::snprintf(text, sizeof(text), "STARTING PATCHES: TAP DEAL");
      } else if (pd::starterEmpty(state_)) {
        std::snprintf(text, sizeof(text), "ALL %d STARTERS DEALT", pd::kStarterCount);
        solid = true;
      } else {
        std::snprintf(text, sizeof(text), "STARTER %d OF %d", state_.starter.drawn, pd::kStarterCount);
      }
    } else if (pd::gameOver(state_)) {
      std::snprintf(text, sizeof(text), "GAME OVER");
      solid = true;
    } else if (pd::roundOver(state_)) {
      std::snprintf(text, sizeof(text), "ROUND %d OVER: THESE TWO GO ON", state_.round);
    } else if (state_.picked) {
      std::snprintf(text, sizeof(text), "DRAW P%02d, THEN REMOVE IT", state_.slots[state_.marker] + 1);
    } else {
      std::snprintf(text, sizeof(text), "ROLL TO PICK A CARD");
    }
    if (state_.phase == pd::Phase::Play && !pd::roundOver(state_)) {
      std::snprintf(count, sizeof(count), "%d LEFT, ROUND ENDS AT %d", pd::cardsOnTable(state_),
                    pd::roundEndsAt(state_.round));
    }
    if (solid) {
      fillRect(frame, MARGIN, STATUS_TOP, INNER_WIDTH, STATUS_HEIGHT, true);
    } else {
      drawRectOutline(frame, MARGIN, STATUS_TOP, INNER_WIDTH, STATUS_HEIGHT, 2);
    }
    if (count[0] == '\0') {
      drawTextInBox(frame, Font::Size20, MARGIN, STATUS_TOP, INNER_WIDTH, STATUS_HEIGHT, text, !solid);
      return;
    }
    ui::drawTextLeft(frame, Font::Size20, MARGIN + 14, STATUS_TOP, STATUS_HEIGHT, text);
    const int right = MARGIN + INNER_WIDTH - 14 - textWidth(Font::Size14, count);
    ui::drawTextLeft(frame, Font::Size14, right, STATUS_TOP, STATUS_HEIGHT, count);
  }

  void drawStarter(uint8_t* frame) const {
    const int card = pd::starterCard(state_);
    drawCard(frame, STARTER_LEFT, CARDS_TOP, STARTER_WIDTH, STARTER_HEIGHT, STARTER_CELL, card, true);
    if (card < 0) drawTextInBox(frame, Font::Size20, STARTER_LEFT, CARDS_TOP, STARTER_WIDTH, STARTER_HEIGHT, "TAP DEAL");
    drawButton(frame, SHUFFLE_BOX, "SHUFFLE", state_.starter.drawn > 0, false);
    drawButton(frame, DEAL_BOX, "DEAL", !pd::starterEmpty(state_), true);
    ui::drawPill(frame, START_BOX.left, BUTTON_TOP, START_BOX.width, "START", false);
  }

  void drawTable(uint8_t* frame) const {
    for (int slot = 0; slot < pd::kSlots; slot++) {
      const int left = slotLeft(slot), top = slotTop(slot);
      const uint8_t card = state_.slots[slot];
      if (card == pd::kEmpty) {
        // A taken card leaves a faint outline, and the marker stands in it if it's there.
        drawRoundRectOutline(frame, left, top, CARD_WIDTH, CARD_HEIGHT, CARD_RADIUS, ui::HAIRLINE);
        if (state_.marker == slot) drawPawn(frame, left + CARD_WIDTH / 2, top + CARD_HEIGHT / 2, 4);
        continue;
      }
      drawCard(frame, left, top, CARD_WIDTH, CARD_HEIGHT, CARD_CELL, card, false);
      if (pd::pickedSlot(state_) == slot) {
        drawRoundRectOutline(frame, left - PICK_OUTSET, top - PICK_OUTSET, CARD_WIDTH + 2 * PICK_OUTSET,
                             CARD_HEIGHT + 2 * PICK_OUTSET, CARD_RADIUS + PICK_OUTSET, ui::FRAME);
      }
    }
    if (state_.marker == pd::kBeforeFirst) drawPawn(frame, MARGIN + GUTTER / 2 - 2, slotTop(0) + CARD_HEIGHT / 2, 3);

    drawDie(frame, state_.die);
    const bool over = pd::roundOver(state_);
    drawButton(frame, ROLL_BOX, "ROLL", !state_.picked && !over, true);
    drawButton(frame, REMOVE_BOX, "REMOVE", state_.picked, true);
    drawButton(frame, NEXT_BOX, "NEXT ROUND", over && state_.round < pd::kRounds, true);
    ui::drawPill(frame, NEW_BOX.left, BUTTON_TOP, NEW_BOX.width, newArmed_ ? "SURE?" : "NEW", pd::gameOver(state_));
  }

  // ---- Saves ----

  void load() {
    fresh_ = true;
    if (!storage::ready()) return;
    uint8_t data[pd::SAVE_SIZE];
    uint8_t version = 0;
    size_t size = 0;
    if (!storage::load(SAVE_FILE, version, data, sizeof(data), size)) return;
    if (pd::unpack(version, data, size, state_)) {
      fresh_ = false;
    } else {
      Serial.println("Ignoring saved Patchwork Doodle game");
    }
  }

  // Every deal, roll and removal is saved as it happens. The end of round 3 ends the game, so its
  // save is erased.
  void persist() {
    if (!storage::ready()) {
      saveFailed_ = false;
      return;
    }
    if (pd::gameOver(state_)) {
      saveFailed_ = !storage::erase(SAVE_FILE);
      return;
    }
    uint8_t data[pd::SAVE_SIZE];
    const size_t size = pd::pack(state_, data);
    saveFailed_ = !storage::save(SAVE_FILE, pd::SAVE_VERSION, data, size);
  }

  pd::State state_{};
  bool loaded_ = false;
  bool fresh_ = true;
  bool newArmed_ = false;
  bool saveFailed_ = false;
};

}  // namespace

Game& patchworkDoodleGame() {
  static PatchworkDoodle game;
  return game;
}
