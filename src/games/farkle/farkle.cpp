#include "farkle.h"

#include <Arduino.h>
#include <esp_random.h>

#include <cstdio>

#include "core/graphics.h"
#include "core/storage.h"
#include "core/text.h"
#include "farkle_flow.h"
#include "farkle_icon.h"
#include "farkle_rules.h"
#include "farkle_save.h"
#include "ui/ui.h"

namespace fk = farkle;

namespace {

constexpr const char* GAME_FILE = "farkle";
constexpr const char* RECORD_FILE = "farkle-record";

constexpr int MARGIN = 16;
constexpr int GAP = 12;
constexpr int INNER_WIDTH = SCREEN_WIDTH - 2 * MARGIN;
constexpr int HALF_WIDTH = (INNER_WIDTH - GAP) / 2;
constexpr int BUTTON_TOP = SCREEN_HEIGHT - MARGIN - ui::PILL_HEIGHT;
constexpr int UPPER_PILL_TOP = BUTTON_TOP - GAP - ui::PILL_HEIGHT;

// The board, from the top: the two players' scores, the status capsule, six dice in two rows,
// the tray of dice kept this turn, then the message and the buttons anchored at the bottom.
constexpr int SCORE_TOP = ui::CONTENT_TOP;
constexpr int SCORE_HEIGHT = 84;
constexpr int STATUS_TOP = SCORE_TOP + SCORE_HEIGHT + 10;
constexpr int STATUS_HEIGHT = 44;
constexpr int DIE = 130;
constexpr int DIE_GAP = 24;
constexpr int DIE_RADIUS = 16;
constexpr int DICE_LEFT = (SCREEN_WIDTH - (3 * DIE + 2 * DIE_GAP)) / 2;
constexpr int DICE_TOP = STATUS_TOP + STATUS_HEIGHT + 20;
// The chosen frame: 3 px of air, then a 4 px line, outside the die.
constexpr int CHOSEN_OUTSET = 3 + ui::FRAME;
static_assert(2 * CHOSEN_OUTSET < DIE_GAP, "two chosen dice's frames must not touch");
constexpr int TRAY_TOP = DICE_TOP + 2 * DIE + DIE_GAP + 18;
constexpr int SMALL = 40;
constexpr int SMALL_GAP = 8;
constexpr int MESSAGE_HEIGHT = 30;
constexpr int MESSAGE_TOP = BUTTON_TOP - GAP - MESSAGE_HEIGHT;
static_assert(TRAY_TOP + SMALL + 8 <= MESSAGE_TOP, "the tray fits above the message");

// A die's pips in a 3x3 lattice: bit 8 is the top left, bit 0 the bottom right.
constexpr uint16_t PIPS[7] = {0, 0b000010000, 0b100000001, 0b100010001, 0b101000101, 0b101010101, 0b101101101};

// HOW TO PLAY, page 1: the rules, one short line each.
constexpr const char* RULE_LINES[] = {
    "ROLL, AND SET ASIDE DICE THAT SCORE.",
    "ROLL THE REST, OR BANK YOUR POINTS.",
    "NOTHING SCORES? FARKLE! TURN LOST.",
    "ALL SIX SCORED? ROLL ALL SIX AGAIN.",
    "FIRST BANK: 500 OR MORE.",
    "FIRST TO 10,000 WINS.",
};

// Page 2: each way to score, as the dice and their points.
struct ScoreRow {
  uint8_t faces[6];
  int n;
  const char* label;
};

constexpr ScoreRow SCORE_ROWS[] = {
    {{1}, 1, "100"},
    {{5}, 1, "50"},
    {{4, 4, 4}, 3, "FACE X 100"},
    {{1, 1, 1}, 3, "300"},
    {{4, 4, 4, 4}, 4, "1,000"},
    {{4, 4, 4, 4, 4}, 5, "2,000"},
    {{4, 4, 4, 4, 4, 4}, 6, "3,000"},
    {{1, 2, 3, 4, 5, 6}, 6, "1,500"},
    {{2, 2, 3, 3, 6, 6}, 6, "1,500"},
    {{3, 3, 3, 3, 6, 6}, 6, "1,500"},
    {{2, 2, 2, 5, 5, 5}, 6, "2,500"},
};
constexpr int SCORE_ROW_COUNT = sizeof(SCORE_ROWS) / sizeof(SCORE_ROWS[0]);
constexpr int RULE_DIE = 40;
constexpr int RULE_DIE_GAP = 6;
constexpr int SCORE_ROW_HEIGHT = 54;
static_assert(ui::CONTENT_TOP + SCORE_ROW_COUNT * SCORE_ROW_HEIGHT <= BUTTON_TOP - GAP, "the scoring fits above DONE");

enum class Mode { Menu, Board, Result, Rules, Confirm };

int dieLeft(int i) { return DICE_LEFT + (i % 3) * (DIE + DIE_GAP); }
int dieTop(int i) { return DICE_TOP + (i / 3) * (DIE + DIE_GAP); }

// The die under a screen position, its frame included, or -1. draw() places dice the same way.
int dieAt(int x, int y) {
  for (int i = 0; i < fk::kDice; i++) {
    if (ui::isInBox(x, y, dieLeft(i) - CHOSEN_OUTSET, dieTop(i) - CHOSEN_OUTSET, DIE + 2 * CHOSEN_OUTSET,
                    DIE + 2 * CHOSEN_OUTSET)) {
      return i;
    }
  }
  return -1;
}

// "10,050": scores are read at a glance.
void formatPoints(int value, char* out, size_t size) {
  if (value >= 1000) {
    std::snprintf(out, size, "%d,%03d", value / 1000, value % 1000);
  } else {
    std::snprintf(out, size, "%d", value);
  }
}

// One dot in four, the only grey: a die that can't be chosen.
void dither(uint8_t* frame, int left, int top, int width, int height) {
  for (int y = top; y < top + height; y++) {
    for (int x = left; x < left + width; x++) {
      if (x % 2 == 0 && y % 2 == 0) setPixel(frame, x, y, true);
    }
  }
}

void drawPips(uint8_t* frame, int left, int top, int side, int face) {
  if (face < 1 || face > fk::kFaces) return;
  const int pip = side * 2 / 13;
  const int inset = side * 2 / 11;
  const int xs[3] = {left + inset, left + (side - pip) / 2, left + side - inset - pip};
  const int ys[3] = {top + inset, top + (side - pip) / 2, top + side - inset - pip};
  for (int row = 0; row < 3; row++) {
    for (int column = 0; column < 3; column++) {
      if (!(PIPS[face] & (1u << (8 - (row * 3 + column))))) continue;
      const int r = pip / 2;
      drawRing(frame, xs[column] + r, ys[row] + r, r, r, true);
    }
  }
}

// A small die, with pips big enough to read: the tray's and the scoring page's.
void drawSmallDie(uint8_t* frame, int left, int top, int side, int face) {
  drawRoundRectOutline(frame, left, top, side, side, side / 6, 2);
  if (face < 1 || face > fk::kFaces) return;
  const int pip = side / 5;
  const int inset = side / 7;
  const int xs[3] = {left + inset, left + (side - pip) / 2, left + side - inset - pip};
  const int ys[3] = {top + inset, top + (side - pip) / 2, top + side - inset - pip};
  for (int row = 0; row < 3; row++) {
    for (int column = 0; column < 3; column++) {
      if (PIPS[face] & (1u << (8 - (row * 3 + column)))) fillRoundRect(frame, xs[column], ys[row], pip, pip, pip / 2, true);
    }
  }
}

class Farkle final : public Game {
 public:
  const char* name() const override { return "FARKLE"; }
  const uint8_t* icon() const override { return farkleIcon::ICON; }

