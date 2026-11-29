#include "secretkeeper.h"

#include <Arduino.h>
#include <esp_random.h>

#include <cstdio>

#include "core/graphics.h"
#include "core/storage.h"
#include "core/text.h"
#include "secretkeeper_art.h"
#include "secretkeeper_icon.h"
#include "secretkeeper_layout.h"
#include "secretkeeper_rules.h"
#include "secretkeeper_save.h"
#include "ui/ui.h"

namespace sk = secretkeeper;
namespace lay = secretkeeper::layout;
using insider::kNoInsider;
using insider::Outcome;
using insider::Role;

namespace {

constexpr const char* SAVE_FILE = "secretkeeper";
constexpr int kNothingChosen = -2;  // the vote before anyone is picked
constexpr int kTutorialPages = 5;
constexpr int kExamplePlayers = 5;  // the how-to-play is drawn for a table of five
constexpr int kCorner = 10;         // a seat's rounded corner

// --- Drawing helpers, the game's own material --------------------------------------

// The one grey there is: one dot in four, inside rounded corners.
void ditherRoundRect(uint8_t* frame, int left, int top, int width, int height, int radius) {
  for (int y = top; y < top + height; y++) {
    for (int x = left; x < left + width; x++) {
      if (x % 2 != 0 || y % 2 != 0) continue;
      int dx = 0;
      int dy = 0;
      if (x < left + radius) dx = left + radius - x;
      if (x >= left + width - radius) dx = x - (left + width - radius - 1);
      if (y < top + radius) dy = top + radius - y;
      if (y >= top + height - radius) dy = y - (top + height - radius - 1);
      if (dx * dx + dy * dy <= radius * radius) setPixel(frame, x, y, true);
    }
  }
}

// Corner brackets round a box, the shape the card and the record wear.
void brackets(uint8_t* frame, const sk::Rect& box, int arm) {
  const int w = ui::RULE;
  fillRect(frame, box.x, box.y, arm, w, true);
  fillRect(frame, box.x, box.y, w, arm, true);
  fillRect(frame, box.right() - arm, box.y, arm, w, true);
  fillRect(frame, box.right() - w, box.y, w, arm, true);
  fillRect(frame, box.x, box.bottom() - w, arm, w, true);
  fillRect(frame, box.x, box.bottom() - arm, w, arm, true);
  fillRect(frame, box.right() - arm, box.bottom() - w, arm, w, true);
  fillRect(frame, box.right() - w, box.bottom() - arm, w, arm, true);
}

// A seat at the table, drawn by one function so the player you pass to, the one you
// accuse and the one who was the Insider are visibly the same thing. Filled is a seat
// picked; dimmed is the Master on the vote, there but not to be chosen.
enum class SeatLook { Plain, Filled, Dimmed };

void drawSeat(uint8_t* frame, const sk::Rect& box, int seat, SeatLook look, const char* caption = nullptr) {
  const bool filled = look == SeatLook::Filled;
  if (filled) {
    fillRoundRect(frame, box.x, box.y, box.w, box.h, kCorner, true);
  } else if (look == SeatLook::Dimmed) {
    ditherRoundRect(frame, box.x, box.y, box.w, box.h, kCorner);
    drawRoundRectOutline(frame, box.x, box.y, box.w, box.h, kCorner, ui::HAIRLINE);
  } else {
    drawRoundRectOutline(frame, box.x, box.y, box.w, box.h, kCorner, ui::FRAME);
  }
  char label[12];
  std::snprintf(label, sizeof(label), "%d", seat + 1);
  // A caption under the number, such as MASTER, takes the bottom of the seat.
  const int numberHeight = caption == nullptr ? box.h : box.h - 24;
  drawTextInBox(frame, box.w >= 50 ? Font::Size30 : Font::Size20, box.x, box.y, box.w, numberHeight, label, !filled);
  if (caption != nullptr) drawTextInBox(frame, Font::Size10, box.x, box.bottom() - 30, box.w, 20, caption, !filled);
}

// The largest of the given cuts the text fits, never shortened.
Font fitting(const char* text, int width, Font largest) {
  for (const Font cut : {Font::Size44, Font::Size30, Font::Size20, Font::Size14}) {
    if (static_cast<int>(cut) > static_cast<int>(largest)) continue;
    if (textWidth(cut, text) <= width) return cut;
  }
  return Font::Size10;
}

// Wrapped text, centred, in the largest of the given cuts that fits the height.
void drawCaption(uint8_t* frame, const sk::Rect& box, const char* text, Font largest) {
  Font font = Font::Size10;
  for (const Font cut : {Font::Size30, Font::Size20, Font::Size14}) {
    if (static_cast<int>(cut) > static_cast<int>(largest)) continue;
    if (wrappedHeight(cut, box.w, text) <= box.h) {
      font = cut;
      break;
    }
  }
  drawWrapped(frame, font, box.x, box.y, box.w, text, Align::Center);
}

void arrowRight(uint8_t* frame, int x, int y, int length) {
  fillRect(frame, x, y - 1, length - 8, ui::RULE, true);
  for (int i = 0; i < 10; i++) fillRect(frame, x + length - 10 + i, y - 9 + i, 1, 2 * (9 - i) + 1, true);
}

void arrowDown(uint8_t* frame, int x, int y, int length) {
  fillRect(frame, x - 1, y, ui::RULE, length - 8, true);
  for (int i = 0; i < 10; i++) fillRect(frame, x - 9 + i, y + length - 10 + i, 2 * (9 - i) + 1, 1, true);
}

// The clock's trough: an outline with up to ten blocks of time left inside it.
void drawTrough(uint8_t* frame, const sk::Rect& box, int blocks, int thickness, int radius) {
  drawRoundRectOutline(frame, box.x, box.y, box.w, box.h, radius, thickness);
  if (blocks <= 0) return;
  const int inset = thickness + 2;
  const int left = box.x + inset;
  const int top = box.y + inset;
  const int width = box.w - 2 * inset;
  const int height = box.h - 2 * inset;
  fillRoundRect(frame, left, top, width * blocks / 10, height, radius > 4 ? radius - 4 : 2, true);
  // White gaps, so the fill reads as a count of blocks rather than a length.
  for (int i = 1; i < blocks; i++) fillRect(frame, left + width * i / 10, top, 3, height, false);
}

const uint8_t* bigArt(Role role) {
  switch (role) {
    case Role::Master:
      return secretKeeperArt::MASTER_96;
    case Role::Insider:
      return secretKeeperArt::INSIDER_96;
    case Role::Citizen:
    default:
      return secretKeeperArt::CITIZEN_96;
  }
}

const char* roleName(Role role) {
  switch (role) {
    case Role::Master:
      return "MASTER";
    case Role::Insider:
      return "INSIDER";
    case Role::Citizen:
    default:
      return "CITIZEN";
  }
}

// The one line telling you how to play your role, on the card you were just handed.
const char* roleAdvice(Role role) {
  switch (role) {
    case Role::Master:
      return "ANSWER YES OR NO. NOTHING ELSE.";
    case Role::Insider:
      return "YOU KNOW IT. DO NOT LOOK LIKE IT.";
    case Role::Citizen:
    default:
      return "FIND THE WORD. THEN FIND THE INSIDER.";
  }
}

void formatClock(int secondsLeft, char* out, size_t size) {
  const int clamped = secondsLeft < 0 ? 0 : secondsLeft;
  std::snprintf(out, size, "%d:%02d", clamped / 60, clamped % 60);
}

class SecretKeeper final : public Game {
 public:
  const char* name() const override { return "SECRET KEEPER"; }
  const uint8_t* icon() const override { return secretKeeperIcon::ICON; }

