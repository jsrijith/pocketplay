// Checkers, ported from CrossPlay's CheckersActivity.cpp: against the built-in
// opponent, or another device nearby. Tap a piece, then where it goes.
#include "checkers.h"

#include <Arduino.h>

#include "checkers_brain.h"
#include "checkers_flow.h"
#include "checkers_icon.h"
#include "checkers_link.h"
#include "checkers_rules.h"
#include "checkers_save.h"
#include "checkers_screens.h"
#include "core/link/match.h"
#include "core/link/name.h"
#include "core/storage.h"
#include "ui/link/link_screens.h"
#include "ui/ui.h"

namespace {

namespace ck = checkers;

// The whole game is sent with each move, as CrossPlay sends it, so the two can play.
static_assert(sizeof(ck::Game) == 67, "checkers::Game is sent over the link: it must stay CrossPlay's for GameId::Checkers");

constexpr const char* GAME_FILE = "checkers";
constexpr const char* RECORD_FILE = "checkers-record";
constexpr int MAX_TALLY = 0xFFFF;  // the record keeps each count in two bytes

// You play light, which opens, against the computer, as in CrossPlay's solo game.
constexpr uint8_t YOU = ck::kLight;

class Checkers final : public Game, public linkplay::MatchHost {
 public:
  const char* name() const override { return "CHECKERS"; }
  const uint8_t* icon() const override { return checkersIcon::ICON; }

  // The menu every time, as in CrossPlay, with a game in play offered as RESUME.
  void open() override {
    if (!loaded_) {
      loadGame();
      loadRecord();
      loaded_ = true;
    }
    screen_ = ck::Screen::Menu;
    notice_ = nullptr;
    clearPick();
  }

  TapResult onTap(int x, int y) override {
    if (match_.ownsScreen()) return tapMatchScreen(x, y);
    if (match_.active() && ui::isOnBack(x, y)) {
      match_.leave();  // tells them, and onLinkEnded() goes back to the menu
      return TapResult::RedrawFull;
    }
    if (ui::isOnBack(x, y)) {
      if (ck::leavesApp(screen_)) return TapResult::Leave;
      screen_ = ck::back(screen_);
      clearPick();
      return TapResult::Redraw;
    }
    switch (screen_) {
      case ck::Screen::Menu:
        return tapMenu(x, y);
      case ck::Screen::HowTo:
        return tapHowTo(x, y);
      case ck::Screen::Board:
        return tapBoard(x, y);
      case ck::Screen::Result:
        return tapResult(x, y);
    }
    return TapResult::Nothing;
  }

  // How to play also turns with the buttons, as CrossPlay's does: Down forward and Up
  // back, wrapping round. Nowhere else uses them.
  TapResult onUpPressed() override { return stepHowTo(-1); }
  TapResult onDownPressed() override { return stepHowTo(1); }

  // The opponent's move, one per call, as CrossPlay plays it once per pass, so your
  // move is drawn before it thinks. The game settling moves to the result on the call
  // after, so the last move is seen first.
  bool update() override {
    if (match_.active()) return match_.update(millis());
    if (screen_ != ck::Screen::Board || !started_) return false;
    if (ck::over(game_)) {
      screen_ = ck::Screen::Result;
      return true;
    }
    if (game_.turn == YOU) return false;
    ck::Move move{};
    if (!ck::chooseMove(game_, move) || !ck::play(game_, move)) return false;
    if (ck::over(game_)) settle();
    persist();
    return true;
  }

  // Looking for a player, or a match going on.
  bool busy() const override { return match_.keepAwake(); }

  void draw(uint8_t* frame) override {
    if (match_.ownsScreen()) {
      linkui::draw(frame, match_, name(), checkui::resultHeadline(ck::outcome(net_), seat_));
      return;
    }
    drawScreen(frame);
    // So the finished board is held on screen from when it was drawn.
    if (match_.active()) match_.notePainted(millis());
  }

  bool saveFailed() const override { return gameFailed_ || recordFailed_; }