  void open() override {
    if (!loaded_) {
      loaded_ = true;
      load();
    }
    mode_ = Mode::Menu;
  }

  TapResult onTap(int x, int y) override {
    switch (mode_) {
      case Mode::Menu:
        return tapMenu(x, y);
      case Mode::Confirm:
        return tapConfirm(x, y);
      case Mode::Rules:
        if (ui::isOnBack(x, y)) return show(Mode::Menu);
        if (!ui::isInBox(x, y, MARGIN, BUTTON_TOP, INNER_WIDTH, ui::PILL_HEIGHT)) return TapResult::Nothing;
        if (rulesPage_ == 0) return turnRulesPage(1);
        return show(Mode::Menu);
      case Mode::Result:
        return tapResult(x, y);
      case Mode::Board:
        return tapBoard(x, y);
    }
    return TapResult::Nothing;
  }

  // In HOW TO PLAY, Up and Down turn the two pages, as in Queens. On the board, Down is ROLL: it
  // starts the next turn, or rolls the rest, whenever the ROLL button could.
  TapResult onUpPressed() override { return mode_ == Mode::Rules ? turnRulesPage(0) : TapResult::Nothing; }
  TapResult onDownPressed() override {
    if (mode_ == Mode::Rules) return turnRulesPage(1);
    if (mode_ == Mode::Board) return roll();
    return TapResult::Nothing;
  }

