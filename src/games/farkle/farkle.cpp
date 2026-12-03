#include "farkle.h"

#include <Arduino.h>
#include <esp_random.h>

#include <cstdio>

#include "core/graphics.h"
#include "core/link/match.h"
#include "core/link/name.h"
#include "core/link/play.h"
#include "core/storage.h"
#include "core/text.h"
#include "farkle_flow.h"
#include "farkle_icon.h"
#include "farkle_link.h"
#include "farkle_rules.h"
#include "farkle_save.h"
#include "ui/link/link_screens.h"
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
constexpr int NEARBY_PILL_TOP = UPPER_PILL_TOP - GAP - ui::PILL_HEIGHT;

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

class Farkle final : public Game, public linkplay::MatchHost {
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
    if (match_.ownsScreen()) return tapMatchScreen(x, y);
    if (match_.active() && ui::isOnBack(x, y)) {
      match_.leave();  // tells them, and onLinkEnded() goes back to the menu
      return TapResult::RedrawFull;
    }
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

  // Nearby, the link's clocks and the other player's turns.
  bool update() override { return match_.active() && match_.update(millis()); }

  // Looking for a player, or a match going on.
  bool busy() const override { return match_.keepAwake(); }

  void draw(uint8_t* frame) override {
    if (match_.ownsScreen()) {
      linkui::draw(frame, match_, name(), resultHeadline());
      return;
    }
    drawScreen(frame);
    // So the finished game is held on screen from when it was drawn.
    if (match_.active()) match_.notePainted(millis());
  }

  bool saveFailed() const override { return gameFailed_ || recordFailed_; }
  void retrySave() override {
    if (gameFailed_) persistGame();
    if (recordFailed_) persistRecord();
  }

  // --- linkplay::MatchHost ---

  // Both devices start the same empty game, and seat 0 rolls first. Each side rolls only its own
  // turns, so nothing is dealt.
  void onMatchStart(bool goesFirst) override {
    seat_ = fk::nextSeat(net_, seat_, goesFirst);
    fk::newGame(net_);
    netBanked_ = false;
    mode_ = Mode::Board;
  }

  // Kept only if it's our game with one whole turn of theirs added, so a damaged or foreign packet
  // can't put an impossible game on screen.
  bool takeOpponentState() override {
    // Anything that arrives after the end opens the next match, and can come before the note
    // that starts it. It's left with the link until onMatchStart().
    if (fk::phaseOf(net_) == fk::Phase::Over) return false;
    fk::State incoming{};
    if (!play_.takeOpponent(incoming)) return false;
    if (!fk::isNextTurn(net_, incoming, 1 - seat_)) {
      Serial.println("Farkle: a state from the other device didn't check out, so it's ignored");
      return false;
    }
    netBanked_ = fk::turnBanked(net_, incoming);
    net_ = incoming;
    return true;
  }

  bool matchGameOver() const override { return fk::phaseOf(net_) == fk::Phase::Over; }

  // The result, as a solo game ends. A match leaves the record as it is.
  void onMatchEnded() override { mode_ = Mode::Result; }

  void onLinkEnded() override { mode_ = Mode::Menu; }