  void retrySave() override {
    if (gameFailed_) persist();
    if (recordFailed_) saveRecord();
  }

  // --- linkplay::MatchHost ---

  // Both devices set up the board: checkers has no dealing, so the opening is the
  // same on both, and the first to move plays light (see nextSeat()).
  void onMatchStart(bool goesFirst) override {
    seat_ = ck::nextSeat(net_, seat_, goesFirst);
    ck::start(net_);
    netRecorded_ = false;
    clearPick();
    screen_ = ck::Screen::Board;
  }

  // Kept only if it's our board with one move of theirs added, so a damaged or
  // foreign packet can't put an impossible board on screen.
  bool takeOpponentState() override {
    ck::Game incoming{};
    if (!play_.takeOpponent(incoming)) return false;
    if (!ck::isNextMove(net_, incoming, ck::otherSeat(seat_))) {
      Serial.println("Checkers: a board from the other device didn't check out, so it's ignored");
      return false;
    }
    net_ = incoming;
    // Their move may have taken the piece in hand.
    clearPick();
    return true;
  }

  bool matchGameOver() const override { return ck::over(net_); }

  // The same result screen solo games end on, and the same record.
  void onMatchEnded() override {
    if (!netRecorded_) {
      netRecorded_ = true;
      recordResult(net_, seat_);
    }
    clearPick();
    screen_ = ck::Screen::Result;
  }

  void onLinkEnded() override {
    screen_ = ck::Screen::Menu;
    clearPick();
  }

 private:
  // The game on screen, and the side this device plays in it.
  const ck::Game& shown() const { return match_.active() ? net_ : game_; }
  uint8_t seat() const { return match_.active() ? seat_ : YOU; }

  // Your move on the board. Nearby, only once the link agrees.
  bool yourTurn() const {
    const ck::Game& game = shown();
    if (ck::over(game) || game.turn != seat()) return false;
    return !match_.active() || match_.yourTurn();
  }

  bool inProgress() const { return started_ && !ck::over(game_); }

  void clearPick() {
    picked_ = -1;
    destinationCount_ = 0;
  }

  void drawScreen(uint8_t* frame) {
    switch (screen_) {
      case ck::Screen::Menu: {
        checkui::MenuModel model = menuModel();
        model.notice = notice_;
        model.hasHistory = record_.hasLast;
        model.wins = record_.wins;
        model.losses = record_.losses;
        model.draws = record_.draws;
        model.lastOutcome = record_.lastOutcome;
        model.lastYourPieces = record_.lastYourPieces;
        model.lastTheirPieces = record_.lastTheirPieces;
        model.lastCells = record_.lastCells;
        checkui::drawMenu(frame, model);
        break;
      }
      case ck::Screen::HowTo:
        checkui::drawHowTo(frame, howToPage_);
        break;
      case ck::Screen::Board: {
        const ck::Game& game = shown();
        checkui::BoardModel model;
        model.game = &game;
        model.seat = seat();
        model.yourTurn = yourTurn();
        model.mustTake = ck::captureAvailable(game);
        model.movable = ck::movableSquares(game);
        model.picked = picked_;
        model.destinations = destinations_;
        model.takenMasks = takenMasks_;
        model.destinationCount = destinationCount_;
        model.yourPieces = ck::pieceCount(game, seat());
        model.theirPieces = ck::pieceCount(game, ck::otherSeat(seat()));
        checkui::drawBoard(frame, model);
        break;
      }
      case ck::Screen::Result: {
        const ck::Game& game = shown();
        checkui::ResultModel model;
        model.outcome = ck::outcome(game);
        model.seat = seat();
        model.yourPieces = ck::pieceCount(game, seat());
        model.theirPieces = ck::pieceCount(game, ck::otherSeat(seat()));
        model.game = &game;
        checkui::drawResult(frame, model);
        break;
      }
    }
  }