  // Always opens on the menu: a round in progress isn't saved, as in CrossPlay.
  void open() override {
    sk::Saved saved;
    if (!load(saved)) saved = sk::Saved{};
    players_ = saved.players;
    record_ = saved.record;
    deck_ = saved.deck;
    view_ = View::Menu;
  }

  TapResult onTap(int x, int y) override {
    if (ui::isOnBack(x, y)) {
      if (view_ == View::Menu) return TapResult::Leave;
      // Every other screen backs out to the menu, abandoning the round unrecorded.
      view_ = View::Menu;
      return TapResult::RedrawFull;
    }
    switch (view_) {
      case View::Menu:
        return tapMenu(x, y);
      case View::Rules:
        return lay::tutorialPage().contains(x, y) ? turnPage(1) : TapResult::Nothing;
      case View::Pass:
        return tapPass(x, y);
      case View::Questions:
        if (!lay::wholePill().contains(x, y)) return TapResult::Nothing;
        view_ = View::Vote;
        chosen_ = kNothingChosen;
        return TapResult::Redraw;
      case View::Vote:
        return tapVote(x, y);
      case View::Reveal:
        if (lay::rightPill().contains(x, y)) return deal();
        if (lay::leftPill().contains(x, y)) {
          view_ = View::Menu;
          return TapResult::RedrawFull;
        }
        return TapResult::Nothing;
    }
    return TapResult::Nothing;
  }

  TapResult onUpPressed() override { return view_ == View::Rules ? turnPage(-1) : TapResult::Nothing; }
  TapResult onDownPressed() override { return view_ == View::Rules ? turnPage(1) : TapResult::Nothing; }

  // The clock repaints only when clockTick() moves: every 15 seconds, then every 5 in
  // the last minute, 28 repaints a round rather than 300.
  bool update() override {
    if (view_ != View::Questions) return false;
    const int left = secondsLeft();
    if (left <= 0) {
      // Nobody said the word: the one result where the whole table loses together.
      accused_ = kNoInsider;
      settle(Outcome::OutOfTime);
      return true;
    }
    const int tick = insider::clockTick(left);
    if (tick == lastTick_) return false;
    lastTick_ = tick;
    return true;
  }

