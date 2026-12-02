// Knucklebones, ported from CrossPlay's KnucklebonesActivity.cpp: against the
// built-in opponent, or another device nearby. Tap one of your columns to drop the die into it.
#include "knucklebones.h"

#include <Arduino.h>
#include <esp_random.h>

#include "core/link/match.h"
#include "core/link/name.h"
#include "core/storage.h"
#include "knucklebones_brain.h"
#include "knucklebones_flow.h"
#include "knucklebones_icon.h"
#include "knucklebones_link.h"
#include "knucklebones_rules.h"
#include "knucklebones_save.h"
#include "knucklebones_screens.h"
#include "ui/link/link_screens.h"
#include "ui/ui.h"

namespace {

namespace kb = knucklebones;

// The whole match is sent with each placement, as CrossPlay sends it.
static_assert(sizeof(kb::Game) == 24, "knucklebones::Game is sent over the link: it must stay CrossPlay's for GameId::Knucklebones");

constexpr const char* MATCH_FILE = "knucklebones";
constexpr const char* RECORD_FILE = "knucklebones-record";
constexpr int MAX_TALLY = 0xFFFF;  // the record keeps each count in two bytes

// Against the built-in opponent you play seat 0, and it plays seat 1.
constexpr int YOU = 0;
constexpr int THEM = 1;

// The chip's hardware random numbers. The rules take a seed and never reach for a
// clock, as in CrossPlay. Zero would be replaced by a constant, so it's avoided.
uint32_t newSeed() {
  const uint32_t seed = esp_random();
  return seed == 0 ? 1 : seed;
}

class Knucklebones final : public Game, public linkplay::MatchHost {
 public:
  const char* name() const override { return "KNUCKLEBONES"; }
  const uint8_t* icon() const override { return knucklebonesIcon::ICON; }

  // The menu every time, as in CrossPlay, with a match in play offered as RESUME.
  void open() override {
    if (!loaded_) {
      loadMatch();
      loadRecord();
      loaded_ = true;
    }
    screen_ = kb::Screen::Menu;
    notice_ = nullptr;
  }

  TapResult onTap(int x, int y) override {
    if (match_.ownsScreen()) return tapMatchScreen(x, y);
    if (match_.active() && ui::isOnBack(x, y)) {
      match_.leave();  // tells them, and onLinkEnded() goes back to the menu
      return TapResult::RedrawFull;
    }
    if (ui::isOnBack(x, y)) {
      if (kb::leavesApp(screen_)) return TapResult::Leave;
      screen_ = kb::back(screen_);
      return TapResult::Redraw;
    }
    switch (screen_) {
      case kb::Screen::Menu:
        return tapMenu(x, y);
      case kb::Screen::HowTo:
        return tapHowTo(x, y);
      case kb::Screen::Board:
        return tapBoard(x, y);
      case kb::Screen::Result:
        return tapResult(x, y);
    }
    return TapResult::Nothing;
  }

  // The opponent's turn, one placement per call, as CrossPlay plays it once per
  // pass: each placement is drawn before the next, so nothing seems to skip. The
  // match ending moves to the result on the call after, so the last die is seen
  // landing first.
  bool update() override {
    if (match_.active()) return match_.update(millis());
    if (screen_ != kb::Screen::Board || !started_) return false;
    if (kb::over(game_)) {
      screen_ = kb::Screen::Result;
      return true;
    }
    if (game_.turn != THEM) return false;
    const int column = kb::chooseColumn(game_);
    if (column < 0 || !kb::place(game_, column)) return false;
    if (kb::over(game_)) settle();
    persist();
    return true;
  }

  // Looking for a player, or a match going on.
  bool busy() const override { return match_.keepAwake(); }

  void draw(uint8_t* frame) override {
    if (match_.ownsScreen()) {
      linkui::draw(frame, match_, name(), resultHeadline(net_, seat_));
      return;
    }
    drawScreen(frame);
    // So the finished board is held on screen from when it was drawn.
    if (match_.active()) match_.notePainted(millis());
  }

  bool saveFailed() const override { return matchFailed_ || recordFailed_; }

  void retrySave() override {
    if (matchFailed_) persist();
    if (recordFailed_) saveRecord();
  }

  // --- linkplay::MatchHost ---

  // Only seat 0 deals, and opens. Seat 1 waits with empty grids, because the whole
  // match arrives with the first placement (see nextSeat()).
  void onMatchStart(bool goesFirst) override {
    seat_ = kb::nextSeat(net_, seat_, goesFirst);
    net_ = kb::Game{};
    if (seat_ == 0) kb::start(net_, newSeed());
    netRecorded_ = false;
    screen_ = kb::Screen::Board;
  }