  void draw(uint8_t* frame) override {
    switch (mode_) {
      case Mode::Menu:
        drawMenu(frame);
        return;
      case Mode::Confirm:
        drawConfirm(frame);
        return;
      case Mode::Rules:
        drawRules(frame);
        return;
      case Mode::Result:
        drawResult(frame);
        return;
      case Mode::Board:
        drawBoard(frame);
        return;
    }
  }

  bool saveFailed() const override { return gameFailed_ || recordFailed_; }
  void retrySave() override {
    if (gameFailed_) persistGame();
    if (recordFailed_) persistRecord();
  }

 private:
  bool inProgress() const { return playing_ && fk::phaseOf(state_) != fk::Phase::Over; }

  TapResult show(Mode mode) {
    mode_ = mode;
    rulesPage_ = 0;
    return TapResult::Redraw;
  }

  TapResult turnRulesPage(int page) {
    if (page == rulesPage_) return TapResult::Nothing;
    rulesPage_ = page;
    return TapResult::Redraw;
  }

  // The chip's random numbers, the clock, and a count of rolls, so no two rolls share entropy.
  uint64_t entropy() {
    rolls_++;
    return ((static_cast<uint64_t>(esp_random()) << 32) | esp_random()) ^ micros() ^ (rolls_ * 0x9E3779B97F4A7C15ull);
  }

  // --- Menu ---