  // The five minutes of questions mustn't be cut short by the idle timer.
  bool busy() const override { return view_ == View::Questions; }

  void draw(uint8_t* frame) override {
    switch (view_) {
      case View::Menu:
        drawMenu(frame);
        break;
      case View::Rules:
        drawTutorial(frame);
        break;
      case View::Pass:
        drawPass(frame);
        break;
      case View::Questions:
        drawQuestions(frame);
        break;
      case View::Vote:
        drawVote(frame);
        break;
      case View::Reveal:
        drawReveal(frame);
        break;
    }
  }

  bool saveFailed() const override { return saveFailed_; }
  void retrySave() override { persist(); }

 private:
  enum class View { Menu, Rules, Pass, Questions, Vote, Reveal };

  // --- Taps --------------------------------------------------------------------------

  TapResult tapMenu(int x, int y) {
    if (lay::lessStepper().contains(x, y)) return stepPlayers(-1);
    if (lay::moreStepper().contains(x, y)) return stepPlayers(1);
    if (lay::dealRow().contains(x, y)) return deal();
    if (lay::rulesRow().contains(x, y)) {
      view_ = View::Rules;
      page_ = 0;
      return TapResult::Redraw;
    }
    return TapResult::Nothing;
  }

  TapResult stepPlayers(int by) {
    const int next = players_ + by;
    if (next < insider::kMinPlayers || next > insider::kMaxPlayers) return TapResult::Nothing;
    players_ = next;
    persist();
    return TapResult::Redraw;
  }

  TapResult turnPage(int by) {
    const int next = page_ + by;
    if (next < 0) return TapResult::Nothing;
    if (next >= kTutorialPages) {
      view_ = View::Menu;
      return TapResult::Redraw;
    }
    page_ = next;
    return TapResult::Redraw;
  }

  // A new word and new roles. Saved at once, so a word dealt and abandoned is still
  // used, and no word comes round twice in a lap.
  TapResult deal() {
    insider::Rng rng(esp_random());
    const int word = deck_.draw(rng);
    round_.deal(players_, word, rng);
    seat_ = 0;
    revealed_ = false;
    chosen_ = kNothingChosen;
    accused_ = kNoInsider;
    persist();
    view_ = View::Pass;
    return TapResult::RedrawFull;
  }

  // One gesture drives the whole pass-around: the card face up, then face down for
  // the next player, and after the last one the clock starts. Hiding a card is a
  // full refresh, so no ghost of the word is left for the next player to read.
  TapResult tapPass(int x, int y) {
    if (!revealed_) {
      if (!lay::passFaceDown().contains(x, y)) return TapResult::Nothing;
      revealed_ = true;
      return TapResult::Redraw;
    }
    if (!lay::wholePill().contains(x, y)) return TapResult::Nothing;
    revealed_ = false;
    if (seat_ + 1 < round_.players()) {
      ++seat_;
      return TapResult::RedrawFull;
    }
    clockStartMs_ = millis();
    lastTick_ = insider::clockTick(insider::kQuestionSeconds);
    view_ = View::Questions;
    return TapResult::RedrawFull;
  }

  TapResult tapVote(int x, int y) {
    for (int seat = 0; seat < round_.players(); seat++) {
      if (seat == round_.masterSeat() || !lay::voteSeat(seat).contains(x, y)) continue;
      if (chosen_ == seat) return TapResult::Nothing;
      chosen_ = seat;
      return TapResult::Redraw;
    }
    if (lay::nobodyRow().contains(x, y)) {
      if (chosen_ == kNoInsider) return TapResult::Nothing;
      chosen_ = kNoInsider;
      return TapResult::Redraw;
    }
    if (lay::wholePill().contains(x, y) && chosen_ != kNothingChosen) {
      accused_ = chosen_;
      settle(round_.judge(accused_));
      return TapResult::RedrawFull;
    }
    return TapResult::Nothing;
  }

  void settle(Outcome outcome) {
    outcome_ = outcome;
    record_.push(outcome);
    persist();
    view_ = View::Reveal;
  }

  int secondsLeft() const {
    const unsigned long elapsed = millis() - clockStartMs_;
    return insider::kQuestionSeconds - static_cast<int>(elapsed / 1000);
  }

  // --- The menu ----------------------------------------------------------------------