  // Kept only if it's our board with one placement of theirs added, so a damaged or
  // foreign packet can't put an impossible board on screen.
  bool takeOpponentState() override {
    // Anything that arrives after the end opens the next match, and can come before
    // the note that starts it. It's left with the link until onMatchStart().
    if (kb::over(net_)) return false;
    kb::Game incoming{};
    if (!play_.takeOpponent(incoming)) return false;
    if (!kb::isNextMove(net_, incoming, 1 - seat_)) {
      Serial.println("Knucklebones: a board from the other device didn't check out, so it's ignored");
      return false;
    }
    net_ = incoming;
    return true;
  }

  bool matchGameOver() const override { return kb::over(net_); }

  // The board stays up while the link holds it, saying who won, so both players see
  // the last die land.
  void onMatchEnded() override {
    if (netRecorded_) return;
    netRecorded_ = true;
    recordResult(net_, seat_);
  }

  void onLinkEnded() override { screen_ = kb::Screen::Menu; }

 private:
  // The match on screen, and the seat this device plays in it.
  const kb::Game& shown() const { return match_.active() ? net_ : game_; }
  int seat() const { return match_.active() ? seat_ : YOU; }

  // Your placement. Nearby, only once the link agrees.
  bool yourTurn() const {
    const kb::Game& game = shown();
    if (kb::over(game) || game.turn != seat()) return false;
    return !match_.active() || match_.yourTurn();
  }

  static const char* resultHeadline(const kb::Game& game, int seat) {
    const int winner = kb::winner(game);
    if (winner < 0) return "A DRAW";
    return winner == seat ? "YOU WIN" : "THEY WIN";
  }

  const char* boardStatus() const {
    if (!match_.active()) return game_.turn == YOU ? "YOUR ROLL" : "THEIR ROLL";
    if (kb::over(net_)) return resultHeadline(net_, seat_);
    return yourTurn() ? "YOUR ROLL" : "THEIR ROLL";
  }

  void drawScreen(uint8_t* frame) {
    switch (screen_) {
      case kb::Screen::Menu: {
        knuckleui::MenuModel model = menuModel();
        model.notice = notice_;
        model.hasHistory = record_.hasLast;
        model.lastYours = &record_.lastYours;
        model.lastTheirs = &record_.lastTheirs;
        model.wins = record_.wins;
        model.losses = record_.losses;
        model.draws = record_.draws;
        knuckleui::drawMenu(frame, model);
        break;
      }
      case kb::Screen::HowTo:
        knuckleui::drawHowTo(frame, howToPage_);
        break;
      case kb::Screen::Board: {
        knuckleui::BoardModel model;
        const kb::Game& game = shown();
        model.yours = &game.grid[seat()];
        model.theirs = &game.grid[1 - seat()];
        model.die = game.die;
        model.yourTurn = yourTurn();
        model.status = boardStatus();
        knuckleui::drawBoard(frame, model);
        break;
      }
      case kb::Screen::Result: {
        knuckleui::ResultModel model;
        model.yourScore = kb::score(game_.grid[YOU]);
        model.theirScore = kb::score(game_.grid[THEM]);
        knuckleui::drawResult(frame, model);
        break;
      }
    }
  }

  bool inProgress() const { return started_ && !kb::over(game_); }