 private:
  void drawScreen(uint8_t* frame) {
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

  bool inProgress() const { return playing_ && fk::phaseOf(state_) != fk::Phase::Over; }

  // The game on screen: the match while one is on, the game on this Sticky otherwise.
  bool nearby() const { return match_.active(); }
  const fk::State& shown() const { return nearby() ? net_ : state_; }

  // Whether this Sticky may play: always passed between turns, and nearby only on your turn,
  // once the link agrees their last turn has arrived.
  bool mayPlay() const {
    if (!nearby()) return true;
    return fk::actor(net_) == seat_ && match_.yourTurn();
  }

  // How a player is named: PLAYER 1 and 2 on one Sticky, YOU and THEM nearby.
  const char* label(int player, char* buffer, size_t size) const {
    if (nearby()) return player == seat_ ? "YOU" : "THEM";
    std::snprintf(buffer, size, "PLAYER %d", player + 1);
    return buffer;
  }

  // The same, as the subject of a sentence: PLAYER 1, YOU or THEY.
  const char* subject(int player, char* buffer, size_t size) const {
    if (nearby()) return player == seat_ ? "YOU" : "THEY";
    return label(player, buffer, size);
  }

  // A verb for the subject: "BANKS" for a player, "BANK" for YOU and THEY.
  const char* verb(const char* singular, const char* plural) const { return nearby() ? plural : singular; }

  const char* resultHeadline() const {
    if (fk::phaseOf(net_) != fk::Phase::Over) return nullptr;
    if (net_.winner == fk::kDraw) return "A DRAW";
    return net_.winner == seat_ ? "YOU WIN" : "THEY WIN";
  }

  TapResult tapMatchScreen(int x, int y) {
    switch (linkui::tapAt(match_, x, y)) {
      case linkui::Tap::PlayAgain:
        match_.proposeRematch();
        return TapResult::Redraw;
      case linkui::Tap::Leave:
        match_.leave();
        return TapResult::RedrawFull;
      case linkui::Tap::Nothing:
        return TapResult::Nothing;
    }
    return TapResult::Nothing;
  }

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
    if (ui::isInBox(x, y, MARGIN, NEARBY_PILL_TOP, INNER_WIDTH, ui::PILL_HEIGHT)) return startNearby();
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

  // The game on this Sticky stays saved as it is, and is offered again when the match ends.
  TapResult startNearby() {
    fk::newGame(net_);
    seat_ = 0;
    if (!match_.enter(linkplay::GameId::Farkle, linkplay::deviceName())) {
      notice_ = "THE RADIO WOULDN'T START. TRY AGAIN.";
      return TapResult::Redraw;
    }
    notice_ = nullptr;
    return TapResult::Redraw;
  }

  TapResult startGame() {
    notice_ = nullptr;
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
                       "TWO PLAYERS ON ONE STICKY, OR ON TWO NEARBY. FIRST TO 10,000 WINS.", Align::Center) +
           20;
    char text[64];
    if (inProgress()) {
      ui::drawTextLeft(frame, Font::Size14, MARGIN, top, 24, "GAME IN PROGRESS");
      top += 30;
      drawScores(frame, state_, top, -1);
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
    if (notice_ != nullptr) {
      drawWrapped(frame, Font::Size14, MARGIN, NEARBY_PILL_TOP - GAP - 48, INNER_WIDTH, notice_, Align::Center);
    }

    ui::drawPill(frame, MARGIN, NEARBY_PILL_TOP, INNER_WIDTH, "PLAY NEARBY", false);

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
    const fk::State& s = shown();
    if (fk::turnCanStart(s)) {
      if (!ui::isInBox(x, y, MARGIN, BUTTON_TOP, INNER_WIDTH, ui::PILL_HEIGHT)) return TapResult::Nothing;
      return roll();
    }
    if (fk::phaseOf(s) != fk::Phase::Choose || !mayPlay()) return TapResult::Nothing;
    if (ui::isInBox(x, y, MARGIN, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) return roll();
    if (ui::isInBox(x, y, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT)) {
      const bool banking = fk::canBank(s);
      return act(banking, [](fk::State& state, uint64_t) { return fk::bank(state); });
    }
    const int die = dieAt(x, y);
    if (die >= 0) return act(false, [die](fk::State& state, uint64_t) { return fk::toggleDie(state, die); });
    return TapResult::Nothing;
  }

  // ROLL, from the button or the Down key: the next player's first roll, or the rest of the dice.
  // Nothing while ROLL is greyed, or nearby on their turn.
  TapResult roll() {
    const fk::State& s = shown();
    if (!mayPlay()) return TapResult::Nothing;
    if (fk::turnCanStart(s)) return act(false, [](fk::State& state, uint64_t e) { return fk::startTurn(state, e); });
    if (!fk::canRoll(s)) return TapResult::Nothing;
    return act(false, [](fk::State& state, uint64_t e) { return fk::rollAgain(state, e); });
  }

  // One action on the game shown. `banking` says whether it banks, for the line on the result.
  template <typename Action>
  TapResult act(bool banking, Action action) {
    if (!nearby()) {
      lastBanked_ = banking;
      return apply(action(state_, entropy()));
    }
    // Nearby, the turn's rolls and choices stay on this Sticky, and the whole game goes to the
    // other one when the turn ends. If the link refuses it, nothing happened.
    const fk::State before = net_;
    const fk::Change change = action(net_, entropy());
    switch (change) {
      case fk::Change::None:
        return TapResult::Nothing;
      case fk::Change::View:
      case fk::Change::Move:
        return TapResult::Redraw;
      case fk::Change::Turn:
      case fk::Change::Over:
        if (!play_.play(net_)) {
          net_ = before;
          return TapResult::Nothing;
        }
        netBanked_ = banking;
        // The game's end moves to the result once the link has seen it, as on the other Sticky.
        return TapResult::RedrawFull;
    }
    return TapResult::Nothing;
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
  void drawScores(uint8_t* frame, const fk::State& s, int top, int framed) const {
    for (int p = 0; p < fk::kPlayers; p++) {
      const int left = MARGIN + p * (HALF_WIDTH + GAP);
      drawRectOutline(frame, left, top, HALF_WIDTH, SCORE_HEIGHT, p == framed ? ui::FRAME : 2);
      char buffer[16];
      drawTextInBox(frame, Font::Size14, left, top + 4, HALF_WIDTH, 24, label(p, buffer, sizeof(buffer)));
      char points[16];
      if (s.onBoard[p]) {
        formatPoints(s.score[p], points, sizeof(points));
        drawTextInBox(frame, Font::Size30, left, top + 30, HALF_WIDTH, SCORE_HEIGHT - 36, points);
      } else {
        drawTextInBox(frame, Font::Size14, left, top + 30, HALF_WIDTH, SCORE_HEIGHT - 36, "NOT ON BOARD");
      }
    }
  }

  void drawBoard(uint8_t* frame) const {
    ui::drawBand(frame, name(), nullptr, true);
    const fk::State& s = shown();
    const fk::Phase phase = fk::phaseOf(s);
    const bool choosing = phase == fk::Phase::Choose;
    drawScores(frame, s, SCORE_TOP, choosing ? s.turn : -1);

    // Outlined while a turn goes on, and solid when it ends: a fill that appears once, with the
    // full refresh, is the payoff.
    char text[64];
    char a[16];
    char b[16];
    char who[16];
    const bool solid = phase == fk::Phase::Farkled || phase == fk::Phase::Banked;
    switch (phase) {
      case fk::Phase::Start:
        std::snprintf(text, sizeof(text), "%s %s FIRST", subject(s.turn, who, sizeof(who)), verb("ROLLS", "ROLL"));
        break;
      case fk::Phase::Choose:
        formatPoints(s.turnPoints, a, sizeof(a));
        if (fk::anySelected(s) && fk::selectionPoints(s) > 0) {
          formatPoints(fk::selectionPoints(s), b, sizeof(b));
          std::snprintf(text, sizeof(text), "%s   THIS TURN %s + %s", label(s.turn, who, sizeof(who)), a, b);
        } else {
          std::snprintf(text, sizeof(text), "%s   THIS TURN %s", label(s.turn, who, sizeof(who)), a);
        }
        break;
      case fk::Phase::Farkled:
        formatPoints(s.lastTurn, a, sizeof(a));
        if (s.lastTurn > 0) {
          std::snprintf(text, sizeof(text), "FARKLE! %s %s %s", subject(s.turn, who, sizeof(who)), verb("LOSES", "LOSE"), a);
        } else {
          std::snprintf(text, sizeof(text), "FARKLE! %s %s 0", subject(s.turn, who, sizeof(who)), verb("SCORES", "SCORE"));
        }
        break;
      case fk::Phase::Banked:
        formatPoints(s.lastTurn, a, sizeof(a));
        std::snprintf(text, sizeof(text), "%s %s %s", subject(s.turn, who, sizeof(who)), verb("BANKS", "BANK"), a);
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

    drawDice(frame, s);
    drawTray(frame, s);

    const char* message = messageText(s, text, sizeof(text));
    const Font messageFont = textWidth(Font::Size20, message) <= INNER_WIDTH ? Font::Size20 : Font::Size14;
    drawTextInBox(frame, messageFont, MARGIN, MESSAGE_TOP, INNER_WIDTH, MESSAGE_HEIGHT, message);

    if (phase == fk::Phase::Over) return;  // nearby, held a moment before the result
    if (fk::turnCanStart(s)) {
      if (!nearby()) {
        std::snprintf(text, sizeof(text), "PLAYER %d: ROLL", fk::nextPlayer(s) + 1);
        ui::drawPill(frame, MARGIN, BUTTON_TOP, INNER_WIDTH, text, true);
      } else if (mayPlay()) {
        ui::drawPill(frame, MARGIN, BUTTON_TOP, INNER_WIDTH, "ROLL", true);
      } else {
        ui::drawDimmedPill(frame, MARGIN, BUTTON_TOP, INNER_WIDTH, "THEIR TURN");
      }
      return;
    }
    const bool canRoll = fk::canRoll(s);
    const bool canBank = fk::canBank(s);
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
  void drawDice(uint8_t* frame, const fk::State& s) const {
    const fk::Phase phase = fk::phaseOf(s);
    if (phase == fk::Phase::Start) {
      for (int i = 0; i < fk::kDice; i++) drawRoundRectOutline(frame, dieLeft(i), dieTop(i), DIE, DIE, DIE_RADIUS, ui::HAIRLINE);
      return;
    }
    const bool choosing = phase == fk::Phase::Choose;
    for (int i = 0; i < fk::kDice; i++) {
      const int left = dieLeft(i), top = dieTop(i);
      if (s.dice[i] == 0) {
        drawRoundRectOutline(frame, left, top, DIE, DIE, DIE_RADIUS, ui::HAIRLINE);
        continue;
      }
      drawRoundRectOutline(frame, left, top, DIE, DIE, DIE_RADIUS, ui::RULE);
      if (!choosing || !fk::canChoose(s, i)) dither(frame, left + 6, top + 6, DIE - 12, DIE - 12);
      drawPips(frame, left, top, DIE, s.dice[i]);
      if (choosing && (s.selected & (1 << i))) {
        drawRoundRectOutline(frame, left - CHOSEN_OUTSET, top - CHOSEN_OUTSET, DIE + 2 * CHOSEN_OUTSET,
                             DIE + 2 * CHOSEN_OUTSET, DIE_RADIUS + CHOSEN_OUTSET, ui::FRAME);
      }
    }
  }

  // The dice set aside this turn, small, in the order they were kept: the turn so far.
  void drawTray(uint8_t* frame, const fk::State& s) const {
    if (s.keptCount == 0) return;
    ui::drawTextLeft(frame, Font::Size14, MARGIN, TRAY_TOP, SMALL, "KEPT");
    int left = MARGIN + 60;
    for (int k = 0; k < s.keptCount; k++, left += SMALL + SMALL_GAP) {
      drawSmallDie(frame, left, TRAY_TOP, SMALL, s.kept[k]);
    }
  }

  const char* messageText(const fk::State& s, char* buffer, size_t size) const {
    char a[16];
    switch (fk::phaseOf(s)) {
      case fk::Phase::Start:
        return mayPlay() ? "TAP ROLL TO START." : "WAITING FOR THEM TO PLAY.";
      case fk::Phase::Farkled:
      case fk::Phase::Banked: {
        const int next = fk::nextPlayer(s);
        const bool last = fk::lastTurnFor(s, next);
        if (last) formatPoints(s.score[s.finalTurnBy], a, sizeof(a));
        if (nearby() && next == seat_) {
          if (last) {
            std::snprintf(buffer, size, "YOUR LAST TURN: BEAT %s.", a);
          } else {
            std::snprintf(buffer, size, "YOUR TURN: TAP ROLL.");
          }
        } else if (nearby()) {
          if (last) {
            std::snprintf(buffer, size, "THEIR LAST TURN: THEY MUST BEAT %s.", a);
          } else {
            std::snprintf(buffer, size, "WAITING FOR THEM TO PLAY.");
          }
        } else if (last) {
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
    const int points = fk::selectionPoints(s);
    if (fk::anySelected(s) && points == 0) return "THOSE DICE DON'T ALL SCORE.";
    if (fk::selectionClearsTable(s)) return "HOT DICE! ROLL ALL SIX AGAIN.";
    if (!fk::anySelected(s)) {
      if (s.hotDice) return "HOT DICE! ALL SIX ROLLED AGAIN.";
      if (fk::lastTurnFor(s, s.turn)) {
        formatPoints(s.score[s.finalTurnBy], a, sizeof(a));
        std::snprintf(buffer, size, "LAST TURN: BEAT %s.", a);
        return buffer;
      }
      return "TAP THE DICE TO SET ASIDE.";
    }
    if (!fk::canBank(s)) return "BANK 500 OR MORE TO GET ON THE BOARD.";
    formatPoints(fk::turnTotal(s), a, sizeof(a));
    std::snprintf(buffer, size, "ROLL THE REST, OR BANK %s.", a);
    return buffer;
  }

  // --- Result ---

  // Nearby, PLAY AGAIN asks the other player, and DONE leaves the match.
  TapResult tapResult(int x, int y) {
    const bool done = ui::isOnBack(x, y) || ui::isInBox(x, y, MARGIN, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT);
    const bool again = ui::isInBox(x, y, MARGIN + HALF_WIDTH + GAP, BUTTON_TOP, HALF_WIDTH, ui::PILL_HEIGHT);
    if (nearby()) {
      if (done) {
        match_.leave();
        return TapResult::RedrawFull;
      }
      if (again) {
        match_.proposeRematch();
        return TapResult::Redraw;
      }
      return TapResult::Nothing;
    }
    if (done) return show(Mode::Menu);
    if (again) return startGame();
    return TapResult::Nothing;
  }

  void drawResult(uint8_t* frame) const {
    ui::drawBand(frame, name(), nullptr, true);
    const fk::State& s = shown();
    char text[64];
    char who[16];
    if (s.winner == fk::kDraw) {
      std::snprintf(text, sizeof(text), "A DRAW!");
    } else {
      std::snprintf(text, sizeof(text), "%s %s!", subject(s.winner, who, sizeof(who)), verb("WINS", "WIN"));
    }
    fillRect(frame, MARGIN, STATUS_TOP - SCORE_HEIGHT - 10, INNER_WIDTH, STATUS_HEIGHT + 20, true);
    drawTextInBox(frame, Font::Size30, MARGIN, STATUS_TOP - SCORE_HEIGHT - 10, INNER_WIDTH, STATUS_HEIGHT + 20, text, false);
    drawScores(frame, s, STATUS_TOP + 6, s.winner == fk::kDraw ? -1 : s.winner);

    int top = STATUS_TOP + SCORE_HEIGHT + 30;
    char a[16];
    // How the last turn ended, since the board isn't shown again.
    formatPoints(s.lastTurn, a, sizeof(a));
    if (nearby() ? netBanked_ : lastBanked_) {
      std::snprintf(text, sizeof(text), "%s BANKED %s ON THE LAST TURN.", subject(s.turn, who, sizeof(who)), a);
    } else {
      std::snprintf(text, sizeof(text), "%s FARKLED ON THE LAST TURN.", subject(s.turn, who, sizeof(who)));
    }
    top += drawWrapped(frame, Font::Size20, MARGIN, top, INNER_WIDTH, text, Align::Center) + 24;
    // A match between two Stickies doesn't go on this one's record.
    if (!nearby()) drawRecord(frame, top, true);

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
  // Nearby: the match, apart from the game saved on this Sticky, and this device's seat in it.
  // A match isn't saved. The Play is declared before the Match, so it outlives it.
  fk::State net_{};
  int seat_ = 0;
  bool netBanked_ = false;  // the match's last turn was banked, not lost to a Farkle
  const char* notice_ = nullptr;  // on the menu: the radio wouldn't start
  linkplay::Play<fk::State> play_;
  linkplay::Match match_{play_, *this};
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