  void drawMenu(uint8_t* frame) {
    ui::drawBand(frame, name(), nullptr, true);

    char headline[32];
    std::snprintf(headline, sizeof(headline), "%d PLAYERS", players_);
    ui::drawTextLeft(frame, Font::Size30, lay::kSide, lay::kContentTop, lay::kStepper, headline);
    drawStepper(frame, lay::lessStepper(), "-", players_ > insider::kMinPlayers);
    drawStepper(frame, lay::moreStepper(), "+", players_ < insider::kMaxPlayers);
    fillRect(frame, lay::kSide, lay::kMenuRuleTop, lay::kBodyWidth, ui::RULE, true);

    // The rounds played are the three added up, so they aren't shown again.
    char stats[80];
    std::snprintf(stats, sizeof(stats), "%u CAUGHT  %u GOT AWAY  %u RAN OUT", record_.won, record_.lost,
                  record_.outOfTime);
    ui::drawTextLeft(frame, fitting(stats, lay::kBodyWidth, Font::Size14), lay::kSide, lay::kRecordTop, 22, stats);

    // The table about to be dealt to, changing with the steppers.
    drawTextInBox(frame, Font::Size14, lay::kSide, lay::kTableLabelTop, lay::kBodyWidth, 22, "AT THE TABLE");
    const int chairsWidth = players_ * lay::kChair + (players_ - 1) * lay::kChairGap;
    const int chairsLeft = (lay::kScreenWidth - chairsWidth) / 2;
    for (int i = 0; i < players_; i++) {
      drawSeat(frame, {chairsLeft + i * (lay::kChair + lay::kChairGap), lay::kChairsTop, lay::kChair, lay::kChair}, i,
               SeatLook::Plain);
    }

    // This table's last sixteen rounds: solid caught, outlined got away, crossed ran
    // out of time, grey not yet played.
    drawTextInBox(frame, Font::Size14, lay::kSide, lay::kRecentLabelTop, lay::kBodyWidth, 22, "LAST 16 ROUNDS");
    const sk::Rect grid{(lay::kScreenWidth - lay::kRecentWidth) / 2, lay::kRecentTop, lay::kRecentWidth,
                        lay::kRecentHeight};
    brackets(frame, {grid.x - 20, grid.y - 20, grid.w + 40, grid.h + 40}, 30);
    drawRecent(frame, grid);

    const sk::Rect rule{lay::kSide, lay::kMenuRuleTextTop, lay::kBodyWidth,
                        lay::rulesRow().y - lay::kGap - lay::kMenuRuleTextTop};
    drawCaption(frame, rule,
                "THE MASTER KNOWS A SECRET WORD AND ANSWERS ONLY YES OR NO. SAY IT IN FIVE MINUTES, THEN VOTE ON "
                "WHO ELSE KNEW IT, IF ANYONE.",
                Font::Size14);

    ui::drawRow(frame, lay::rulesRow().y, "HOW TO PLAY", nullptr);
    ui::drawRow(frame, lay::dealRow().y, "DEAL", nullptr);
  }

  // A spent stepper dims rather than disappearing, so nothing moves.
  void drawStepper(uint8_t* frame, const sk::Rect& box, const char* label, bool live) {
    if (live) {
      fillRoundRect(frame, box.x, box.y, box.w, box.h, kCorner, true);
    } else {
      ditherRoundRect(frame, box.x, box.y, box.w, box.h, kCorner);
      drawRoundRectOutline(frame, box.x, box.y, box.w, box.h, kCorner, ui::HAIRLINE);
    }
    drawTextInBox(frame, Font::Size30, box.x, box.y, box.w, box.h, label, !live);
  }

  void drawRecent(uint8_t* frame, const sk::Rect& box) {
    constexpr int kColumns = 8;
    constexpr int kGap = 6;
    const int cell = (box.w - (kColumns - 1) * kGap) / kColumns;
    for (int i = 0; i < 16; i++) {
      const int x = box.x + (i % kColumns) * (cell + kGap);
      const int y = box.y + (i / kColumns) * (cell + kGap);
      switch (record_.at(i)) {
        case Outcome::Won:
          fillRoundRect(frame, x, y, cell, cell, 4, true);
          break;
        case Outcome::Lost:
          drawRoundRectOutline(frame, x, y, cell, cell, 4, 2);
          break;
        case Outcome::OutOfTime:
          drawRoundRectOutline(frame, x, y, cell, cell, 4, 2);
          for (int k = 3; k < cell - 3; k++) fillRect(frame, x + k - 1, y + k - 1, 2, 2, true);
          break;
        case Outcome::Unplayed:
        default:
          ditherRoundRect(frame, x, y, cell, cell, 4);
          break;
      }
    }
  }

  // --- Passing it round --------------------------------------------------------------