  TapResult tapMenu(int x, int y) {
    if (ui::isOnBack(x, y)) return TapResult::Leave;
    if (ui::isInBox(x, y, MARGIN, BUTTON_TOP, INNER_WIDTH, ui::PILL_HEIGHT)) return show(Mode::Rules);
    if (inProgress()) {
      if (ui::isInBox(x, y, MARGIN, UPPER_PILL_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) {
        mode_ = Mode::Board;
        return TapResult::RedrawFull;
      }
      if (ui::isInBox(x, y, MARGIN + HALF_WIDTH + GAP, UPPER_PILL_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) return show(Mode::Confirm);
      return TapResult::Nothing;
    }
    if (ui::isInBox(x, y, MARGIN, UPPER_PILL_TOP, INNER_WIDTH, ui::PILL_HEIGHT)) return startGame();
    return TapResult::Nothing;
  }

  // NEW GAME over an unfinished one asks first: the unfinished game is lost.
  TapResult tapConfirm(int x, int y) {
    if (ui::isOnBack(x, y)) return show(Mode::Menu);
    if (ui::isInBox(x, y, MARGIN, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) return show(Mode::Menu);
    if (ui::isInBox(x, y, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) return startGame();
    return TapResult::Nothing;
  }

  TapResult startGame() {
    fk::newGame(state_);
    playing_ = true;
    mode_ = Mode::Board;
    persistGame();
    return TapResult::RedrawFull;
  }

  void drawMenu(uint8_t* frame) const {
    ui::drawBand(frame, name(), nullptr, true);
    int top = ui::CONTENT_TOP;
    top += drawWrapped(frame, Font::Size20, MARGIN, top, INNER_WIDTH,
                       "TWO PLAYERS, ONE STICKY, PASSED BETWEEN TURNS. FIRST TO 10,000 WINS.", Align::Center) +
           20;
    char text[64];
    if (inProgress()) {
      ui::drawTextLeft(frame, Font::Size14, MARGIN, top, 24, "GAME IN PROGRESS");
      top += 30;
      drawScores(frame, top, -1);
      top += SCORE_HEIGHT + 10;
      const int next = fk::phaseOf(state_) == fk::Phase::Choose ? state_.turn : fk::nextPlayer(state_);
      std::snprintf(text, sizeof(text), "PLAYER %d TO %s", next + 1, fk::phaseOf(state_) == fk::Phase::Choose ? "PLAY ON" : "ROLL");
      drawTextInBox(frame, Font::Size20, MARGIN, top, INNER_WIDTH, 30, text);
      top += 46;
    }
    // The record, both players' and the best turn.
    ui::drawTextLeft(frame, Font::Size14, MARGIN, top, 24, "RECORD");
    top += 28;
    drawRecord(frame, top, false);

    if (inProgress()) {
      ui::drawPill(frame, MARGIN, UPPER_PILL_TOP, HALF_WIDTH, "RESUME", true);
      ui::drawPill(frame, MARGIN + HALF_WIDTH + GAP, UPPER_PILL_TOP, HALF_WIDTH, "NEW GAME", false);
    } else {
      ui::drawPill(frame, MARGIN, UPPER_PILL_TOP, INNER_WIDTH, "NEW GAME", true);
    }
    ui::drawPill(frame, MARGIN, BUTTON_TOP, INNER_WIDTH, "HOW TO PLAY", false);
  }

  // Games played, each player's wins, any draws, and the best turn and win: three short lines.
  void drawRecord(uint8_t* frame, int top, bool centred) const {
    char lines[3][64];
    char a[16];
    char b[16];
    std::snprintf(lines[0], sizeof(lines[0]), record_.draws > 0 ? "GAMES PLAYED %u, %u DRAWN" : "GAMES PLAYED %u",
                  record_.games, record_.draws);
    std::snprintf(lines[1], sizeof(lines[1]), "PLAYER 1 WON %u   PLAYER 2 WON %u", record_.wins[0], record_.wins[1]);
    formatPoints(record_.bestTurn, a, sizeof(a));
    formatPoints(record_.bestWin, b, sizeof(b));
    std::snprintf(lines[2], sizeof(lines[2]), "BEST TURN %s   BEST WIN %s", a, b);
    for (int k = 0; k < 3; k++, top += 26) {
      if (centred) {
        drawTextInBox(frame, Font::Size14, MARGIN, top, INNER_WIDTH, 24, lines[k]);
      } else {
        ui::drawTextLeft(frame, Font::Size14, MARGIN, top, 24, lines[k]);
      }
    }
  }

  void drawConfirm(uint8_t* frame) const {
    ui::drawBand(frame, "NEW GAME?", nullptr, true);
    const char* text = "THE GAME IN PROGRESS WILL BE LOST, AND WON'T COUNT AS A GAME PLAYED.";
    drawWrapped(frame, Font::Size20, MARGIN, ui::CONTENT_TOP + 24, INNER_WIDTH, text, Align::Center);
    ui::drawPill(frame, MARGIN, BUTTON_TOP, HALF_WIDTH, "KEEP IT", false);
    ui::drawPill(frame, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, "NEW GAME", true);
  }

  // Two pages: the rules in big type, then every way to score as dice and points.
  void drawRules(uint8_t* frame) const {
    if (rulesPage_ == 0) {
      ui::drawBand(frame, "HOW TO PLAY", "1/2", true, Font::Size20);
      int top = ui::CONTENT_TOP + 8;
      for (const char* line : RULE_LINES) top += drawWrapped(frame, Font::Size20, MARGIN, top, INNER_WIDTH, line) + 26;
      ui::drawPill(frame, MARGIN, BUTTON_TOP, INNER_WIDTH, "SCORING", true);
      return;
    }
    ui::drawBand(frame, "SCORING", "2/2", true, Font::Size20);
    constexpr int labelLeft = MARGIN + fk::kDice * (RULE_DIE + RULE_DIE_GAP) + 4;
    constexpr int labelWidth = MARGIN + INNER_WIDTH - labelLeft;
    // One cut for every label: the widest decides it.
    Font font = Font::Size20;
    for (const ScoreRow& row : SCORE_ROWS) {
      if (textWidth(Font::Size20, row.label) > labelWidth) font = Font::Size14;
    }
    int top = ui::CONTENT_TOP;
    for (const ScoreRow& row : SCORE_ROWS) {
      int left = MARGIN;
      for (int k = 0; k < row.n; k++, left += RULE_DIE + RULE_DIE_GAP) {
        drawSmallDie(frame, left, top + (SCORE_ROW_HEIGHT - RULE_DIE) / 2, RULE_DIE, row.faces[k]);
      }
      ui::drawTextLeft(frame, font, labelLeft, top, SCORE_ROW_HEIGHT, row.label);
      top += SCORE_ROW_HEIGHT;
    }
    ui::drawPill(frame, MARGIN, BUTTON_TOP, INNER_WIDTH, "DONE", true);
  }

  // --- Board ---

  TapResult tapBoard(int x, int y) {
    if (ui::isOnBack(x, y)) return show(Mode::Menu);
    const fk::Phase phase = fk::phaseOf(state_);
    if (fk::turnCanStart(state_)) {
      if (!ui::isInBox(x, y, MARGIN, BUTTON_TOP, INNER_WIDTH, ui::PILL_HEIGHT)) return TapResult::Nothing;
      return roll();
    }
    if (phase != fk::Phase::Choose) return TapResult::Nothing;
    if (ui::isInBox(x, y, MARGIN, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) return roll();
    if (ui::isInBox(x, y, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) {
      lastBanked_ = fk::canBank(state_);
      return apply(fk::bank(state_));
    }
    const int die = dieAt(x, y);
    if (die >= 0) return apply(fk::toggleDie(state_, die));
    return TapResult::Nothing;
  }

  // ROLL, from the button or the Down key: the next player's first roll, or the rest of the dice.
  // Nothing while ROLL is greyed.
  TapResult roll() {
    if (fk::turnCanStart(state_)) {
      lastBanked_ = false;
      return apply(fk::startTurn(state_, entropy()));
    }
    if (!fk::canRoll(state_)) return TapResult::Nothing;
    lastBanked_ = false;
    return apply(fk::rollAgain(state_, entropy()));
  }

  // Every change is saved at once. A turn that ends is the payoff, with the full refresh, and a
  // finished game goes on the record and leaves no save behind.
  TapResult apply(fk::Change change) {
    switch (change) {
      case fk::Change::None:
        return TapResult::Nothing;
      case fk::Change::View:
        return TapResult::Redraw;
      case fk::Change::Move:
        persistGame();
        return TapResult::Redraw;
      case fk::Change::Turn:
        if (fk::phaseOf(state_) == fk::Phase::Banked && fk::addTurn(record_, state_.lastTurn)) persistRecord();
        persistGame();
        return TapResult::RedrawFull;
      case fk::Change::Over:
        if (lastBanked_) fk::addTurn(record_, state_.lastTurn);
        fk::addGame(record_, state_);
        persistRecord();
        eraseGame();
        mode_ = Mode::Result;
        return TapResult::RedrawFull;
    }
    return TapResult::Nothing;
  }

  // Both players' scores side by side; `framed` is the one whose turn it is, or -1 for neither.
  void drawScores(uint8_t* frame, int top, int framed) const {
    for (int p = 0; p < fk::kPlayers; p++) {
      const int left = MARGIN + p * (HALF_WIDTH + GAP);
      drawRectOutline(frame, left, top, HALF_WIDTH, SCORE_HEIGHT, p == framed ? ui::FRAME : 2);
      char label[16];
      std::snprintf(label, sizeof(label), "PLAYER %d", p + 1);
      drawTextInBox(frame, Font::Size14, left, top + 4, HALF_WIDTH, 24, label);
      char points[16];
      if (state_.onBoard[p]) {
        formatPoints(state_.score[p], points, sizeof(points));
        drawTextInBox(frame, Font::Size30, left, top + 30, HALF_WIDTH, SCORE_HEIGHT - 36, points);
      } else {
        drawTextInBox(frame, Font::Size14, left, top + 30, HALF_WIDTH, SCORE_HEIGHT - 36, "NOT ON BOARD");
      }
    }
  }

  void drawBoard(uint8_t* frame) const {
    ui::drawBand(frame, name(), nullptr, true);
    const fk::Phase phase = fk::phaseOf(state_);
    const bool choosing = phase == fk::Phase::Choose;
    drawScores(frame, SCORE_TOP, choosing ? state_.turn : -1);

    // Outlined while a turn goes on, and solid when it ends: a fill that appears once, with the
    // full refresh, is the payoff.
    char text[64];
    char a[16];
    char b[16];
    const bool solid = phase == fk::Phase::Farkled || phase == fk::Phase::Banked;
    switch (phase) {
      case fk::Phase::Start:
        std::snprintf(text, sizeof(text), "PLAYER 1 ROLLS FIRST");
        break;
      case fk::Phase::Choose:
        formatPoints(state_.turnPoints, a, sizeof(a));
        if (fk::anySelected(state_) && fk::selectionPoints(state_) > 0) {
          formatPoints(fk::selectionPoints(state_), b, sizeof(b));
          std::snprintf(text, sizeof(text), "PLAYER %d   THIS TURN %s + %s", state_.turn + 1, a, b);
        } else {
          std::snprintf(text, sizeof(text), "PLAYER %d   THIS TURN %s", state_.turn + 1, a);
        }
        break;
      case fk::Phase::Farkled:
        formatPoints(state_.lastTurn, a, sizeof(a));
        std::snprintf(text, sizeof(text), state_.lastTurn > 0 ? "FARKLE! PLAYER %d LOSES %s" : "FARKLE! PLAYER %d SCORES 0",
                      state_.turn + 1, a);
        break;
      case fk::Phase::Banked:
        formatPoints(state_.lastTurn, a, sizeof(a));
        std::snprintf(text, sizeof(text), "PLAYER %d BANKS %s", state_.turn + 1, a);
        break;
      case fk::Phase::Over:
        std::snprintf(text, sizeof(text), "GAME OVER");
        break;
    }
    if (solid) {
      fillRect(frame, MARGIN, STATUS_TOP, INNER_WIDTH, STATUS_HEIGHT, true);
    } else {
      drawRectOutline(frame, MARGIN, STATUS_TOP, INNER_WIDTH, STATUS_HEIGHT, 2);
    }
    const Font font = textWidth(Font::Size20, text) <= INNER_WIDTH - 16 ? Font::Size20 : Font::Size14;
    drawTextInBox(frame, font, MARGIN, STATUS_TOP, INNER_WIDTH, STATUS_HEIGHT, text, !solid);

    drawDice(frame);
    drawTray(frame);

    const char* message = messageText(text, sizeof(text));
    const Font messageFont = textWidth(Font::Size20, message) <= INNER_WIDTH ? Font::Size20 : Font::Size14;
    drawTextInBox(frame, messageFont, MARGIN, MESSAGE_TOP, INNER_WIDTH, MESSAGE_HEIGHT, message);

    if (fk::turnCanStart(state_)) {
      std::snprintf(text, sizeof(text), "PLAYER %d: ROLL", fk::nextPlayer(state_) + 1);
      ui::drawPill(frame, MARGIN, BUTTON_TOP, INNER_WIDTH, text, true);
      return;
    }
    const bool canRoll = fk::canRoll(state_);
    const bool canBank = fk::canBank(state_);
    if (canRoll) {
      ui::drawPill(frame, MARGIN, BUTTON_TOP, HALF_WIDTH, "ROLL", true);
    } else {
      ui::drawDimmedPill(frame, MARGIN, BUTTON_TOP, HALF_WIDTH, "ROLL");
    }
    if (canBank) {
      ui::drawPill(frame, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, "BANK", true);
    } else {
      ui::drawDimmedPill(frame, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, "BANK");
    }
  }

  // The dice on the table. One set aside earlier this turn leaves a hairline outline in its place,
  // one that can't score is greyed, and a chosen one is framed.
  void drawDice(uint8_t* frame) const {
    const fk::Phase phase = fk::phaseOf(state_);
    if (phase == fk::Phase::Start) {
      for (int i = 0; i < fk::kDice; i++) drawRoundRectOutline(frame, dieLeft(i), dieTop(i), DIE, DIE, DIE_RADIUS, ui::HAIRLINE);
      return;
    }
    const bool choosing = phase == fk::Phase::Choose;
    for (int i = 0; i < fk::kDice; i++) {
      const int left = dieLeft(i), top = dieTop(i);
      if (state_.dice[i] == 0) {
        drawRoundRectOutline(frame, left, top, DIE, DIE, DIE_RADIUS, ui::HAIRLINE);
        continue;
      }
      drawRoundRectOutline(frame, left, top, DIE, DIE, DIE_RADIUS, ui::RULE);
      if (!choosing || !fk::canChoose(state_, i)) dither(frame, left + 6, top + 6, DIE - 12, DIE - 12);
      drawPips(frame, left, top, DIE, state_.dice[i]);
      if (choosing && (state_.selected & (1 << i))) {
        drawRoundRectOutline(frame, left - CHOSEN_OUTSET, top - CHOSEN_OUTSET, DIE + 2 * CHOSEN_OUTSET,
                             DIE + 2 * CHOSEN_OUTSET, DIE_RADIUS + CHOSEN_OUTSET, ui::FRAME);
      }
    }
  }

  // The dice set aside this turn, small, in the order they were kept: the turn so far.
  void drawTray(uint8_t* frame) const {
    if (state_.keptCount == 0) return;
    ui::drawTextLeft(frame, Font::Size14, MARGIN, TRAY_TOP, SMALL, "KEPT");
    int left = MARGIN + 60;
    for (int k = 0; k < state_.keptCount; k++, left += SMALL + SMALL_GAP) {
      drawSmallDie(frame, left, TRAY_TOP, SMALL, state_.kept[k]);
    }
  }

  const char* messageText(char* buffer, size_t size) const {
    char a[16];
    switch (fk::phaseOf(state_)) {
      case fk::Phase::Start:
        return "TAP ROLL TO START.";
      case fk::Phase::Farkled:
      case fk::Phase::Banked: {
        const int next = fk::nextPlayer(state_);
        if (fk::lastTurnFor(state_, next)) {
          formatPoints(state_.score[state_.finalTurnBy], a, sizeof(a));
          std::snprintf(buffer, size, "PLAYER %d'S LAST TURN: BEAT %s.", next + 1, a);
        } else {
          std::snprintf(buffer, size, "PASS THE STICKY TO PLAYER %d.", next + 1);
        }
        return buffer;
      }
      case fk::Phase::Over:
        return "";
      case fk::Phase::Choose:
        break;
    }
    const int points = fk::selectionPoints(state_);
    if (fk::anySelected(state_) && points == 0) return "THOSE DICE DON'T ALL SCORE.";
    if (fk::selectionClearsTable(state_)) return "HOT DICE! ROLL ALL SIX AGAIN.";
    if (!fk::anySelected(state_)) {
      if (state_.hotDice) return "HOT DICE! ALL SIX ROLLED AGAIN.";
      if (fk::lastTurnFor(state_, state_.turn)) {
        formatPoints(state_.score[state_.finalTurnBy], a, sizeof(a));
        std::snprintf(buffer, size, "LAST TURN: BEAT %s.", a);
        return buffer;
      }
      return "TAP THE DICE TO SET ASIDE.";
    }
    if (!fk::canBank(state_)) return "BANK 500 OR MORE TO GET ON THE BOARD.";
    formatPoints(fk::turnTotal(state_), a, sizeof(a));
    std::snprintf(buffer, size, "ROLL THE REST, OR BANK %s.", a);
    return buffer;
  }

  // --- Result ---

  TapResult tapResult(int x, int y) {
    if (ui::isOnBack(x, y)) return show(Mode::Menu);
    if (ui::isInBox(x, y, MARGIN, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) return show(Mode::Menu);
    if (ui::isInBox(x, y, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) return startGame();
    return TapResult::Nothing;
  }

  void drawResult(uint8_t* frame) const {
    ui::drawBand(frame, name(), nullptr, true);
    char text[64];
    if (state_.winner == fk::kDraw) {
      std::snprintf(text, sizeof(text), "A DRAW!");
    } else {
      std::snprintf(text, sizeof(text), "PLAYER %d WINS!", state_.winner + 1);
    }
    fillRect(frame, MARGIN, STATUS_TOP - SCORE_HEIGHT - 10, INNER_WIDTH, STATUS_HEIGHT + 20, true);
    drawTextInBox(frame, Font::Size30, MARGIN, STATUS_TOP - SCORE_HEIGHT - 10, INNER_WIDTH, STATUS_HEIGHT + 20, text, false);
    drawScores(frame, STATUS_TOP + 6, state_.winner == fk::kDraw ? -1 : state_.winner);

    int top = STATUS_TOP + SCORE_HEIGHT + 30;
    char a[16];
    const int last = state_.turn;
    // How the last turn ended, since the board isn't shown again.
    formatPoints(state_.lastTurn, a, sizeof(a));
    if (lastBanked_) {
      std::snprintf(text, sizeof(text), "PLAYER %d BANKED %s ON THE LAST TURN.", last + 1, a);
    } else {
      std::snprintf(text, sizeof(text), "PLAYER %d FARKLED ON THE LAST TURN.", last + 1);
    }
    top += drawWrapped(frame, Font::Size20, MARGIN, top, INNER_WIDTH, text, Align::Center) + 24;
    drawRecord(frame, top, true);

    ui::drawPill(frame, MARGIN, BUTTON_TOP, HALF_WIDTH, "DONE", false);
    ui::drawPill(frame, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, "PLAY AGAIN", true);
  }

  // --- Saving ---

  void load() {
    if (!storage::ready()) return;
    uint8_t data[fk::GAME_BYTES];
    uint8_t version = 0;
    size_t size = 0;
    if (storage::load(GAME_FILE, version, data, sizeof(data), size)) {
      if (fk::unpackGame(version, data, size, state_) && fk::phaseOf(state_) != fk::Phase::Over) {
        playing_ = true;
      } else {
        Serial.println("Ignoring saved Farkle game");
      }
    }
    uint8_t rec[fk::RECORD_BYTES];
    if (storage::load(RECORD_FILE, version, rec, sizeof(rec), size) && !fk::unpackRecord(version, rec, size, record_)) {
      Serial.println("Ignoring Farkle's record");
    }
  }

  void persistGame() {
    if (!storage::ready()) {
      gameFailed_ = false;
      return;
    }
    uint8_t data[fk::GAME_BYTES];
    const size_t size = fk::packGame(state_, data);
    gameFailed_ = !storage::save(GAME_FILE, fk::GAME_VERSION, data, size);
  }

  // A finished game leaves no save, so it isn't offered to resume.
  void eraseGame() {
    playing_ = false;
    if (!storage::ready()) {
      gameFailed_ = false;
      return;
    }
    gameFailed_ = !storage::erase(GAME_FILE);
  }

  void persistRecord() {
    if (!storage::ready()) {
      recordFailed_ = false;
      return;
    }
    uint8_t data[fk::RECORD_BYTES];
    const size_t size = fk::packRecord(record_, data);
    recordFailed_ = !storage::save(RECORD_FILE, fk::RECORD_VERSION, data, size);
  }

  fk::State state_{};
  fk::Record record_;
  uint64_t rolls_ = 0;
  int rulesPage_ = 0;  // HOW TO PLAY's page, 0 or 1
  bool lastBanked_ = false;  // the turn that just ended was banked, not lost to a Farkle
  Mode mode_ = Mode::Menu;
  bool playing_ = false;
  bool loaded_ = false;
  bool gameFailed_ = false;
  bool recordFailed_ = false;
};

}  // namespace

Game& farkleGame() {
  static Farkle game;
  return game;
}