  knuckleui::MenuModel menuModel() const {
    knuckleui::MenuModel model;
    model.inProgress = inProgress();
    return model;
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

  TapResult tapMenu(int x, int y) {
    switch (knuckleui::menuTapAt(menuModel(), x, y)) {
      case knuckleui::MenuTap::Nothing:
        return TapResult::Nothing;
      case knuckleui::MenuTap::Resume:
        screen_ = kb::Screen::Board;
        return TapResult::RedrawFull;
      case knuckleui::MenuTap::Play:
      case knuckleui::MenuTap::NewGame:
        return beginMatch();
      case knuckleui::MenuTap::Nearby:
        return startNearby();
      case knuckleui::MenuTap::HowTo:
        howToPage_ = 0;
        screen_ = kb::Screen::HowTo;
        return TapResult::Redraw;
    }
    return TapResult::Nothing;
  }

  // Your own match stays saved as it is, and is offered again when this one ends.
  TapResult startNearby() {
    net_ = kb::Game{};
    seat_ = YOU;
    if (!match_.enter(linkplay::GameId::Knucklebones, linkplay::deviceName())) {
      notice_ = "THE RADIO WOULDN'T START. TRY AGAIN.";
      return TapResult::Redraw;
    }
    notice_ = nullptr;
    return TapResult::Redraw;
  }

  TapResult tapHowTo(int x, int y) {
    if (!knuckleui::isOnHowToNext(x, y)) return TapResult::Nothing;
    if (howToPage_ + 1 < knuckleui::howToPages()) {
      ++howToPage_;
    } else {
      screen_ = kb::Screen::Menu;
    }
    return TapResult::Redraw;
  }

  // The rules decide whether a placement is legal: a full column, the opponent's
  // turn or a finished match places nothing, and draws nothing.
  TapResult tapBoard(int x, int y) {
    const int column = knuckleui::columnAt(x, y);
    if (column < 0 || !yourTurn()) return TapResult::Nothing;
    if (match_.active()) {
      kb::Game after = net_;
      if (!kb::place(after, column) || !play_.play(after)) return TapResult::Nothing;  // the link refused it
      net_ = after;
      return TapResult::Redraw;
    }
    if (!kb::place(game_, column)) return TapResult::Nothing;
    if (kb::over(game_)) settle();
    persist();
    return TapResult::Redraw;
  }

  TapResult tapResult(int x, int y) {
    switch (knuckleui::resultTapAt(x, y)) {
      case knuckleui::ResultTap::Nothing:
        return TapResult::Nothing;
      case knuckleui::ResultTap::Again:
        return beginMatch();
      case knuckleui::ResultTap::Done:
        screen_ = kb::Screen::Menu;
        return TapResult::Redraw;
    }
    return TapResult::Nothing;
  }

  TapResult beginMatch() {
    kb::start(game_, newSeed());
    started_ = true;
    recorded_ = false;
    screen_ = kb::Screen::Board;
    persist();
    return TapResult::RedrawFull;
  }

  // Written the moment a placement ends the match, so leaving before the result
  // still counts it, and only once. The persist() after it erases the match save,
  // so the menu doesn't offer it again.
  void settle() {
    if (recorded_) return;
    recorded_ = true;
    recordResult(game_, YOU);
  }

  void recordResult(const kb::Game& game, int seat) {
    record_.lastYours = game.grid[seat];
    record_.lastTheirs = game.grid[1 - seat];
    record_.hasLast = true;
    const int mine = kb::score(record_.lastYours);
    const int theirs = kb::score(record_.lastTheirs);
    int& tally = mine > theirs ? record_.wins : (theirs > mine ? record_.losses : record_.draws);
    if (tally < MAX_TALLY) ++tally;
    saveRecord();
  }

  // --- Saving ---

  void persist() {
    if (!storage::ready()) return;
    if (!inProgress()) {
      matchFailed_ = !storage::erase(MATCH_FILE);
      return;
    }
    uint8_t data[kb::MATCH_BYTES];
    kb::packMatch(game_, data);
    matchFailed_ = !storage::save(MATCH_FILE, kb::MATCH_VERSION, data, sizeof(data));
  }

  void loadMatch() {
    if (!storage::ready()) return;
    uint8_t data[kb::MATCH_BYTES];
    uint8_t version = 0;
    size_t size = 0;
    if (!storage::load(MATCH_FILE, version, data, sizeof(data), size)) return;
    if (version != kb::MATCH_VERSION || !kb::unpackMatch(data, size, game_)) {
      Serial.println("Knucklebones: the match didn't check out, so it's set aside");
      return;
    }
    started_ = true;
  }

  void saveRecord() {
    if (!storage::ready()) return;
    uint8_t data[kb::RECORD_BYTES];
    kb::packRecord(record_, data);
    recordFailed_ = !storage::save(RECORD_FILE, kb::RECORD_VERSION, data, sizeof(data));
  }

  void loadRecord() {
    if (!storage::ready()) return;
    uint8_t data[kb::RECORD_BYTES];
    uint8_t version = 0;
    size_t size = 0;
    if (!storage::load(RECORD_FILE, version, data, sizeof(data), size)) return;
    if (version != kb::RECORD_VERSION || !kb::unpackRecord(data, size, record_)) {
      Serial.println("Knucklebones: the record didn't check out, so it starts again");
    }
  }

  kb::Game game_{};
  kb::Screen screen_ = kb::Screen::Menu;
  bool loaded_ = false;
  bool started_ = false;   // game_ is a match the player began, not the empty default
  bool recorded_ = false;  // this match's ending is in the record
  int howToPage_ = 0;
  kb::Record record_;
  bool matchFailed_ = false;
  bool recordFailed_ = false;
  const char* notice_ = nullptr;  // on the menu: the radio wouldn't start

  // A match against another device, apart from game_, so it never overwrites a match
  // saved to resume. It isn't saved.
  kb::Game net_{};
  int seat_ = YOU;
  bool netRecorded_ = false;
  linkplay::Play<kb::Game> play_;
  linkplay::Match match_{play_, *this};
};

Knucklebones instance;

}  // namespace

Game& knucklebonesGame() { return instance; }