  void drawPass(uint8_t* frame) {
    char progress[32];
    std::snprintf(progress, sizeof(progress), "%d OF %d", seat_ + 1, round_.players());
    // Not the game's name: the band would sit above every card as if it meant
    // something.
    ui::drawBand(frame, "PASS IT ON", progress, true, Font::Size20);

    if (!revealed_) {
      // How far round the table it's gone, along the bottom.
      const int players = round_.players();
      const int row = players * lay::kPassDot + (players - 1) * lay::kPassDotGap;
      const int left = (lay::kScreenWidth - row) / 2;
      const int top = lay::kBottom - lay::kPassDot;
      for (int i = 0; i < players; i++) {
        const int x = left + i * (lay::kPassDot + lay::kPassDotGap);
        if (i < seat_) {
          fillRoundRect(frame, x, top, lay::kPassDot, lay::kPassDot, 8, true);
        } else if (i == seat_) {
          drawRoundRectOutline(frame, x, top, lay::kPassDot, lay::kPassDot, 8, ui::FRAME);
        } else {
          drawRoundRectOutline(frame, x, top, lay::kPassDot, lay::kPassDot, 8, ui::HAIRLINE);
        }
      }
      char who[32];
      std::snprintf(who, sizeof(who), "PLAYER %d", seat_ + 1);
      const int askTop = 400 - (capHeight(Font::Size44) + 24 + 30) / 2;
      drawTextInBox(frame, Font::Size44, 0, askTop, lay::kScreenWidth, capHeight(Font::Size44), who);
      drawTextInBox(frame, Font::Size20, 0, askTop + capHeight(Font::Size44) + 24, lay::kScreenWidth, 30,
                    "TAP TO SEE YOUR ROLE");
      return;
    }

    // Face up, the tap has to be aimed: a stray one would take the card away.
    char onward[32];
    if (seat_ + 1 >= round_.players()) {
      std::snprintf(onward, sizeof(onward), "START THE CLOCK");
    } else {
      std::snprintf(onward, sizeof(onward), "PASS TO PLAYER %d", seat_ + 2);
    }
    const sk::Rect pill = lay::wholePill();
    ui::drawPill(frame, pill.x, pill.y, pill.w, onward, true);

    const sk::Rect card = lay::passCard();
    brackets(frame, card, 40);

    const Role role = round_.roleOf(seat_);
    const bool knowsWord = role != Role::Citizen;
    constexpr int kArt = secretKeeperArt::BIG;
    const int nameHeight = capHeight(Font::Size30);
    const int adviceWidth = card.w - 60;
    const Font adviceFont = Font::Size20;
    const int adviceHeight = wrappedHeight(adviceFont, adviceWidth, roleAdvice(role));
    const int wordBlock = knowsWord ? 28 + 22 + 16 + capHeight(Font::Size30) : 0;
    const int block = kArt + 28 + nameHeight + wordBlock + 32 + adviceHeight;
    int y = card.y + (card.h - block) / 2;

    drawIcon(frame, bigArt(role), kArt, kArt, (lay::kScreenWidth - kArt) / 2, y);
    y += kArt + 28;
    drawTextInBox(frame, Font::Size30, card.x, y, card.w, nameHeight, roleName(role));
    y += nameHeight;
    if (knowsWord) {
      y += 28;
      drawTextInBox(frame, Font::Size14, card.x, y, card.w, 22, "THE WORD IS");
      y += 22 + 16;
      const char* word = round_.secretWord();
      drawTextInBox(frame, fitting(word, card.w - 40, Font::Size30), card.x, y, card.w, capHeight(Font::Size30), word);
      y += capHeight(Font::Size30);
    }
    y += 32;
    drawWrapped(frame, adviceFont, card.x + 30, y, adviceWidth, roleAdvice(role), Align::Center);
  }

  // --- The questions -----------------------------------------------------------------

  void drawQuestions(uint8_t* frame) {
    ui::drawBand(frame, "QUESTIONS", nullptr, true);

    const sk::Rect pill = lay::wholePill();
    ui::drawPill(frame, pill.x, pill.y, pill.w, "WE SAID THE WORD", true);

    // Who to ask, the time left, and what a question may be, as one centred block.
    constexpr int kAsk = 30;
    const int digits = capHeight(Font::Size64);
    constexpr int kBar = 46;
    constexpr int kHint = 22;
    const int block = kAsk + 28 + digits + 28 + kBar + 26 + kHint;
    const int areaTop = lay::kContentTop;
    const int areaBottom = pill.y - lay::kGap;
    int y = areaTop + (areaBottom - areaTop - block) / 2;

    char asking[32];
    std::snprintf(asking, sizeof(asking), "PLAYER %d ANSWERS", round_.masterSeat() + 1);
    drawTextInBox(frame, Font::Size20, lay::kSide, y, lay::kBodyWidth, kAsk, asking);
    y += kAsk + 28;

    const int left = secondsLeft();
    char clock[8];
    formatClock(left, clock, sizeof(clock));
    drawTextInBox(frame, Font::Size64, lay::kSide, y, lay::kBodyWidth, digits, clock);
    y += digits + 28;

    // Blocks of half a minute, rounded up, so the last one stays until the end.
    const int blocks = left <= 0 ? 0 : (left * 10 + insider::kQuestionSeconds - 1) / insider::kQuestionSeconds;
    drawTrough(frame, {lay::kSide, y, lay::kBodyWidth, kBar}, blocks, ui::FRAME, 10);
    y += kBar + 26;

    drawTextInBox(frame, Font::Size14, lay::kSide, y, lay::kBodyWidth, kHint, "ASK ANYTHING. YES OR NO ONLY.");
  }