  checkui::MenuModel menuModel() const {
    checkui::MenuModel model;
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
    switch (checkui::menuTapAt(menuModel(), x, y)) {
      case checkui::MenuTap::Nothing:
        return TapResult::Nothing;
      case checkui::MenuTap::Resume:
        clearPick();
        screen_ = ck::Screen::Board;
        return TapResult::RedrawFull;
      case checkui::MenuTap::Play:
      case checkui::MenuTap::NewGame:
        return beginGame();
      case checkui::MenuTap::Nearby:
        return startNearby();
      case checkui::MenuTap::HowTo:
        howToPage_ = 0;
        screen_ = ck::Screen::HowTo;
        return TapResult::Redraw;
    }
    return TapResult::Nothing;
  }

  // Your own game stays saved as it is, and is offered again when the match ends.
  TapResult startNearby() {
    // The opening position until the match begins: a zeroed board has no move, so it
    // would count as a finished game.
    ck::start(net_);
    seat_ = YOU;
    if (!match_.enter(linkplay::GameId::Checkers, linkplay::deviceName())) {
      notice_ = "THE RADIO WOULDN'T START. TRY AGAIN.";
      return TapResult::Redraw;
    }
    notice_ = nullptr;
    return TapResult::Redraw;
  }

  TapResult stepHowTo(int step) {
    if (screen_ != ck::Screen::HowTo || match_.ownsScreen()) return TapResult::Nothing;
    const int pages = checkui::howToPages();
    howToPage_ = (howToPage_ + step + pages) % pages;
    return TapResult::Redraw;
  }

  TapResult tapHowTo(int x, int y) {
    if (!checkui::isOnHowToNext(x, y)) return TapResult::Nothing;
    if (howToPage_ + 1 < checkui::howToPages()) {
      ++howToPage_;
    } else {
      screen_ = ck::Screen::Menu;
    }
    return TapResult::Redraw;
  }

  // Tap a piece, then where it goes. The rules decide both: only a piece with a move
  // lifts, so under a compulsory capture most won't, and only a landing they offered
  // plays. Anything else changes nothing and draws nothing.
  TapResult tapBoard(int x, int y) {
    const int square = checkui::squareAt(x, y, seat());
    if (square < 0 || !yourTurn()) return TapResult::Nothing;
    const ck::Game& game = shown();

    ck::Move move{};
    if (picked_ >= 0 && ck::moveBetween(game, picked_, square, move)) return playMove(move);

    if (ck::canPick(game, square)) {
      if (square == picked_) return TapResult::Nothing;
      picked_ = square;
      destinationCount_ = ck::destinations(game, square, destinations_, takenMasks_, ck::kMaxMoves);
      return TapResult::Redraw;
    }
    if (picked_ >= 0) {
      clearPick();
      return TapResult::Redraw;
    }
    return TapResult::Nothing;
  }

  TapResult playMove(const ck::Move& move) {
    if (match_.active()) {
      ck::Game after = net_;
      if (!ck::play(after, move) || !play_.play(after)) return TapResult::Nothing;  // the link refused it
      net_ = after;
      clearPick();
      return TapResult::Redraw;
    }
    if (!ck::play(game_, move)) return TapResult::Nothing;
    clearPick();
    if (ck::over(game_)) settle();
    persist();
    return TapResult::Redraw;
  }

  // Nearby, PLAY AGAIN asks the other player, and DONE leaves the match.
  TapResult tapResult(int x, int y) {
    switch (checkui::resultTapAt(x, y)) {
      case checkui::ResultTap::Nothing:
        return TapResult::Nothing;
      case checkui::ResultTap::Again:
        if (match_.active()) {
          match_.proposeRematch();
          return TapResult::Redraw;
        }
        return beginGame();
      case checkui::ResultTap::Done:
        if (match_.active()) {
          match_.leave();
          return TapResult::RedrawFull;
        }
        screen_ = ck::Screen::Menu;
        return TapResult::Redraw;
    }
    return TapResult::Nothing;
  }

  TapResult beginGame() {
    ck::start(game_);
    started_ = true;
    recorded_ = false;
    clearPick();
    screen_ = ck::Screen::Board;
    persist();
    return TapResult::RedrawFull;
  }