  // --- The vote ----------------------------------------------------------------------

  void drawVote(uint8_t* frame) {
    ui::drawBand(frame, "THE VOTE", nullptr, true);

    drawTextInBox(frame, Font::Size20, lay::kSide, lay::kContentTop, lay::kBodyWidth, 30, "WHO WAS THE INSIDER?");
    // Two rows of four, with the second row's room kept whatever the table's size, so
    // nothing under it moves between games.
    for (int seat = 0; seat < round_.players(); seat++) {
      const sk::Rect at = lay::voteSeat(seat);
      if (seat == round_.masterSeat()) {
        // The Master can't be the Insider: shown, dimmed and labelled, not left out.
        drawSeat(frame, at, seat, SeatLook::Dimmed, "MASTER");
        continue;
      }
      drawSeat(frame, at, seat, seat == chosen_ ? SeatLook::Filled : SeatLook::Plain);
    }

    const sk::Rect nobody = lay::nobodyRow();
    const bool saidNobody = chosen_ == kNoInsider;
    if (saidNobody) {
      fillRoundRect(frame, nobody.x, nobody.y, nobody.w, nobody.h, kCorner, true);
    } else {
      drawRoundRectOutline(frame, nobody.x, nobody.y, nobody.w, nobody.h, kCorner, ui::RULE);
    }
    drawTextInBox(frame, Font::Size20, nobody.x, nobody.y, nobody.w, nobody.h, "NOBODY WAS", !saidNobody);

    drawTextInBox(frame, Font::Size14, lay::kSide, lay::kVoteHintTop, lay::kBodyWidth, lay::kVoteHintHeight,
                  "SOMETIMES THE ROLE WAS NEVER DEALT.");

    const sk::Rect pill = lay::wholePill();
    if (chosen_ == kNothingChosen) {
      ui::drawDimmedPill(frame, pill.x, pill.y, pill.w, "CHOOSE SOMEBODY");
      return;
    }
    char confirm[32];
    if (saidNobody) {
      std::snprintf(confirm, sizeof(confirm), "SAY NOBODY");
    } else {
      std::snprintf(confirm, sizeof(confirm), "ACCUSE PLAYER %d", chosen_ + 1);
    }
    ui::drawPill(frame, pill.x, pill.y, pill.w, confirm, true);
  }

  // --- The reveal --------------------------------------------------------------------

  void drawReveal(uint8_t* frame) {
    ui::drawBand(frame, name(), nullptr, true);

    const bool hadInsider = round_.hasInsider();
    const char* verdict = "TIME UP";
    if (outcome_ == Outcome::Won) {
      verdict = hadInsider ? "CAUGHT" : "NOBODY, AND YOU KNEW IT";
    } else if (outcome_ == Outcome::Lost) {
      verdict = hadInsider ? "THEY GOT AWAY" : "THERE WAS NOBODY";
    }
    // Solid, once, on the frame that gets the full refresh.
    const sk::Rect capsule{lay::kSide, lay::kContentTop, lay::kBodyWidth, 84};
    fillRoundRect(frame, capsule.x, capsule.y, capsule.w, capsule.h, ui::PILL_RADIUS, true);
    drawTextInBox(frame, fitting(verdict, capsule.w - 32, Font::Size30), capsule.x, capsule.y, capsule.w, capsule.h,
                  verdict, false);

    const int seatsTop = lay::kContentTop + 130;
    if (hadInsider) {
      drawTextInBox(frame, Font::Size14, lay::kSide, seatsTop, lay::kBodyWidth, 24, "THE INSIDER WAS");
      drawSeat(frame, {(lay::kScreenWidth - 96) / 2, seatsTop + 34, 96, 96}, round_.insiderSeat(), SeatLook::Filled);
    } else {
      drawCaption(frame, {lay::kSide, seatsTop + 30, lay::kBodyWidth, 80},
                  "THERE WAS NO INSIDER.\nTHE ROLE WAS NEVER DEALT.", Font::Size20);
    }

    // What the table decided, when it wasn't the answer, so the argument after has
    // something to point at.
    if (outcome_ == Outcome::Lost) {
      char said[40];
      if (accused_ == kNoInsider) {
        std::snprintf(said, sizeof(said), "YOU SAID NOBODY");
      } else {
        std::snprintf(said, sizeof(said), "YOU ACCUSED PLAYER %d", accused_ + 1);
      }
      drawTextInBox(frame, Font::Size14, lay::kSide, seatsTop + 150, lay::kBodyWidth, 24, said);
    }

    const int wordTop = lay::kContentTop + 400;
    drawTextInBox(frame, Font::Size14, lay::kSide, wordTop, lay::kBodyWidth, 24, "THE WORD WAS");
    const char* word = round_.secretWord();
    drawTextInBox(frame, fitting(word, lay::kBodyWidth, Font::Size44), lay::kSide, wordTop + 40, lay::kBodyWidth,
                  capHeight(Font::Size44), word);

    const sk::Rect menu = lay::leftPill();
    const sk::Rect again = lay::rightPill();
    ui::drawPill(frame, menu.x, menu.y, menu.w, "MENU", false);
    ui::drawPill(frame, again.x, again.y, again.w, "DEAL AGAIN", true);
  }

  // --- How to play -------------------------------------------------------------------

  // A role card, face up, with its small picture.
  void miniCard(uint8_t* frame, const sk::Rect& box, const uint8_t* art) {
    drawRoundRectOutline(frame, box.x, box.y, box.w, box.h, 8, ui::RULE);
    constexpr int kSize = secretKeeperArt::SMALL;
    drawIcon(frame, art, kSize, kSize, box.x + (box.w - kSize) / 2, box.y + (box.h - kSize) / 2);
  }

  // A card face down: grey, and a question mark, because nobody knows which it was.
  void faceDownCard(uint8_t* frame, const sk::Rect& box) {
    ditherRoundRect(frame, box.x, box.y, box.w, box.h, 8);
    drawRoundRectOutline(frame, box.x, box.y, box.w, box.h, 8, ui::RULE);
    drawTextInBox(frame, Font::Size30, box.x, box.y, box.w, box.h, "?");
  }

  // The Sticky itself, which is what goes round the table.
  void deviceGlyph(uint8_t* frame, const sk::Rect& box) {
    drawRoundRectOutline(frame, box.x, box.y, box.w, box.h, 6, ui::RULE);
    ditherRoundRect(frame, box.x + 8, box.y + 10, box.w - 16, box.h - 26, 0);
  }