  // Written the moment a move settles the solo game, so leaving before the result
  // still counts it, and only once. The persist() after it erases the game save, so
  // the menu doesn't offer it again.
  void settle() {
    if (recorded_) return;
    recorded_ = true;
    recordResult(game_, YOU);
  }

  void recordResult(const ck::Game& game, uint8_t seat) {
    const ck::Outcome result = ck::outcome(game);
    const bool won = (seat == ck::kLight && result == ck::Outcome::LightWins) ||
                     (seat == ck::kDarkSeat && result == ck::Outcome::DarkWins);
    int& tally = result == ck::Outcome::Draw ? record_.draws : won ? record_.wins : record_.losses;
    if (tally < MAX_TALLY) ++tally;
    record_.hasLast = true;
    record_.lastOutcome = result == ck::Outcome::Draw ? ck::LAST_DRAW : won ? ck::LAST_WON : ck::LAST_LOST;
    // Turned so your pieces are at the bottom, whichever side you played.
    for (int i = 0; i < ck::kCells; ++i) record_.lastCells[i] = game.cell[seat == ck::kLight ? i : ck::kCells - 1 - i];
    record_.lastYourPieces = ck::pieceCount(game, seat);
    record_.lastTheirPieces = ck::pieceCount(game, ck::otherSeat(seat));
    saveRecord();
  }

  // --- Saving ---

  void persist() {
    if (!storage::ready()) return;
    if (!inProgress()) {
      gameFailed_ = !storage::erase(GAME_FILE);
      return;
    }
    uint8_t data[ck::GAME_BYTES];
    ck::packGame(game_, data);
    gameFailed_ = !storage::save(GAME_FILE, ck::GAME_VERSION, data, sizeof(data));
  }

  void loadGame() {
    if (!storage::ready()) return;
    uint8_t data[ck::GAME_BYTES];
    uint8_t version = 0;
    size_t size = 0;
    if (!storage::load(GAME_FILE, version, data, sizeof(data), size)) return;
    if (version != ck::GAME_VERSION || !ck::unpackGame(data, size, game_)) {
      Serial.println("Checkers: the game didn't check out, so it's set aside");
      return;
    }
    started_ = true;
  }

  void saveRecord() {
    if (!storage::ready()) return;
    uint8_t data[ck::RECORD_BYTES];
    ck::packRecord(record_, data);
    recordFailed_ = !storage::save(RECORD_FILE, ck::RECORD_VERSION, data, sizeof(data));
  }

  void loadRecord() {
    if (!storage::ready()) return;
    uint8_t data[ck::RECORD_BYTES];
    uint8_t version = 0;
    size_t size = 0;
    if (!storage::load(RECORD_FILE, version, data, sizeof(data), size)) return;
    if (version != ck::RECORD_VERSION || !ck::unpackRecord(data, size, record_)) {
      Serial.println("Checkers: the record didn't check out, so it starts again");
    }
  }

  ck::Game game_{};
  ck::Screen screen_ = ck::Screen::Menu;
  bool loaded_ = false;
  bool started_ = false;   // game_ is a game the player began, not the empty default
  bool recorded_ = false;  // this game's ending is in the record
  int howToPage_ = 0;
  ck::Record record_;
  const char* notice_ = nullptr;
  bool gameFailed_ = false;
  bool recordFailed_ = false;

  // The piece in hand and where it may land, from the rules' own move list.
  int picked_ = -1;
  uint8_t destinations_[ck::kMaxMoves] = {};
  uint64_t takenMasks_[ck::kMaxMoves] = {};
  int destinationCount_ = 0;

  // Nearby: the board both devices share, and the side this one plays. A match
  // isn't saved; your own game above stays as it was.
  ck::Game net_{};
  uint8_t seat_ = YOU;
  bool netRecorded_ = false;
  linkplay::Play<ck::Game> play_;
  linkplay::Match match_{play_, *this};
};

Checkers instance;

}  // namespace

Game& checkersGame() { return instance; }