  void drawTutorial(uint8_t* frame) {
    // The page dots along the bottom say where you are, leaving the band its title.
    ui::drawBand(frame, "HOW TO PLAY", nullptr, true);

    const int top = lay::kContentTop;
    constexpr int kTitle = 46;
    static const char* const kTitles[kTutorialPages] = {"THE ROLES", "THE DEAL", "THE QUESTIONS", "THE VOTE",
                                                        "THE TWIST"};
    drawTextInBox(frame, Font::Size30, lay::kSide, top, lay::kBodyWidth, kTitle, kTitles[page_]);

    // Page dots and what a tap does, along the bottom.
    constexpr int kDot = 14;
    constexpr int kDotGap = 10;
    const int dotsWidth = kTutorialPages * kDot + (kTutorialPages - 1) * kDotGap;
    const int dotsTop = lay::kBottom - kDot;
    for (int i = 0; i < kTutorialPages; i++) {
      const int x = (lay::kScreenWidth - dotsWidth) / 2 + i * (kDot + kDotGap);
      if (i == page_) {
        fillRoundRect(frame, x, dotsTop, kDot, kDot, 7, true);
      } else {
        drawRoundRectOutline(frame, x, dotsTop, kDot, kDot, 7, ui::HAIRLINE);
      }
    }
    drawTextInBox(frame, Font::Size14, lay::kSide, dotsTop - 34, lay::kBodyWidth, 22,
                  page_ + 1 == kTutorialPages ? "TAP TO FINISH" : "TAP TO CONTINUE");

    const sk::Rect captionBox{lay::kSide, top + 380, lay::kBodyWidth, dotsTop - 34 - lay::kGap - (top + 380)};
    switch (page_) {
      case 0: {
        drawTextInBox(frame, Font::Size14, lay::kSide, top + kTitle + 6, lay::kBodyWidth, 22, "IN A GAME OF FIVE");
        const uint8_t* const art[3] = {secretKeeperArt::MASTER_48, secretKeeperArt::INSIDER_48,
                                       secretKeeperArt::CITIZEN_48};
        const char* const names[3] = {"MASTER", "INSIDER", "CITIZEN"};
        const char* const counts[3] = {"1", "1", "3"};
        constexpr int kW = 138;
        constexpr int kGap = 16;
        constexpr int kSize = secretKeeperArt::SMALL;
        int x = (lay::kScreenWidth - (3 * kW + 2 * kGap)) / 2;
        const int cardTop = top + kTitle + 40;
        for (int i = 0; i < 3; i++) {
          drawRoundRectOutline(frame, x, cardTop, kW, 190, 8, ui::RULE);
          drawIcon(frame, art[i], kSize, kSize, x + (kW - kSize) / 2, cardTop + 18);
          drawTextInBox(frame, Font::Size14, x, cardTop + 82, kW, 24, names[i]);
          drawTextInBox(frame, Font::Size44, x, cardTop + 118, kW, 52, counts[i]);
          x += kW + kGap;
        }
        drawCaption(frame, {lay::kSide, top + 300, lay::kBodyWidth, captionBox.bottom() - (top + 300)},
                    "THE MASTER AND THE INSIDER BOTH KNOW A SECRET WORD. THE CITIZENS KNOW NOTHING AT ALL.",
                    Font::Size20);
        break;
      }
      case 1: {
        constexpr int kW = 96;
        constexpr int kGap = 44;
        int x = (lay::kScreenWidth - (3 * kW + 2 * kGap)) / 2;
        for (int i = 0; i < 3; i++) {
          deviceGlyph(frame, {x, top + 130, kW, 128});
          if (i < 2) arrowRight(frame, x + kW + 8, top + 194, 28);
          x += kW + kGap;
        }
        drawCaption(frame, captionBox, "PASS IT ROUND. EACH OF YOU LOOKS AT YOUR OWN ROLE, THEN HANDS IT ON.",
                    Font::Size20);
        break;
      }
      case 2:
        drawTextInBox(frame, Font::Size44, lay::kSide, top + 100, lay::kBodyWidth, 60, "? ? ?");
        drawTrough(frame, {lay::kSide, top + 200, lay::kBodyWidth, 60}, 6, ui::RULE, 8);
        drawCaption(frame, captionBox,
                    "ASK THE MASTER YES-OR-NO QUESTIONS. YOU HAVE FIVE MINUTES TO SAY THE WORD OUT LOUD.",
                    Font::Size20);
        break;
      case 3: {
        constexpr int kGap = 8;
        const int chip = (lay::kBodyWidth - (kExamplePlayers - 1) * kGap) / kExamplePlayers;
        for (int i = 0; i < kExamplePlayers; i++) {
          drawSeat(frame, {lay::kSide + i * (chip + kGap), top + 150, chip, chip}, i,
                   i == 3 ? SeatLook::Filled : SeatLook::Plain);
        }
        drawCaption(frame, captionBox, "FOUND IT IN TIME? NOW POINT AT WHOEVER YOU THINK THE INSIDER WAS.",
                    Font::Size20);
        break;
      }
      case 4:
      default: {
        // Every role but the Master, then one put back face down before the deal.
        drawTextInBox(frame, Font::Size14, lay::kSide, top + kTitle + 4, lay::kBodyWidth, 22,
                      "EVERY ROLE BUT THE MASTER");
        constexpr int kW = 76;
        constexpr int kH = 104;
        constexpr int kGap = 12;
        int x = (lay::kScreenWidth - (kExamplePlayers * kW + (kExamplePlayers - 1) * kGap)) / 2;
        for (int i = 0; i < kExamplePlayers; i++) {
          miniCard(frame, {x, top + kTitle + 32, kW, kH},
                   i == 1 ? secretKeeperArt::INSIDER_48 : secretKeeperArt::CITIZEN_48);
          x += kW + kGap;
        }
        arrowDown(frame, lay::kScreenWidth / 2, top + kTitle + 32 + kH + 10, 34);
        drawTextInBox(frame, Font::Size14, lay::kSide, top + kTitle + 32 + kH + 52, lay::kBodyWidth, 22,
                      "ONE GOES BACK, FACE DOWN");
        const int downTop = top + kTitle + 32 + kH + 84;
        faceDownCard(frame, {(lay::kScreenWidth - kW) / 2, downTop, kW, kH});
        const int captionTop = downTop + kH + 20;
        drawCaption(frame, {lay::kSide, captionTop, lay::kBodyWidth, captionBox.bottom() - captionTop},
                    "NOBODY SEES WHICH ONE. IF IT WAS THE INSIDER, THERE IS NO INSIDER, SO NOBODY IS AN ANSWER YOU "
                    "CAN VOTE FOR.",
                    Font::Size20);
        break;
      }
    }
  }

  // --- Saving ------------------------------------------------------------------------

  bool load(sk::Saved& saved) {
    if (!storage::ready()) return false;
    uint8_t data[sk::SAVE_BYTES];
    uint8_t version = 0;
    size_t size = 0;
    if (!storage::load(SAVE_FILE, version, data, sizeof(data), size)) return false;
    if (version == sk::SAVE_VERSION && sk::unpack(data, size, saved)) return true;
    Serial.println("Ignoring saved Secret Keeper record");
    return false;
  }

  void persist() {
    if (!storage::ready()) {
      saveFailed_ = false;
      return;
    }
    sk::Saved saved;
    saved.players = players_;
    saved.record = record_;
    saved.deck = deck_;
    uint8_t data[sk::SAVE_BYTES];
    sk::pack(saved, data);
    saveFailed_ = !storage::save(SAVE_FILE, sk::SAVE_VERSION, data, sizeof(data));
  }

  View view_ = View::Menu;
  int players_ = sk::DEFAULT_PLAYERS;
  insider::Record record_;
  insider::Deck deck_;
  insider::Round round_;
  int seat_ = 0;
  bool revealed_ = false;
  int chosen_ = kNothingChosen;
  int accused_ = kNoInsider;
  Outcome outcome_ = Outcome::Unplayed;
  unsigned long clockStartMs_ = 0;
  int lastTick_ = 0;
  int page_ = 0;
  bool saveFailed_ = false;
};

}  // namespace

Game& secretKeeperGame() {
  static SecretKeeper game;
  return game;
}
